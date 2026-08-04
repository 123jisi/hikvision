cmake_minimum_required(VERSION 3.0.2)
project(hik_tm56_driver)

add_compile_options(-Wall -Wextra -Wpedantic)

find_package(catkin REQUIRED COMPONENTS
  camera_info_manager
  diagnostic_msgs
  diagnostic_updater
  image_transport
  message_generation
  roscpp
  sensor_msgs
  std_srvs
)

add_service_files(FILES
  GetThermometry.srv
  SetThermometry.srv
)

generate_messages()

catkin_package(
  INCLUDE_DIRS include
  LIBRARIES hik_tm56_sdk
  CATKIN_DEPENDS camera_info_manager diagnostic_msgs diagnostic_updater image_transport
                 message_runtime roscpp sensor_msgs std_srvs
)

string(TOLOWER "${CMAKE_SYSTEM_PROCESSOR}" HIK_TM56_SYSTEM_PROCESSOR)
if(HIK_TM56_SYSTEM_PROCESSOR MATCHES "^(x86_64|amd64)$")
  set(HIK_TM56_TARGET_ARCH "x86_64")
elseif(HIK_TM56_SYSTEM_PROCESSOR MATCHES "^(aarch64|arm64)$")
  set(HIK_TM56_TARGET_ARCH "aarch64")
else()
  message(FATAL_ERROR
    "Unsupported target architecture '${CMAKE_SYSTEM_PROCESSOR}'. "
    "hik_tm56_driver supports x86_64 and aarch64 only.")
endif()

set(HCUSBSDK_ARCH "auto" CACHE STRING
    "HCUSBSDK architecture: auto, x86_64, or aarch64")
set_property(CACHE HCUSBSDK_ARCH PROPERTY STRINGS auto x86_64 aarch64)
string(TOLOWER "${HCUSBSDK_ARCH}" HCUSBSDK_ARCH)
if(HCUSBSDK_ARCH STREQUAL "auto")
  set(HCUSBSDK_ARCH "${HIK_TM56_TARGET_ARCH}")
elseif(HCUSBSDK_ARCH MATCHES "^(amd64|x64)$")
  set(HCUSBSDK_ARCH "x86_64")
elseif(HCUSBSDK_ARCH MATCHES "^(arm64|armv8|armv8-a)$")
  set(HCUSBSDK_ARCH "aarch64")
elseif(NOT HCUSBSDK_ARCH MATCHES "^(x86_64|aarch64)$")
  message(FATAL_ERROR
    "Invalid HCUSBSDK_ARCH='${HCUSBSDK_ARCH}'; use auto, x86_64, or aarch64.")
endif()

if(NOT HCUSBSDK_ARCH STREQUAL HIK_TM56_TARGET_ARCH)
  message(FATAL_ERROR
    "HCUSBSDK_ARCH='${HCUSBSDK_ARCH}' does not match target architecture "
    "'${HIK_TM56_TARGET_ARCH}'. Select the SDK for the target, not the build host.")
endif()

get_filename_component(HIK_TM56_REPOSITORY_ROOT
  "${CMAKE_CURRENT_SOURCE_DIR}/../../.." ABSOLUTE)
set(HIK_TM56_BUNDLED_SDK_ROOT
  "${HIK_TM56_REPOSITORY_ROOT}/sdk/${HCUSBSDK_ARCH}")
set(HCUSBSDK_ROOT "${HIK_TM56_BUNDLED_SDK_ROOT}" CACHE PATH
    "HCUSBSDK distribution root containing include/ and lib/")
get_filename_component(HCUSBSDK_ROOT "${HCUSBSDK_ROOT}" ABSOLUTE)
set(HCUSBSDK_INCLUDE_DIR "" CACHE PATH
    "Optional HCUSBSDK include directory override")
set(HCUSBSDK_LIBRARY_DIR "" CACHE PATH
    "Optional HCUSBSDK shared-library directory override")
if(HCUSBSDK_INCLUDE_DIR STREQUAL "")
  set(HCUSBSDK_INCLUDE_DIR "${HCUSBSDK_ROOT}/include")
else()
  get_filename_component(HCUSBSDK_INCLUDE_DIR "${HCUSBSDK_INCLUDE_DIR}" ABSOLUTE)
endif()
if(HCUSBSDK_LIBRARY_DIR STREQUAL "")
  set(HCUSBSDK_LIBRARY_DIR "${HCUSBSDK_ROOT}/lib")
else()
  get_filename_component(HCUSBSDK_LIBRARY_DIR "${HCUSBSDK_LIBRARY_DIR}" ABSOLUTE)
endif()
set(HCUSBSDK_LIBRARY "${HCUSBSDK_LIBRARY_DIR}/libHCUSBSDK.so")

if(NOT EXISTS "${HCUSBSDK_INCLUDE_DIR}/HCUsbSDK.h")
  message(FATAL_ERROR "HCUsbSDK.h not found under HCUSBSDK_ROOT=${HCUSBSDK_ROOT}")
endif()
if(NOT EXISTS "${HCUSBSDK_LIBRARY}")
  message(FATAL_ERROR "libHCUSBSDK.so not found in ${HCUSBSDK_LIBRARY_DIR}")
endif()

if(CMAKE_READELF)
  execute_process(
    COMMAND "${CMAKE_COMMAND}" -E env LC_ALL=C "${CMAKE_READELF}" -h
            "${HCUSBSDK_LIBRARY}"
    RESULT_VARIABLE HCUSBSDK_READELF_RESULT
    OUTPUT_VARIABLE HCUSBSDK_ELF_HEADER
    ERROR_VARIABLE HCUSBSDK_READELF_ERROR
  )
  if(NOT HCUSBSDK_READELF_RESULT EQUAL 0)
    message(FATAL_ERROR
      "Unable to inspect ${HCUSBSDK_LIBRARY}: ${HCUSBSDK_READELF_ERROR}")
  elseif(HCUSBSDK_ARCH STREQUAL "x86_64" AND
         NOT HCUSBSDK_ELF_HEADER MATCHES "Machine:[ ]+Advanced Micro Devices X86-64")
    message(FATAL_ERROR
      "${HCUSBSDK_LIBRARY} is not an x86_64 ELF library.")
  elseif(HCUSBSDK_ARCH STREQUAL "aarch64" AND
         NOT HCUSBSDK_ELF_HEADER MATCHES "Machine:[ ]+AArch64")
    message(FATAL_ERROR
      "${HCUSBSDK_LIBRARY} is not an aarch64 ELF library.")
  endif()
endif()

file(GLOB HCUSBSDK_RUNTIME_LIBRARIES
  "${HCUSBSDK_LIBRARY_DIR}/*.so"
  "${HCUSBSDK_LIBRARY_DIR}/*.so.*")
if(NOT HCUSBSDK_RUNTIME_LIBRARIES)
  message(FATAL_ERROR "No HCUSBSDK runtime libraries found in ${HCUSBSDK_LIBRARY_DIR}")
endif()

# Vendor binaries may have been built on a newer Linux distribution than the
# target.  Detect this during configuration instead of failing near the end of
# the link with a long list of unresolved versioned glibc symbols.
if(CMAKE_READELF AND NOT CMAKE_CROSSCOMPILING)
  set(HCUSBSDK_REQUIRED_GLIBC_VERSION "0")
  foreach(HCUSBSDK_RUNTIME_LIBRARY IN LISTS HCUSBSDK_RUNTIME_LIBRARIES)
    execute_process(
      COMMAND "${CMAKE_COMMAND}" -E env LC_ALL=C "${CMAKE_READELF}"
              --version-info "${HCUSBSDK_RUNTIME_LIBRARY}"
      RESULT_VARIABLE HCUSBSDK_VERSION_INFO_RESULT
      OUTPUT_VARIABLE HCUSBSDK_VERSION_INFO
      ERROR_QUIET
    )
    if(HCUSBSDK_VERSION_INFO_RESULT EQUAL 0)
      string(REGEX MATCHALL "GLIBC_[0-9]+\\.[0-9]+"
        HCUSBSDK_GLIBC_REQUIREMENTS "${HCUSBSDK_VERSION_INFO}")
      foreach(HCUSBSDK_GLIBC_REQUIREMENT IN LISTS HCUSBSDK_GLIBC_REQUIREMENTS)
        string(REPLACE "GLIBC_" "" HCUSBSDK_GLIBC_REQUIREMENT_VERSION
          "${HCUSBSDK_GLIBC_REQUIREMENT}")
        if(HCUSBSDK_REQUIRED_GLIBC_VERSION VERSION_LESS
           HCUSBSDK_GLIBC_REQUIREMENT_VERSION)
          set(HCUSBSDK_REQUIRED_GLIBC_VERSION
            "${HCUSBSDK_GLIBC_REQUIREMENT_VERSION}")
        endif()
      endforeach()
    endif()
  endforeach()

  find_program(HIK_TM56_GETCONF_EXECUTABLE getconf)
  if(HIK_TM56_GETCONF_EXECUTABLE AND
     NOT HCUSBSDK_REQUIRED_GLIBC_VERSION STREQUAL "0")
    execute_process(
      COMMAND "${HIK_TM56_GETCONF_EXECUTABLE}" GNU_LIBC_VERSION
      RESULT_VARIABLE HIK_TM56_GETCONF_RESULT
      OUTPUT_VARIABLE HIK_TM56_GLIBC_OUTPUT
      OUTPUT_STRIP_TRAILING_WHITESPACE
      ERROR_QUIET
    )
    if(HIK_TM56_GETCONF_RESULT EQUAL 0)
      string(REGEX MATCH "[0-9]+\\.[0-9]+" HIK_TM56_SYSTEM_GLIBC_VERSION
        "${HIK_TM56_GLIBC_OUTPUT}")
      if(HIK_TM56_SYSTEM_GLIBC_VERSION VERSION_LESS
         HCUSBSDK_REQUIRED_GLIBC_VERSION)
        message(FATAL_ERROR
          "HCUSBSDK ${HCUSBSDK_ARCH} requires GLIBC_${HCUSBSDK_REQUIRED_GLIBC_VERSION}, "
          "but this system provides glibc ${HIK_TM56_SYSTEM_GLIBC_VERSION}. "
          "The vendor binaries are ABI-incompatible with this OS; linker flags "
          "cannot fix this and the system glibc must not be replaced in place. "
          "Use an HCUSBSDK built for glibc <= ${HIK_TM56_SYSTEM_GLIBC_VERSION}, "
          "or run the driver in an OS/userland that provides glibc >= "
          "${HCUSBSDK_REQUIRED_GLIBC_VERSION}.")
      endif()
      message(STATUS
        "hik_tm56_driver: glibc system=${HIK_TM56_SYSTEM_GLIBC_VERSION}, "
        "SDK minimum=${HCUSBSDK_REQUIRED_GLIBC_VERSION}")
    endif()
  endif()
endif()

if(HCUSBSDK_ARCH STREQUAL "x86_64")
  set(HIK_TM56_REQUIRE_AUXILIARY_LOAD_PATHS 1)
else()
  set(HIK_TM56_REQUIRE_AUXILIARY_LOAD_PATHS 0)
endif()

message(STATUS "hik_tm56_driver: target=${HIK_TM56_TARGET_ARCH}, SDK arch=${HCUSBSDK_ARCH}")
message(STATUS "hik_tm56_driver: SDK include=${HCUSBSDK_INCLUDE_DIR}")
message(STATUS "hik_tm56_driver: SDK libraries=${HCUSBSDK_LIBRARY_DIR}")

add_library(hik_tm56_sdk
  src/sdk_runtime.cpp
  src/device.cpp
  src/stream.cpp
  src/frame_parser.cpp
  src/output_resolution.cpp
)
target_compile_features(hik_tm56_sdk PUBLIC cxx_std_17)
target_compile_definitions(hik_tm56_sdk PRIVATE
  HIK_TM56_DEFAULT_SDK_LIB_DIR="${HCUSBSDK_LIBRARY_DIR}"
  HIK_TM56_SDK_ARCH="${HCUSBSDK_ARCH}"
  HIK_TM56_REQUIRE_AUXILIARY_LOAD_PATHS=${HIK_TM56_REQUIRE_AUXILIARY_LOAD_PATHS}
)
target_include_directories(hik_tm56_sdk
  PUBLIC include
  PRIVATE "${HCUSBSDK_INCLUDE_DIR}"
)
target_link_libraries(hik_tm56_sdk "${HCUSBSDK_LIBRARY}" pthread)
set_target_properties(hik_tm56_sdk PROPERTIES
  BUILD_RPATH "${HCUSBSDK_LIBRARY_DIR}"
  INSTALL_RPATH "\$ORIGIN/hik_tm56_driver/sdk"
)

add_executable(hik_tm56_node src/hik_tm56_node.cpp)
target_compile_features(hik_tm56_node PUBLIC cxx_std_17)
add_dependencies(hik_tm56_node ${${PROJECT_NAME}_EXPORTED_TARGETS} ${catkin_EXPORTED_TARGETS})
target_include_directories(hik_tm56_node PRIVATE include ${catkin_INCLUDE_DIRS})
target_link_libraries(hik_tm56_node hik_tm56_sdk ${catkin_LIBRARIES})
set_target_properties(hik_tm56_node PROPERTIES
  BUILD_RPATH "${HCUSBSDK_LIBRARY_DIR}"
  INSTALL_RPATH "\$ORIGIN/..:\$ORIGIN/sdk"
  LINK_FLAGS "-Wl,--disable-new-dtags"
)

if(CATKIN_ENABLE_TESTING)
  catkin_add_gtest(frame_parser_test test/frame_parser_test.cpp)
  if(TARGET frame_parser_test)
    target_compile_features(frame_parser_test PUBLIC cxx_std_17)
    target_include_directories(frame_parser_test PRIVATE include)
    target_link_libraries(frame_parser_test hik_tm56_sdk)
  endif()
  catkin_add_gtest(output_resolution_test test/output_resolution_test.cpp)
  if(TARGET output_resolution_test)
    target_compile_features(output_resolution_test PUBLIC cxx_std_17)
    target_include_directories(output_resolution_test PRIVATE include)
    target_link_libraries(output_resolution_test hik_tm56_sdk)
  endif()
endif()

install(TARGETS hik_tm56_sdk hik_tm56_node
  ARCHIVE DESTINATION ${CATKIN_PACKAGE_LIB_DESTINATION}
  LIBRARY DESTINATION ${CATKIN_PACKAGE_LIB_DESTINATION}
  RUNTIME DESTINATION ${CATKIN_PACKAGE_BIN_DESTINATION}
)
install(FILES ${HCUSBSDK_RUNTIME_LIBRARIES}
  DESTINATION ${CATKIN_PACKAGE_BIN_DESTINATION}/sdk
)
if(EXISTS "${HCUSBSDK_LIBRARY_DIR}/log4cxx.properties")
  install(FILES "${HCUSBSDK_LIBRARY_DIR}/log4cxx.properties"
    DESTINATION ${CATKIN_PACKAGE_BIN_DESTINATION}/sdk
  )
endif()
install(DIRECTORY include/${PROJECT_NAME}/
  DESTINATION ${CATKIN_PACKAGE_INCLUDE_DESTINATION}
)
install(DIRECTORY launch config
  DESTINATION ${CATKIN_PACKAGE_SHARE_DESTINATION}
)
catkin_install_python(PROGRAMS
  scripts/tm56_ros_preview.py
  scripts/verify_topics.py
  DESTINATION ${CATKIN_PACKAGE_BIN_DESTINATION}
)
