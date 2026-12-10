// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptInterop.h"

#include <jni.h>

// Deliberately compatible Interop version but incompatible private JNI bridge.
extern "C" JNIEXPORT jint JNICALL Java_org_veroscript_Native_abiVersion(JNIEnv*, jclass)
{
	return static_cast<jint>(VS_INTEROP_ABI_VERSION);
}

extern "C" JNIEXPORT jint JNICALL Java_org_veroscript_Native_bridgeAbi(JNIEnv*, jclass)
{
	return 2;
}
