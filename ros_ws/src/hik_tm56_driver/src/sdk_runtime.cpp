#include "hik_tm56_driver/sdk_runtime.hpp"

#include "HCUsbSDK.h"

#include <array>
#include <cstring>
#include <mutex>
#include <sstream>
#include <utility>

#include <unistd.h>

namespace hik_tm56_driver {
namespace {

std::mutex g_runtime_mutex;
bool g_runtime_active = false;

std::string buildErrorMessage(const std::string& action, unsigned long code,
                              const std::string& detail) {
  std::ostringstream out;
  out << action << " failed (HCUSBSDK error " << code << ')';
  if (!detail.empty()) out << ": " << detail;
  return out.str();
}

struct LoadPathEntry {
  USB_DLL_TYPE type;
  const char* filename;
  bool common_dependency;
};

void configureLoadPaths(const std::filesystem::path& directory) {
  // The aarch64 SDK only ships the two common USB libraries.  The x86_64
  // distribution additionally requires the media/OpenSSL helpers below.
  const std::array<LoadPathEntry, 7> libraries{{
      {ENUM_DLL_LIBUSB_PATH, "libusb-1.0.so", true},
      {ENUM_DLL_LIBUVC_PATH, "libuvc.so", true},
      {ENUM_DLL_SSL_PATH, "libssl.so", false},
      {ENUM_DLL_CRYPTO_PATH, "libcrypto.so", false},
      {ENUM_DLL_SYSTEMTRANSFORM_PATH, "libSystemTransform.so", false},
      {ENUM_DLL_PLAYCTRL_PATH, "libPlayCtrl.so", false},
      {ENUM_DLL_FORMATCONVERSION_PATH, "libFormatConversion.so", false},
  }};

  for (const auto& entry : libraries) {
    const auto library =
        std::filesystem::absolute(directory / entry.filename).lexically_normal();
    if (!std::filesystem::is_regular_file(library)) {
      if (entry.common_dependency || HIK_TM56_REQUIRE_AUXILIARY_LOAD_PATHS) {
        throw std::runtime_error("HCUSBSDK dependency not found: " + library.string());
      }
      continue;
    }
    const std::string value = library.string();
    if (value.size() >= MAX_FILE_PATH_LEN) {
      throw std::runtime_error("HCUSBSDK dependency path is too long: " + value);
    }
    USB_LOCAL_LOAD_PATH config{};
    config.emType = entry.type;
    std::memcpy(config.byLoadPath, value.c_str(), value.size() + 1);
    checkSdk(USB_SetSDKLocalCfg(ENUM_LOCAL_CFG_TYPE_LOAD_PATH, &config),
             "USB_SetSDKLocalCfg(" + value + ")");
  }
}

std::filesystem::path installedLibraryDirectory() {
  std::array<char, 4096> executable{};
  const ssize_t length =
      ::readlink("/proc/self/exe", executable.data(), executable.size() - 1);
  if (length <= 0) return {};
  executable[static_cast<std::size_t>(length)] = '\0';

  const auto candidate = std::filesystem::path(executable.data()).parent_path() / "sdk";
  if (std::filesystem::is_regular_file(candidate / "libHCUSBSDK.so")) {
    return std::filesystem::absolute(candidate).lexically_normal();
  }
  return {};
}

}  // namespace

SdkError::SdkError(const std::string& action, unsigned long code,
                   const std::string& detail)
    : std::runtime_error(buildErrorMessage(action, code, detail)), code_(code) {}

[[noreturn]] void throwLastSdkError(const std::string& action) {
  const DWORD code = USB_GetLastError();
  const char* detail = USB_GetErrorMsg(code);
  throw SdkError(action, code, detail ? detail : "");
}

void checkSdk(bool success, const std::string& action) {
  if (!success) throwLastSdkError(action);
}

std::filesystem::path SdkRuntime::defaultLibraryDirectory() {
  const auto installed = installedLibraryDirectory();
  if (!installed.empty()) return installed;
  return std::filesystem::path(HIK_TM56_DEFAULT_SDK_LIB_DIR);
}

std::string SdkRuntime::architecture() { return HIK_TM56_SDK_ARCH; }

SdkRuntime::SdkRuntime(const std::filesystem::path& library_directory)
    : library_directory_(library_directory.empty() ? defaultLibraryDirectory()
                                                   : std::filesystem::absolute(library_directory)) {
  std::lock_guard<std::mutex> lock(g_runtime_mutex);
  if (g_runtime_active) {
    throw std::logic_error("only one HCUSBSDK runtime may exist in a process");
  }
  configureLoadPaths(library_directory_);
  checkSdk(USB_Init(), "USB_Init");
  initialized_ = true;
  g_runtime_active = true;
}

SdkRuntime::~SdkRuntime() {
  std::lock_guard<std::mutex> lock(g_runtime_mutex);
  if (initialized_) {
    USB_Cleanup();
    initialized_ = false;
    g_runtime_active = false;
  }
}

std::string SdkRuntime::version() {
  const DWORD value = USB_GetSDKVersion();
  std::ostringstream out;
  out << ((value >> 24U) & 0xffU) << '.' << ((value >> 16U) & 0xffU) << '.'
      << ((value >> 8U) & 0xffU) << '.' << (value & 0xffU);
  return out.str();
}

}  // namespace hik_tm56_driver
