LOCAL_PATH := $(call my-dir)
include $(CLEAR_VARS)
LOCAL_MODULE := CJPsychologicalEffects
LOCAL_SRC_FILES := src/plugin.cpp aml/template_of_mod/mod/config.cpp
LOCAL_C_INCLUDES := $(LOCAL_PATH)/sdk $(LOCAL_PATH)/aml/template_of_mod
LOCAL_CPP_EXTENSION := .cpp
LOCAL_CPPFLAGS += -std=c++17 -O2 -DNDEBUG
LOCAL_LDLIBS += -llog -ldl -lOpenSLES -lz
include $(BUILD_SHARED_LIBRARY)
