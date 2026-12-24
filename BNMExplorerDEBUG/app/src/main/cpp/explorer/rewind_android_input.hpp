#pragma once
#include <jni.h>

extern "C" void bnm_rewind_note_application(JNIEnv* env, jobject context, jobject info, jint flags) noexcept;
const char* rewind_auto_input_request() noexcept;
const char* rewind_auto_input_reason() noexcept;
