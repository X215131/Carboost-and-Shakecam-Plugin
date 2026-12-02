LOCAL_PATH := $(call my-dir)

include $(CLEAR_VARS)
LOCAL_MODULE     := car_boost
LOCAL_SRC_FILES  := carboost.cpp include/mod/logger.cpp
LOCAL_C_INCLUDES := $(LOCAL_PATH)/include
LOCAL_LDLIBS     := -llog
include $(BUILD_SHARED_LIBRARY)

include $(CLEAR_VARS)
LOCAL_MODULE     := dynamic_shake
LOCAL_SRC_FILES  := shake.cpp include/mod/logger.cpp
LOCAL_C_INCLUDES := $(LOCAL_PATH)/include
LOCAL_LDLIBS     := -llog
include $(BUILD_SHARED_LIBRARY)
