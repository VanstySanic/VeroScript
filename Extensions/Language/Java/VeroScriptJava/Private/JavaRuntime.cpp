// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "JavaInternal.h"
#include "VeroScriptJavaContract.h"

using namespace VeroScript::Java;

JAVA_RESULT(jint, abiVersion, (JNIEnv* Env, jclass),
	return static_cast<jint>(vs_interop_get_abi_version());
)
JAVA_RESULT(jint, bridgeAbi, (JNIEnv* Env, jclass),
	return 1;
)
JAVA_RESULT(jstring, bridgeFingerprint, (JNIEnv* Env, jclass),
	return Text(Env, std::string(VS_JAVA_JNI_CONTRACT));
)
JAVA_RESULT(jstring, runtimeVersion, (JNIEnv* Env, jclass),
	return Text(Env, vs_interop_get_runtime_version());
)
JAVA_RESULT(jstring, hostPlatform, (JNIEnv* Env, jclass),
	return Text(Env, vs_interop_get_host_platform());
)
JAVA_RESULT(jlong, capabilities, (JNIEnv* Env, jclass),
	return static_cast<jlong>(vs_interop_get_capabilities());
)
JAVA_RESULT(jlong, compileCapabilities, (JNIEnv* Env, jclass),
	return static_cast<jlong>(vs_interop_get_compile_capabilities());
)
JAVA_RESULT(jstring, language, (JNIEnv* Env, jclass),
	return Text(Env, vs_interop_locale_get_language());
)
JAVA_VOID(setLanguage, (JNIEnv* Env, jclass, jstring Language),
	auto Name = ReadText(Env, Language);
	Check(vs_interop_locale_set_language(View(Name)));
)
JAVA_RESULT(jstring, availableLanguages, (JNIEnv* Env, jclass),
	vs_interop_buffer *Output = nullptr;
	auto Status = vs_interop_locale_get_available_languages(&Output);
	std::unique_ptr<vs_interop_buffer, decltype(&vs_interop_buffer_destroy)> Owner(Output, vs_interop_buffer_destroy);
	Check(Status);
	return BufferText(Env, Owner.release());
)
JAVA_RESULT(jstring, translate, (JNIEnv* Env, jclass, jstring Input),
	auto Message = ReadText(Env, Input);
	vs_interop_buffer *Output = nullptr;
	auto Status = vs_interop_locale_translate(View(Message), &Output);
	std::unique_ptr<vs_interop_buffer, decltype(&vs_interop_buffer_destroy)> Owner(Output, vs_interop_buffer_destroy);
	Check(Status);
	return BufferText(Env, Owner.release());
)
JAVA_VOID(catalogs, (JNIEnv* Env, jclass, jstring Directory, jboolean Merge, jboolean Override),
	auto Path = ReadText(Env, Directory);
	vs_interop_buffer *Error = nullptr;
	auto Status = Merge ? vs_interop_locale_merge_catalog_directory(View(Path), Override, &Error)
						: vs_interop_locale_load_catalog_directory(View(Path), &Error);
	std::unique_ptr<vs_interop_buffer, decltype(&vs_interop_buffer_destroy)> Owner(Error, vs_interop_buffer_destroy);
	if (Status != VS_INTEROP_STATUS_OK && Error)
	{
		auto Message = vs_interop_buffer_view(Error);
		throw FError(Status, std::string(reinterpret_cast<const char *>(Message.data), static_cast<size_t>(Message.size)));
	}
	Check(Status);
)

