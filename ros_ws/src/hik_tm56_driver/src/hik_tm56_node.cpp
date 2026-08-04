#include "hik_tm56_driver/GetThermometry.h"
#include "hik_tm56_driver/SetThermometry.h"
#include "hik_tm56_driver/device.hpp"
#include "hik_tm56_driver/frame_parser.hpp"
#include "hik_tm56_driver/output_resolution.hpp"
#include "hik_tm56_driver/sdk_runtime.hpp"
#include "hik_tm56_driver/stream.hpp"

#include <camera_info_manager/camera_info_manager.h>
#include <diagnostic_msgs/DiagnosticStatus.h>
#include <diagnostic_updater/diagnostic_updater.h>
#include <ros/ros.h>
#include <sensor_msgs/CameraInfo.h>
#include <sensor_msgs/Image.h>
#include <sensor_msgs/image_encodings.h>
#include <std_srvs/Trigger.h>

#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdint>
#include <cstring>
#include <deque>
#include <filesystem>
#include <iomanip>
#include <memory>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace hik_tm56_driver {
namespace {

std::int64_t steadyNowNs() {
  return std::chrono::duration_cast<std::chrono::nanoseconds>(
             std::chrono::steady_clock::now().time_since_epoch())
      .count();
}

bool hostIsBigEndian() {
  const std::uint16_t value = 0x0102;
  return *reinterpret_cast<const std::uint8_t*>(&value) == 0x01;
}

template <typename Message>
ros::Publisher advertisePreservingHeaderSequence(ros::NodeHandle& node,
                                                  const std::string& topic,
                                                  std::uint32_t queue_size) {
  ros::AdvertiseOptions options;
  options.init<Message>(topic, queue_size);
  // roscpp normally overwrites Header.seq independently for every publisher.
  // One camera frame owns one sequence, so preserve the driver's value.
  options.has_header = false;
  return node.advertise(options);
}

struct QueuedPacket {
  RawPacket packet;
  ros::Time ros_stamp;
};

class PacketQueue {
 public:
  explicit PacketQueue(std::size_t capacity) : capacity_(capacity) {}

  bool push(QueuedPacket&& packet) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (closed_) return false;
    bool dropped = false;
    if (queue_.size() >= capacity_) {
      queue_.pop_front();
      dropped = true;
    }
    queue_.push_back(std::move(packet));
    changed_.notify_one();
    return dropped;
  }

  bool pop(QueuedPacket& packet) {
    std::unique_lock<std::mutex> lock(mutex_);
    changed_.wait(lock, [&] { return closed_ || !queue_.empty(); });
    if (queue_.empty()) return false;
    packet = std::move(queue_.front());
    queue_.pop_front();
    return true;
  }

  void clear() {
    std::lock_guard<std::mutex> lock(mutex_);
    queue_.clear();
  }

  void close() {
    std::lock_guard<std::mutex> lock(mutex_);
    closed_ = true;
    queue_.clear();
    changed_.notify_all();
  }

  std::size_t size() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return queue_.size();
  }

 private:
  const std::size_t capacity_;
  mutable std::mutex mutex_;
  std::condition_variable changed_;
  std::deque<QueuedPacket> queue_;
  bool closed_ = false;
};

void fillGetResponse(const ThermometryConfig& config,
                     hik_tm56_driver::GetThermometry::Response& response) {
  response.readback_valid = true;
  response.temperature_range = config.temperature_range;
  response.emissivity = config.emissivity;
  response.distance_m = config.distance_m;
  response.environment_enabled = config.environment_enabled;
  response.environment_temperature_c = config.environment_temperature_c;
  response.reflective_enabled = config.reflective_enabled;
  response.reflective_temperature_c = config.reflective_temperature_c;
}

void fillSetReadback(const ThermometryConfig& config,
                     hik_tm56_driver::SetThermometry::Response& response) {
  response.readback_valid = true;
  response.readback_temperature_range = config.temperature_range;
  response.readback_emissivity = config.emissivity;
  response.readback_distance_m = config.distance_m;
  response.readback_environment_enabled = config.environment_enabled;
  response.readback_environment_temperature_c = config.environment_temperature_c;
  response.readback_reflective_enabled = config.reflective_enabled;
  response.readback_reflective_temperature_c = config.reflective_temperature_c;
}

bool approximatelyEqual(double lhs, double rhs, double tolerance) {
  return std::abs(lhs - rhs) <= tolerance;
}

bool thermometryMatches(const ThermometryConfig& requested,
                        const ThermometryConfig& readback) {
  return requested.temperature_range == readback.temperature_range &&
         approximatelyEqual(requested.emissivity, readback.emissivity, 0.011) &&
         approximatelyEqual(requested.distance_m, readback.distance_m, 0.011) &&
         requested.environment_enabled == readback.environment_enabled &&
         (!requested.environment_enabled ||
          approximatelyEqual(requested.environment_temperature_c,
                             readback.environment_temperature_c, 0.02)) &&
         requested.reflective_enabled == readback.reflective_enabled &&
         (!requested.reflective_enabled ||
          approximatelyEqual(requested.reflective_temperature_c,
                             readback.reflective_temperature_c, 0.11));
}

sensor_msgs::CameraInfo scaledCameraInfo(sensor_msgs::CameraInfo info,
                                         const std_msgs::Header& header,
                                         const OutputResolution& resolution) {
  info.header = header;
  info.width = resolution.width;
  info.height = resolution.height;
  if (resolution.reduction == 1) return info;

  const double scale = 1.0 / static_cast<double>(resolution.reduction);
  info.K[0] *= scale;
  info.K[2] *= scale;
  info.K[4] *= scale;
  info.K[5] *= scale;
  info.P[0] *= scale;
  info.P[2] *= scale;
  info.P[3] *= scale;
  info.P[5] *= scale;
  info.P[6] *= scale;
  info.P[7] *= scale;
  info.roi.x_offset /= resolution.reduction;
  info.roi.y_offset /= resolution.reduction;
  info.roi.width /= resolution.reduction;
  info.roi.height /= resolution.reduction;
  return info;
}

}  // namespace

class DriverNode {
 public:
  DriverNode() : private_nh_("~"), updater_(private_nh_) {
    loadParameters();

    temperature_pub_ = advertisePreservingHeaderSequence<sensor_msgs::Image>(
        private_nh_, "temperature/image_raw", topic_queue_size_);
    if (publish_temperature_raw_) {
      temperature_raw_pub_ = advertisePreservingHeaderSequence<sensor_msgs::Image>(
          private_nh_, "temperature_raw/image_raw", topic_queue_size_);
    }
    if (publish_visual_) {
      visual_pub_ = advertisePreservingHeaderSequence<sensor_msgs::Image>(
          private_nh_, "image_raw", topic_queue_size_);
    }
    camera_info_pub_ = advertisePreservingHeaderSequence<sensor_msgs::CameraInfo>(
        private_nh_, "camera_info", topic_queue_size_);

    camera_info_manager_ = std::make_unique<camera_info_manager::CameraInfoManager>(
        private_nh_, camera_name_, camera_info_url_);
    if (!camera_info_url_.empty()) {
      camera_info_manager_->loadCameraInfo(camera_info_url_);
    }

    get_thermometry_service_ = private_nh_.advertiseService(
        "get_thermometry", &DriverNode::getThermometry, this);
    set_thermometry_service_ = private_nh_.advertiseService(
        "set_thermometry", &DriverNode::setThermometry, this);
    trigger_nuc_service_ = private_nh_.advertiseService(
        "trigger_nuc", &DriverNode::triggerNuc, this);

    sdk_runtime_ = std::make_unique<SdkRuntime>(
        sdk_library_path_.empty() ? std::filesystem::path{}
                                  : std::filesystem::path(sdk_library_path_));
    packet_queue_ = std::make_unique<PacketQueue>(queue_capacity_);

    updater_.setHardwareID("disconnected");
    updater_.add("TM56 driver", this, &DriverNode::updateDiagnostics);
    worker_thread_ = std::thread(&DriverNode::workerLoop, this);
  }

  ~DriverNode() {
    disconnectCamera();
    if (packet_queue_) packet_queue_->close();
    if (worker_thread_.joinable()) worker_thread_.join();
  }

  int run() {
    ros::AsyncSpinner spinner(3);
    spinner.start();
    ros::WallRate rate(10.0);
    auto next_reconnect = std::chrono::steady_clock::now();
    auto next_diagnostics = std::chrono::steady_clock::now();

    while (ros::ok()) {
      const auto now = std::chrono::steady_clock::now();
      if (!connected_.load() && now >= next_reconnect) {
        try {
          connectCamera();
          reconnects_.fetch_add(1);
          setLastError("");
          ROS_INFO_STREAM("TM56 streaming started: serial=" << connected_serial_);
        } catch (const std::exception& error) {
          setLastError(error.what());
          disconnectCamera();
          ROS_WARN_STREAM_THROTTLE(10.0, "TM56 connection failed: " << error.what());
          next_reconnect = now + std::chrono::duration_cast<std::chrono::steady_clock::duration>(
                                     std::chrono::duration<double>(reconnect_interval_s_));
        }
      }

      if (connected_.load()) {
        const double valid_age =
            (steadyNowNs() - last_valid_frame_ns_.load()) / 1.0e9;
        if (valid_age > frame_timeout_s_) {
          std::ostringstream error;
          error << "no valid TM56 frame for " << std::fixed << std::setprecision(2)
                << valid_age << " seconds";
          setLastError(error.str());
          ROS_ERROR_STREAM(error.str() << "; reconnecting");
          disconnectCamera();
          next_reconnect = now + std::chrono::duration_cast<std::chrono::steady_clock::duration>(
                                     std::chrono::duration<double>(reconnect_interval_s_));
        }
      }

      if (now >= next_diagnostics) {
        updater_.update();
        next_diagnostics = now + std::chrono::seconds(1);
      }
      rate.sleep();
    }

    disconnectCamera();
    spinner.stop();
    return 0;
  }

 private:
  void loadParameters() {
    private_nh_.param<std::string>("serial", serial_, "");
    private_nh_.param<std::string>("frame_id", frame_id_,
                                   "thermal_camera_optical_frame");
    private_nh_.param<std::string>("camera_name", camera_name_, "thermal_camera");
    private_nh_.param<std::string>("camera_info_url", camera_info_url_, "");
    private_nh_.param<std::string>("sdk_library_path", sdk_library_path_, "");
    private_nh_.param<std::string>("resolution", resolution_parameter_, "640x512");
    private_nh_.param("publish_temperature", publish_temperature_, true);
    private_nh_.param("publish_temperature_raw", publish_temperature_raw_, false);
    private_nh_.param("publish_visual", publish_visual_, true);
    private_nh_.param("reconnect_interval", reconnect_interval_s_, 2.0);
    private_nh_.param("frame_timeout", frame_timeout_s_, 2.0);
    private_nh_.param("command_timeout", command_timeout_s_, 2.0);
    private_nh_.param("queue_capacity", queue_capacity_parameter_, 8);
    private_nh_.param("topic_queue_size", topic_queue_size_, 2);

    queue_capacity_parameter_ = std::max(1, queue_capacity_parameter_);
    topic_queue_size_ = std::max(1, topic_queue_size_);
    reconnect_interval_s_ = std::max(0.1, reconnect_interval_s_);
    frame_timeout_s_ = std::max(0.5, frame_timeout_s_);
    command_timeout_s_ = std::max(0.1, command_timeout_s_);
    queue_capacity_ = static_cast<std::size_t>(queue_capacity_parameter_);
    output_resolution_ = parseOutputResolution(resolution_parameter_);
    ROS_INFO_STREAM("TM56 native sensor resolution is 640x512; ROS output resolution is "
                    << output_resolution_.name);
  }

  void connectCamera() {
    std::lock_guard<std::mutex> lock(lifecycle_mutex_);
    if (connected_.load()) return;

    auto device = std::make_unique<HikDevice>(*sdk_runtime_, serial_);
    DeviceSystemInfo system_info;
    bool system_info_valid = false;
    try {
      system_info = device->readSystemInfo(commandTimeout());
      system_info_valid = true;
    } catch (const std::exception& error) {
      ROS_WARN_STREAM("TM56 system information unavailable: " << error.what());
    }
    ThermometryConfig thermometry;
    bool thermometry_valid = false;
    try {
      thermometry = device->readThermometry(commandTimeout());
      thermometry_valid = true;
    } catch (const std::exception& error) {
      ROS_WARN_STREAM("TM56 thermometry readback unavailable at startup: " << error.what());
    }

    auto stream = std::make_unique<HikStream>(
        *device, [this](RawPacket&& packet) {
          callbacks_.fetch_add(1);
          last_callback_ns_.store(steadyNowNs());
          QueuedPacket queued{std::move(packet), ros::Time::now()};
          if (packet_queue_->push(std::move(queued))) {
            queue_drops_.fetch_add(1);
            last_data_warning_ns_.store(steadyNowNs());
          }
        });
    stream->start();

    connected_serial_ = device->descriptor().serial;
    connected_model_ = device->descriptor().name;
    registration_version_ = device->registration().software_version;
    cached_system_info_ = system_info;
    cached_system_info_valid_ = system_info_valid;
    cached_thermometry_ = thermometry;
    cached_thermometry_valid_ = thermometry_valid;
    device_ = std::move(device);
    stream_ = std::move(stream);
    const auto now_ns = steadyNowNs();
    last_callback_ns_.store(now_ns);
    last_valid_frame_ns_.store(now_ns);
    connected_.store(true);
    updater_.setHardwareID(connected_serial_);
  }

  void disconnectCamera() {
    std::lock_guard<std::mutex> lock(lifecycle_mutex_);
    connected_.store(false);
    if (stream_) {
      try {
        stream_->stop();
      } catch (const std::exception& error) {
        ROS_WARN_STREAM("TM56 stream stop failed: " << error.what());
      }
    }
    stream_.reset();
    device_.reset();
    if (packet_queue_) packet_queue_->clear();
  }

  std::chrono::milliseconds commandTimeout() const {
    return std::chrono::milliseconds(
        static_cast<long long>(std::llround(command_timeout_s_ * 1000.0)));
  }

  void workerLoop() {
    QueuedPacket queued;
    std::int64_t last_source_frame = -1;
    while (packet_queue_->pop(queued)) {
      try {
        auto frame = parser_.parse(std::move(queued.packet));
        valid_frames_.fetch_add(1);
        last_valid_frame_ns_.store(steadyNowNs());
        if (last_source_frame >= 0 &&
            frame.source_frame_number > last_source_frame + 1) {
          source_gaps_.fetch_add(static_cast<std::uint64_t>(
              frame.source_frame_number - last_source_frame - 1));
          last_data_warning_ns_.store(steadyNowNs());
        } else if (last_source_frame >= 0 &&
                   frame.source_frame_number == last_source_frame) {
          source_counter_repeats_.fetch_add(1);
        }
        last_source_frame = frame.source_frame_number;
        recordFrameTime();
        publishFrame(frame, queued.ros_stamp);
      } catch (const FrameError& error) {
        if (error.kind() == FrameErrorKind::kInvalidSize) {
          invalid_sizes_.fetch_add(1);
        } else {
          invalid_magic_.fetch_add(1);
        }
        last_data_warning_ns_.store(steadyNowNs());
        setLastError(error.what());
      } catch (const std::exception& error) {
        processing_errors_.fetch_add(1);
        setLastError(error.what());
      }
    }
  }

  void publishFrame(const ThermalFrame& frame, const ros::Time& stamp) {
    std_msgs::Header header;
    header.stamp = stamp;
    header.frame_id = frame_id_;
    // HCUSBSDK nFrameNum is not a reliable per-frame counter on this TM56/Linux
    // path. The publishers are configured to preserve this driver-owned common
    // sequence instead of replacing it with independent roscpp counters.
    header.seq = ros_sequence_++;

    if (publish_temperature_ && temperature_pub_.getNumSubscribers() > 0) {
      std::vector<float> reduced;
      const std::vector<float>* pixels = &frame.temperature_c;
      if (output_resolution_.reduction != 1) {
        reduced = reduceTemperature(frame.temperature_c, frame.width, frame.height,
                                    output_resolution_.reduction);
        pixels = &reduced;
      }
      sensor_msgs::Image image;
      image.header = header;
      image.height = output_resolution_.height;
      image.width = output_resolution_.width;
      image.encoding = sensor_msgs::image_encodings::TYPE_32FC1;
      image.is_bigendian = hostIsBigEndian();
      image.step = output_resolution_.width * sizeof(float);
      image.data.resize(pixels->size() * sizeof(float));
      std::memcpy(image.data.data(), pixels->data(), image.data.size());
      temperature_pub_.publish(image);
      temperature_published_.fetch_add(1);
    }

    if (publish_temperature_raw_ &&
        temperature_raw_pub_.getNumSubscribers() > 0) {
      sensor_msgs::Image image;
      image.header = header;
      image.height = frame.height;
      image.width = frame.width;
      image.encoding = sensor_msgs::image_encodings::TYPE_16UC1;
      image.is_bigendian = false;
      image.step = frame.width * sizeof(std::uint16_t);
      image.data.assign(frame.rawTemperatureData(),
                        frame.rawTemperatureData() + kTemperatureBytes);
      temperature_raw_pub_.publish(image);
      temperature_raw_published_.fetch_add(1);
    }

    if (publish_visual_ && visual_pub_.getNumSubscribers() > 0) {
      std::vector<std::uint8_t> bgr;
      Tm56FrameParser::yuyvToBgr(frame.yuyvData(), bgr);
      if (output_resolution_.reduction != 1) {
        bgr = reduceBgr(bgr, frame.width, frame.height,
                        output_resolution_.reduction);
      }
      sensor_msgs::Image image;
      image.header = header;
      image.height = output_resolution_.height;
      image.width = output_resolution_.width;
      image.encoding = sensor_msgs::image_encodings::BGR8;
      image.is_bigendian = false;
      image.step = output_resolution_.width * 3U;
      image.data = std::move(bgr);
      visual_pub_.publish(image);
      visual_published_.fetch_add(1);
    }

    if (camera_info_pub_.getNumSubscribers() > 0) {
      auto camera_info = scaledCameraInfo(camera_info_manager_->getCameraInfo(),
                                          header, output_resolution_);
      camera_info_pub_.publish(camera_info);
    }
  }

  void recordFrameTime() {
    const auto now = steadyNowNs();
    std::lock_guard<std::mutex> lock(rate_mutex_);
    frame_times_ns_.push_back(now);
    const auto cutoff = now - 3000000000LL;
    while (!frame_times_ns_.empty() && frame_times_ns_.front() < cutoff) {
      frame_times_ns_.pop_front();
    }
  }

  double measuredFps() const {
    std::lock_guard<std::mutex> lock(rate_mutex_);
    if (frame_times_ns_.size() < 2) return 0.0;
    const double seconds =
        (frame_times_ns_.back() - frame_times_ns_.front()) / 1.0e9;
    return seconds > 0.0 ? (frame_times_ns_.size() - 1U) / seconds : 0.0;
  }

  bool getThermometry(hik_tm56_driver::GetThermometry::Request&,
                      hik_tm56_driver::GetThermometry::Response& response) {
    std::lock_guard<std::mutex> lock(lifecycle_mutex_);
    if (!device_ || !connected_.load()) {
      response.message = "camera is not connected";
      return true;
    }
    try {
      const auto config = device_->readThermometry(commandTimeout());
      cached_thermometry_ = config;
      cached_thermometry_valid_ = true;
      fillGetResponse(config, response);
      response.message = "thermometry readback completed";
      setLastError("");
    } catch (const std::exception& error) {
      response.readback_valid = false;
      response.message = error.what();
      setLastError(error.what());
    }
    return true;
  }

  bool setThermometry(hik_tm56_driver::SetThermometry::Request& request,
                      hik_tm56_driver::SetThermometry::Response& response) {
    std::lock_guard<std::mutex> lock(lifecycle_mutex_);
    if (!device_ || !connected_.load()) {
      response.message = "camera is not connected";
      return true;
    }
    ThermometryConfig requested;
    requested.temperature_range = request.temperature_range;
    requested.emissivity = request.emissivity;
    requested.distance_m = request.distance_m;
    requested.environment_enabled = request.environment_enabled;
    requested.environment_temperature_c = request.environment_temperature_c;
    requested.reflective_enabled = request.reflective_enabled;
    requested.reflective_temperature_c = request.reflective_temperature_c;
    try {
      const auto result = device_->setThermometry(requested, commandTimeout());
      response.command_accepted = result.accepted;
      response.command_completed = result.completed;
      response.message = result.message;
      if (result.completed) {
        const auto readback = device_->readThermometry(commandTimeout());
        fillSetReadback(readback, response);
        cached_thermometry_ = readback;
        cached_thermometry_valid_ = true;
        if (!thermometryMatches(requested, readback)) {
          response.message += "; readback differs from requested values";
        } else {
          response.message += "; verified by readback";
        }
        setLastError("");
      }
    } catch (const std::exception& error) {
      response.message = error.what();
      setLastError(error.what());
    }
    return true;
  }

  bool triggerNuc(std_srvs::Trigger::Request&, std_srvs::Trigger::Response& response) {
    std::lock_guard<std::mutex> lock(lifecycle_mutex_);
    if (!device_ || !connected_.load()) {
      response.success = false;
      response.message = "camera is not connected";
      return true;
    }
    try {
      const auto result = device_->triggerNuc(
          std::chrono::milliseconds(std::max<long long>(3000, commandTimeout().count())));
      response.success = result.accepted && result.completed;
      response.message = result.message;
      if (response.success) {
        setLastError("");
      } else {
        setLastError(result.message);
      }
    } catch (const std::exception& error) {
      response.success = false;
      response.message = error.what();
      setLastError(error.what());
    }
    return true;
  }

  void updateDiagnostics(diagnostic_updater::DiagnosticStatusWrapper& status) {
    const bool connected = connected_.load();
    const double callback_age =
        last_callback_ns_.load() > 0
            ? (steadyNowNs() - last_callback_ns_.load()) / 1.0e9
            : -1.0;
    const double valid_age =
        last_valid_frame_ns_.load() > 0
            ? (steadyNowNs() - last_valid_frame_ns_.load()) / 1.0e9
            : -1.0;
    const double data_warning_age =
        last_data_warning_ns_.load() > 0
            ? (steadyNowNs() - last_data_warning_ns_.load()) / 1.0e9
            : -1.0;
    const bool recent_data_warning =
        data_warning_age >= 0.0 && data_warning_age < 5.0;

    if (!connected) {
      status.summary(diagnostic_msgs::DiagnosticStatus::ERROR,
                     "camera disconnected; automatic reconnect active");
    } else if (valid_age > frame_timeout_s_ * 0.5 || recent_data_warning ||
               measuredFps() < 27.0) {
      status.summary(diagnostic_msgs::DiagnosticStatus::WARN,
                     "streaming with data-quality warnings");
    } else {
      status.summary(diagnostic_msgs::DiagnosticStatus::OK, "streaming normally");
    }

    status.add("connected", connected);
    status.add("model", connected_model_);
    status.add("serial", connected_serial_);
    status.add("VID", "0x2bdf");
    status.add("PID", "0x0102");
    status.add("HCUSBSDK version", SdkRuntime::version());
    status.add("HCUSBSDK architecture", SdkRuntime::architecture());
    status.add("HCUSBSDK library directory", sdk_runtime_->libraryDirectory().string());
    status.add("device software version raw", registration_version_);
    status.add("system information valid", cached_system_info_valid_);
    if (cached_system_info_valid_) {
      status.add("firmware version", cached_system_info_.firmware_version);
      status.add("encoder version", cached_system_info_.encoder_version);
      status.add("hardware version", cached_system_info_.hardware_version);
      status.add("second hardware version", cached_system_info_.second_hardware_version);
      status.add("device type", cached_system_info_.device_type);
      status.add("protocol version", cached_system_info_.protocol_version);
      status.add("module ID", cached_system_info_.module_id);
      status.add("device ID", cached_system_info_.device_id);
    }
    status.add("temperature encoding", "32FC1 degrees Celsius");
    status.add("native sensor width", kSensorWidth);
    status.add("native sensor height", kSensorHeight);
    status.add("output resolution", output_resolution_.name);
    status.add("output width", output_resolution_.width);
    status.add("output height", output_resolution_.height);
    status.add("measured valid fps", measuredFps());
    status.add("callback age s", callback_age);
    status.add("valid frame age s", valid_age);
    status.add("last data warning age s", data_warning_age);
    status.add("callback frames", callbacks_.load());
    status.add("valid frames", valid_frames_.load());
    status.add("queue depth", packet_queue_ ? packet_queue_->size() : 0U);
    status.add("queue drops", queue_drops_.load());
    status.add("invalid frame sizes", invalid_sizes_.load());
    status.add("invalid frame magic", invalid_magic_.load());
    status.add("estimated source gaps", source_gaps_.load());
    status.add("source frame counter repeats", source_counter_repeats_.load());
    status.add("processing errors", processing_errors_.load());
    status.add("temperature publications", temperature_published_.load());
    status.add("raw temperature publications", temperature_raw_published_.load());
    status.add("visual publications", visual_published_.load());
    status.add("successful connections", reconnects_.load());
    status.add("last error", lastError());

    std::lock_guard<std::mutex> lock(lifecycle_mutex_);
    status.add("thermometry readback valid", cached_thermometry_valid_);
    if (cached_thermometry_valid_) {
      status.add("temperature range ID", cached_thermometry_.temperature_range);
      status.add("emissivity", cached_thermometry_.emissivity);
      status.add("distance m", cached_thermometry_.distance_m);
      status.add("environment correction", cached_thermometry_.environment_enabled);
      status.add("environment temperature C",
                 cached_thermometry_.environment_temperature_c);
      status.add("reflective correction", cached_thermometry_.reflective_enabled);
      status.add("reflective temperature C",
                 cached_thermometry_.reflective_temperature_c);
    }
  }

  void setLastError(const std::string& error) {
    std::lock_guard<std::mutex> lock(error_mutex_);
    last_error_ = error;
  }

  std::string lastError() const {
    std::lock_guard<std::mutex> lock(error_mutex_);
    return last_error_;
  }

  ros::NodeHandle private_nh_;
  diagnostic_updater::Updater updater_;
  ros::Publisher visual_pub_;
  ros::Publisher temperature_pub_;
  ros::Publisher temperature_raw_pub_;
  ros::Publisher camera_info_pub_;
  ros::ServiceServer get_thermometry_service_;
  ros::ServiceServer set_thermometry_service_;
  ros::ServiceServer trigger_nuc_service_;
  std::unique_ptr<camera_info_manager::CameraInfoManager> camera_info_manager_;

  std::string serial_;
  std::string frame_id_;
  std::string camera_name_;
  std::string camera_info_url_;
  std::string sdk_library_path_;
  std::string resolution_parameter_;
  OutputResolution output_resolution_;
  bool publish_temperature_ = true;
  bool publish_temperature_raw_ = false;
  bool publish_visual_ = true;
  double reconnect_interval_s_ = 2.0;
  double frame_timeout_s_ = 2.0;
  double command_timeout_s_ = 2.0;
  int queue_capacity_parameter_ = 8;
  int topic_queue_size_ = 2;
  std::size_t queue_capacity_ = 8;

  std::unique_ptr<SdkRuntime> sdk_runtime_;
  std::unique_ptr<HikDevice> device_;
  std::unique_ptr<HikStream> stream_;
  std::unique_ptr<PacketQueue> packet_queue_;
  Tm56FrameParser parser_;
  std::thread worker_thread_;
  mutable std::mutex lifecycle_mutex_;
  std::atomic<bool> connected_{false};

  std::string connected_serial_;
  std::string connected_model_;
  std::uint32_t registration_version_ = 0;
  DeviceSystemInfo cached_system_info_;
  bool cached_system_info_valid_ = false;
  ThermometryConfig cached_thermometry_;
  bool cached_thermometry_valid_ = false;

  std::atomic<std::int64_t> last_callback_ns_{0};
  std::atomic<std::int64_t> last_valid_frame_ns_{0};
  std::atomic<std::int64_t> last_data_warning_ns_{0};
  std::atomic<std::uint64_t> callbacks_{0};
  std::atomic<std::uint64_t> valid_frames_{0};
  std::atomic<std::uint64_t> queue_drops_{0};
  std::atomic<std::uint64_t> invalid_sizes_{0};
  std::atomic<std::uint64_t> invalid_magic_{0};
  std::atomic<std::uint64_t> source_gaps_{0};
  std::atomic<std::uint64_t> source_counter_repeats_{0};
  std::atomic<std::uint64_t> processing_errors_{0};
  std::atomic<std::uint64_t> temperature_published_{0};
  std::atomic<std::uint64_t> temperature_raw_published_{0};
  std::atomic<std::uint64_t> visual_published_{0};
  std::atomic<std::uint64_t> reconnects_{0};
  std::uint32_t ros_sequence_ = 0;

  mutable std::mutex rate_mutex_;
  std::deque<std::int64_t> frame_times_ns_;
  mutable std::mutex error_mutex_;
  std::string last_error_;
};

}  // namespace hik_tm56_driver

int main(int argc, char** argv) {
  ros::init(argc, argv, "hik_tm56");
  try {
    hik_tm56_driver::DriverNode node;
    return node.run();
  } catch (const std::exception& error) {
    ROS_FATAL_STREAM("TM56 driver initialization failed: " << error.what());
    return 1;
  }
}
