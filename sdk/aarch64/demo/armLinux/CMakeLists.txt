cmake_minimum_required(VERSION 3.16)

#SET(CMAKE_TOOLCHAIN_FILE "../ToolChain/ToolChain.cmake")

#项目名称
PROJECT(UsbDemo)
#SET(USE_STATIC_LIB_LINKAGE ON)

#添加编译选项
ADD_DEFINITIONS("-Wall -fPIC")
ADD_DEFINITIONS("-DNETBSD -D_LARGEFILE_SOURCE -D_LARGE_FILES")

#SET(CMAKE_CXX_FLAGS "-lpthread -Wall -lrt")

SET(LIBRARY_OUTPUT_PATH ../../library/harmony/arm64-v8a)

INCLUDE_DIRECTORIES(
		../../include
)

AUX_SOURCE_DIRECTORY(./ demo)

add_executable(UsbDemo ${demo})

add_library(HCUSBSDK SHARED IMPORTED)
set_target_properties(HCUSBSDK
    PROPERTIES
    IMPORTED_LOCATION ${CMAKE_CURRENT_SOURCE_DIR}/../../library/harmony/arm64-v8a/libHCUSBSDK.so)

TARGET_LINK_LIBRARIES(UsbDemo PUBLIC HCUSBSDK)

