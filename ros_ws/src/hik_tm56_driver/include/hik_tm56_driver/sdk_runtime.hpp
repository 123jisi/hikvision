#pragma once

#include <filesystem>
#include <stdexcept>
#include <string>

namespace hik_tm56_driver {

class SdkError : public std::runtime_error {
 public:
  SdkError(const std::string& action, unsigned long code, const std::string& detail);
  unsigned long code() const noexcept { return code_; }

 private:
  unsigned long code_;
};

class SdkRuntime {
 public:
  explicit SdkRuntime(const std::filesystem::path& library_directory = {});
  ~SdkRuntime();

  SdkRuntime(const SdkRuntime&) = delete;
  SdkRuntime& operator=(const SdkRuntime&) = delete;

  const std::filesystem::path& libraryDirectory() const { return library_directory_; }
  static std::filesystem::path defaultLibraryDirectory();
  static std::string architecture();
  static std::string version();

 private:
  std::filesystem::path library_directory_;
  bool initialized_ = false;
};

[[noreturn]] void throwLastSdkError(const std::string& action);
void checkSdk(bool success, const std::string& action);

}  // namespace hik_tm56_driver
