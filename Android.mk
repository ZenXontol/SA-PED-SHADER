LOCAL_PATH := $(call my-dir)
include $(CLEAR_VARS)
LOCAL_CPP_EXTENSION := .cpp .cc
LOCAL_MODULE    := sa_ped_endfield
# Baseline v0.1.0: only the entry point and the logger. No plugin-sdk, no ImGui, no hooks.
LOCAL_SRC_FILES := src/main.cpp \
                   mod/logger.cpp
LOCAL_CFLAGS += -O2 -DNDEBUG -std=c++17
LOCAL_CPPFLAGS += -Wall -Wextra -Wno-unused-parameter -fvisibility=hidden -fvisibility-inlines-hidden
LOCAL_C_INCLUDES += $(LOCAL_PATH) $(LOCAL_PATH)/mod/thirdparty
LOCAL_LDLIBS += -llog
# Keep libc++ and other static-library symbols private, so plugins built with different NDKs can't interpose each other.
LOCAL_LDFLAGS += -Wl,--exclude-libs,ALL
include $(BUILD_SHARED_LIBRARY)
