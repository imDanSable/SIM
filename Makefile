# If RACK_DIR is not defined when calling the Makefile, default to two directories above
RACK_DIR ?= ../..
export RACK_DIR

# FLAGS will be passed to both the C and C++ compiler
FLAGS +=
CFLAGS +=
CXXFLAGS +=

# Careful about linking to shared libraries, since you can't assume much about the user's environment and library search path.
# Static libraries are fine, but they should be added to this plugin's build system.
LDFLAGS +=

EXTRA_CXXFLAGS += -std=c++20

SOURCES += $(wildcard src/*.cpp src/*/*.cpp src/*/*/*.cpp)
DISTRIBUTABLES += res
DISTRIBUTABLES += presets
DISTRIBUTABLES += $(wildcard LICENSE*)

# Include the Rack plugin Makefile framework
include $(RACK_DIR)/plugin.mk
ifdef ARCH_WIN
	LDFLAGS += -lws2_32 -liphlpapi
endif

# Keep the plugin's existing object graph parallel by default.
JOBS ?= $(shell nproc 2>/dev/null || echo 1)
MAKEFLAGS += -j$(JOBS)


