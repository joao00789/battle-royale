#pragma once
#include <android/log.h>
#define BR_TAG "BR"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, BR_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, BR_TAG, __VA_ARGS__)
