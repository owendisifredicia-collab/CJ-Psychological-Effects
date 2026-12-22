LOCAL_PATH := $(call my-dir)
include $(CLEAR_VARS)
LOCAL_MODULE := CJPsychologicalEffects
LOCAL_SRC_FILES := src/plugin.cpp sdk/mod/logger.cpp sdk/mod/config.cpp
LOCAL_C_INCLUDES := $(LOCAL_PATH)/sdk
LOCAL_CPP_EXTENSION := .cpp
LOCAL_CPPFLAGS += -std=c++17 -O2 -DNDEBUG
LOCAL_LDLIBS += -llog
include $(BUILD_SHARED_LIBRARY)
