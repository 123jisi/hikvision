CXX ?= g++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra -pthread
ROOT := ..
HOST_ARCH := $(shell uname -m)
ifeq ($(HOST_ARCH),x86_64)
SDK_ARCH ?= x86_64
AUXILIARY_LOAD_PATHS_REQUIRED := 1
else ifeq ($(HOST_ARCH),aarch64)
SDK_ARCH ?= aarch64
AUXILIARY_LOAD_PATHS_REQUIRED := 0
else
$(error Unsupported architecture $(HOST_ARCH); expected x86_64 or aarch64)
endif
SDK_ROOT ?= $(ROOT)/sdk/$(SDK_ARCH)
SDK_INC := $(SDK_ROOT)/include
SDK_LIB := $(SDK_ROOT)/lib
SDK_DEFINES := -DHIK_TM56_SDK_ARCH=\"$(SDK_ARCH)\" \
	-DHIK_TM56_REQUIRE_AUXILIARY_LOAD_PATHS=$(AUXILIARY_LOAD_PATHS_REQUIRED)
BIN := bin

.PHONY: all clean

all: $(BIN)/hik_tm56_capture $(BIN)/hik_tm56_live

$(BIN):
	mkdir -p $(BIN)

$(BIN)/hik_tm56_capture: cpp/hik_tm56_capture.cpp cpp/tseq_writer.cpp cpp/tseq_writer.h | $(BIN)
	$(CXX) $(CXXFLAGS) $(SDK_DEFINES) -I$(SDK_INC) -Icpp \
		cpp/hik_tm56_capture.cpp cpp/tseq_writer.cpp \
		-L$(SDK_LIB) -lHCUSBSDK -Wl,-rpath,'$$ORIGIN/../../sdk/$(SDK_ARCH)/lib' -o $@

$(BIN)/hik_tm56_live: cpp/hik_tm56_live.cpp | $(BIN)
	$(CXX) $(CXXFLAGS) $(SDK_DEFINES) -I$(SDK_INC) cpp/hik_tm56_live.cpp \
		-L$(SDK_LIB) -lHCUSBSDK -Wl,-rpath,'$$ORIGIN/../../sdk/$(SDK_ARCH)/lib' -o $@

clean:
	rm -rf $(BIN)
