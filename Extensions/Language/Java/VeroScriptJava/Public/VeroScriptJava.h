// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include <jni.h>
#include <stdint.h>

#if defined(_WIN32)
#if defined(VS_JAVA_BUILD)
#define VS_JAVA_API __declspec(dllexport)
#else
#define VS_JAVA_API __declspec(dllimport)
#endif
#else
#define VS_JAVA_API __attribute__((visibility("default")))
#endif

#ifdef __cplusplus
extern "C" {
#endif

/** Retains a matching Interop native service and returns an owning NativeService.
 * Kind: 0=module environment, 1=AOT program, 2=annotation, 3=compile processing.
 * Call on a Java-attached thread in the SDK/application class loader. The input
 * remains owned by the caller. NULL indicates a pending Java exception.
 * This factory accepts opaque Interop service handles, never Core object layouts.
 */
VS_JAVA_API jobject JNICALL veroscript_java_retain_service(JNIEnv* env, uint32_t kind, const void* service);

#ifdef __cplusplus
}
#endif

