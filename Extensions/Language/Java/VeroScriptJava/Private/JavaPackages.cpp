// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "JavaInternal.h"

using namespace VeroScript::Java;

namespace
{
	void CheckBufferError(vs_interop_status Status, vs_interop_buffer *Error)
	{
		if (Status == VS_INTEROP_STATUS_OK) return;
		if (Error)
		{
			auto Message = vs_interop_buffer_view(Error);
			throw FError(Status, std::string(reinterpret_cast<const char *>(Message.data), static_cast<size_t>(Message.size)));
		}
		Check(Status);
	}
	void ReleaseService(void *Service, jint Kind)
	{
		switch (Kind)
		{
		case 0:
			{
				vs_interop_module_environment_release(static_cast<vs_interop_module_environment *>(Service));
				break;
			}
		case 1:
			{
				vs_interop_aot_program_release(static_cast<vs_interop_aot_program *>(Service));
				break;
			}
		case 2:
			{
				vs_interop_annotation_service_release(static_cast<vs_interop_annotation_service *>(Service));
				break;
			}
		case 3:
			{
				vs_interop_compile_processing_service_release(static_cast<vs_interop_compile_processing_service *>(Service));
				break;
			}
		default:
			{
				throw FError(VS_INTEROP_STATUS_INVALID_ARGUMENT, "Unknown native service kind");
			}
		}
	}
} // namespace

JAVA_RESULT(jlong, packageRead, (JNIEnv * Env, jclass, jbyteArray Input, jlong Services, jstring Signatures),
	auto Data = ReadBytes(Env, Input);
	vs_interop_package *Output = nullptr;
	vs_interop_buffer *Error = nullptr;
	vs_interop_status Status;
	if (Services)
	{
		auto SignatureText = ReadText(Env, Signatures);
		Status = vs_interop_application_read({Data.data(), static_cast<uint64_t>(Data.size())}, View(SignatureText),
			Pointer<vs_interop_application_services>(Services), &Output, &Error);
	}
	else
	{
		Status = vs_interop_package_read({Data.data(), static_cast<uint64_t>(Data.size())}, &Output, &Error);
	}
	std::unique_ptr<vs_interop_buffer, decltype(&vs_interop_buffer_destroy)> ErrorOwner(Error, vs_interop_buffer_destroy);
	std::unique_ptr<vs_interop_package, decltype(&vs_interop_package_destroy)> Owner(Output, vs_interop_package_destroy);
	CheckBufferError(Status, Error);
	return Handle(Owner.release());
)
JAVA_VOID(packageDestroy, (JNIEnv * Env, jclass, jlong Raw),
	vs_interop_package_destroy(Pointer<vs_interop_package>(Raw));
)
JAVA_RESULT(jstring, packageName, (JNIEnv * Env, jclass, jlong Raw),
	return Text(Env, vs_interop_package_get_name(Pointer<vs_interop_package>(Raw)));
)
JAVA_RESULT(jlong, packageVersion, (JNIEnv * Env, jclass, jlong Raw),
	return static_cast<jlong>(vs_interop_package_get_version(Pointer<vs_interop_package>(Raw)));
)
JAVA_RESULT(jint, packageKind, (JNIEnv * Env, jclass, jlong Raw),
	return static_cast<jint>(vs_interop_package_get_kind(Pointer<vs_interop_package>(Raw)));
)
JAVA_RESULT(jobjectArray, packageMetadataKeys, (JNIEnv * Env, jclass, jlong Raw),
	auto *Package = Pointer<vs_interop_package>(Raw);
	auto Size = vs_interop_package_metadata_count(Package);
	FLocal Type(Env, Env->FindClass("java/lang/String"));
	CheckJvm(Env);
	auto Output = Env->NewObjectArray(ArraySize(Size), static_cast<jclass>(Type.Value), nullptr);
	CheckJvm(Env);
	for (uint64_t Index = 0; Index < Size; ++Index)
	{
		vs_interop_package_metadata Metadata{};
		Check(vs_interop_package_get_metadata(Package, Index, &Metadata));
		FLocal Key(Env, Text(Env, Metadata.key));
		Env->SetObjectArrayElement(Output, static_cast<jsize>(Index), Key.Value);
		CheckJvm(Env);
	}
	return Output;
)
JAVA_RESULT(jbyteArray, packageMetadata, (JNIEnv * Env, jclass, jlong Raw, jlong Index),
	vs_interop_package_metadata Metadata{};
	Check(vs_interop_package_get_metadata(Pointer<vs_interop_package>(Raw), Nonnegative(Index), &Metadata));
	return Bytes(Env, Metadata.value.data, Metadata.value.size);
)
JAVA_RESULT(jbyteArray, packageSignedBytes, (JNIEnv * Env, jclass, jlong Raw),
	auto Data = vs_interop_package_get_canonical_signed_bytes(Pointer<vs_interop_package>(Raw));
	return Bytes(Env, Data.data, Data.size);
)
JAVA_RESULT(jintArray, sessionPackage, (JNIEnv * Env, jclass, jlong Raw, jlong Package, jstring Label, jboolean Reload),
	auto &State = Session(Raw);
	auto Path = ReadText(Env, Label);
	vs_interop_run_result Result{};
	Result.struct_size = sizeof(Result);
	auto Status = Reload ? vs_interop_session_reload_package(State.Session, Pointer<vs_interop_package>(Package), View(Path), &Result)
						 : vs_interop_session_load_package(State.Session, Pointer<vs_interop_package>(Package), View(Path), &Result);
	State.Finish();
	return RunResult(Env, Status, Result);
)
JAVA_RESULT(jbyteArray, sessionBuildPackage, (JNIEnv * Env, jclass, jlong Raw, jstring Path, jobject Input),
	auto &State = Session(Raw);
	auto Source = ReadText(Env, Path);
	FDescriptors Pool(Env, &State);
	vs_interop_package_build_options Options{};
	Options.struct_size = sizeof(Options);
	Options.kind = static_cast<uint32_t>(Int(Env, Input, "kind"));
	Options.package_name = Pool.String(Input, "name");
	Options.package_version = static_cast<uint64_t>(Long(Env, Input, "version"));
	Options.strip_debug_info = Boolean(Env, Input, "stripDebugInfo");
	FLocal Metadata(Env, Object(Env, Input, "metadata", "()Ljava/util/Map;"));
	FLocal Entries(Env, Object(Env, Metadata.Value, "entrySet", "()Ljava/util/Set;"));
	FLocal Array(Env, Items(Env, Entries.Value));
	auto ItemsArray = static_cast<jobjectArray>(Array.Value);
	auto Size = Env->GetArrayLength(ItemsArray);
	std::deque<std::vector<uint8_t>> Data;
	std::vector<vs_interop_package_metadata> NativeMetadata;
	NativeMetadata.reserve(static_cast<size_t>(Size));
	for (jsize Index = 0; Index < Size; ++Index)
	{
		FLocal Entry(Env, Env->GetObjectArrayElement(ItemsArray, Index));
		CheckJvm(Env);
		FLocal Key(Env, Object(Env, Entry.Value, "getKey", "()Ljava/lang/Object;"));
		FLocal Value(Env, Object(Env, Entry.Value, "getValue", "()Ljava/lang/Object;"));
		Data.push_back(ReadBytes(Env, static_cast<jbyteArray>(Value.Value)));
		NativeMetadata.push_back({Pool.Save(ReadText(Env, static_cast<jstring>(Key.Value))),
			{Data.back().data(), static_cast<uint64_t>(Data.back().size())}});
	}
	Options.host_metadata = NativeMetadata.data();
	Options.host_metadata_count = NativeMetadata.size();
	vs_interop_buffer *Output = nullptr;
	vs_interop_run_result Result{};
	Result.struct_size = sizeof(Result);
	auto Status = vs_interop_session_build_package_file(State.Session, View(Source), &Options, &Output, &Result);
	std::unique_ptr<vs_interop_buffer, decltype(&vs_interop_buffer_destroy)> Owner(Output, vs_interop_buffer_destroy);
	State.Finish();
	CheckRun(Status, Result, State.Session);
	return BufferBytes(Env, Owner.release());
)
JAVA_RESULT(jlong, applicationServices, (JNIEnv * Env, jclass, jstring Options, jlong Environment),
	auto Json = ReadText(Env, Options);
	vs_interop_application_services *Output = nullptr;
	vs_interop_buffer *Error = nullptr;
	auto Status = vs_interop_application_services_create(View(Json), Environment ? Pointer<vs_interop_module_environment>(Environment) : nullptr, &Output, &Error);
	std::unique_ptr<vs_interop_buffer, decltype(&vs_interop_buffer_destroy)> ErrorOwner(Error, vs_interop_buffer_destroy);
	CheckBufferError(Status, Error);
	return Handle(Output);
)
JAVA_VOID(applicationServicesDestroy, (JNIEnv * Env, jclass, jlong Raw),
	vs_interop_application_services_destroy(Pointer<vs_interop_application_services>(Raw));
)
JAVA_RESULT(jintArray, sessionApplication, (JNIEnv * Env, jclass, jlong Raw, jstring Path, jlong Services),
	auto &State = Session(Raw);
	auto File = ReadText(Env, Path);
	vs_interop_run_result Result{};
	Result.struct_size = sizeof(Result);
	auto Status = vs_interop_session_load_application(State.Session, View(File), Pointer<vs_interop_application_services>(Services), &Result);
	State.Finish();
	return RunResult(Env, Status, Result);)
JAVA_VOID(serviceRelease, (JNIEnv * Env, jclass, jlong Raw, jint Kind),
	ReleaseService(Pointer<void>(Raw), Kind);)
JAVA_VOID(sessionService, (JNIEnv * Env, jclass, jlong Raw, jlong Input, jint Kind),
	auto &State = Session(Raw);
	auto *Service = Input ? Pointer<void>(Input) : nullptr;
	switch (Kind)
	{
	case 1:
		{
			Check(vs_interop_session_set_aot_program(State.Session, static_cast<vs_interop_aot_program *>(Service)), State.Session);
			break;
		}
	case 2:
		{
			Check(vs_interop_session_set_annotation_service(State.Session, static_cast<vs_interop_annotation_service *>(Service)), State.Session);
			break;
		}
	case 3:
		{
			Check(vs_interop_session_set_compile_processing_service(State.Session, static_cast<vs_interop_compile_processing_service *>(Service)), State.Session);
			break;
		}
	default:
		{
			throw FError(VS_INTEROP_STATUS_INVALID_ARGUMENT, "Use configure(configuration, environment) to replace a module environment");
		}
	}
)

#include "VeroScriptJava.h"

extern "C" VS_JAVA_API jobject JNICALL veroscript_java_retain_service(JNIEnv *Env, uint32_t Kind, const void *Input)
{
	return Guard<jobject>(Env, [&]() -> jobject
		{
			if (!Input)
			{
				throw FError(VS_INTEROP_STATUS_INVALID_ARGUMENT, "Native service must not be null");
			}
			void *Output = nullptr;
			switch (Kind)
			{
			case 0:
				{
					vs_interop_module_environment *Service = nullptr;
					Check(vs_interop_module_environment_retain(static_cast<const vs_interop_module_environment *>(Input), &Service));
					Output = Service;
					break;
				}
			case 1:
				{
					vs_interop_aot_program *Service = nullptr;
					Check(vs_interop_aot_program_retain(static_cast<const vs_interop_aot_program *>(Input), &Service));
					Output = Service;
					break;
				}
			case 2:
				{
					vs_interop_annotation_service *Service = nullptr;
					Check(vs_interop_annotation_service_retain(static_cast<const vs_interop_annotation_service *>(Input), &Service));
					Output = Service;
					break;
				}
			case 3:
				{
					vs_interop_compile_processing_service *Service = nullptr;
					Check(vs_interop_compile_processing_service_retain(static_cast<const vs_interop_compile_processing_service *>(Input), &Service));
					Output = Service;
					break;
				}
			default:
				{
					throw FError(VS_INTEROP_STATUS_INVALID_ARGUMENT, "Unknown native service kind");
				}
			}
			try
			{
				FLocal Type(Env, Env->FindClass("org/veroscript/NativeService"));
				CheckJvm(Env);
				auto Constructor = Env->GetMethodID(static_cast<jclass>(Type.Value), "<init>", "(JI)V");
				CheckJvm(Env);
				auto Result = Env->NewObject(static_cast<jclass>(Type.Value), Constructor, Handle(Output), static_cast<jint>(Kind));
				CheckJvm(Env);
				return Result;
			}
			catch (...)
			{
				ReleaseService(Output, static_cast<jint>(Kind));
				throw;
			}
		});
}
