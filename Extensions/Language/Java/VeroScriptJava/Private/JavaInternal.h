// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "VeroScriptInterop.h"
#include "org_veroscript_Native.h"

#include <atomic>
#include <cstdint>
#include <deque>
#include <limits>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

namespace VeroScript::Java
{
	struct FError : std::runtime_error
	{
		FError(uint32_t Status, const std::string &Message)
			: std::runtime_error(Message), Status(Status)
		{
		}

		uint32_t Status;
	};

	void CheckJvm(JNIEnv *Env);
	void TranslateException(JNIEnv *Env) noexcept;
	std::string ReadText(JNIEnv *Env, jstring Text);
	jstring Text(JNIEnv *Env, vs_interop_string_view View);
	jstring Text(JNIEnv *Env, const std::string &Value);
	jbyteArray Bytes(JNIEnv *Env, const void *Data, uint64_t Size);
	std::vector<uint8_t> ReadBytes(JNIEnv *Env, jbyteArray Value);
	jlongArray Longs(JNIEnv *Env, const std::vector<jlong> &Values);
	jsize ArraySize(uint64_t Size);
	jlong Count(uint64_t Value);
	uint64_t Nonnegative(jlong Value);
	jobject Object(JNIEnv *Env, jobject Value, const char *Name, const char *Signature);
	jlong Long(JNIEnv *Env, jobject Value, const char *Name);
	jint Int(JNIEnv *Env, jobject Value, const char *Name);
	bool Boolean(JNIEnv *Env, jobject Value, const char *Name);
	std::string String(JNIEnv *Env, jobject Value, const char *Name);
	jobjectArray Items(JNIEnv *Env, jobject List);
	jobject BoxLong(JNIEnv *Env, jlong Value);
	jobject BoxInt(JNIEnv *Env, jint Value);
	jobject BoxBoolean(JNIEnv *Env, bool Value);
	jobjectArray Objects(JNIEnv *Env, const std::vector<jobject> &Values);
	vs_interop_string_view View(const std::string &Value);
	std::string LastError(vs_interop_session *Session);
	void Check(vs_interop_status Status, vs_interop_session *Session = nullptr);
	void CheckRun(vs_interop_status Status, const vs_interop_run_result &Result, vs_interop_session *Session = nullptr);
	void CheckNested(vs_interop_status Status, const vs_interop_nested_result &Result);
	jintArray RunResult(JNIEnv *Env, vs_interop_status Status, const vs_interop_run_result &Result);
	jbyteArray BufferBytes(JNIEnv *Env, vs_interop_buffer *Buffer);
	jstring BufferText(JNIEnv *Env, vs_interop_buffer *Buffer);

	template <class T>
	T *Pointer(jlong Handle)
	{
		if (!Handle)
		{
			throw FError(VS_INTEROP_STATUS_INVALID_ARGUMENT, "Closed native handle");
		}
		return reinterpret_cast<T *>(static_cast<uintptr_t>(Handle));
	}
	template <class T>
	jlong Handle(T *Value)
	{
		return static_cast<jlong>(reinterpret_cast<uintptr_t>(Value));
	}
	inline vs_interop_value *Value(jlong Raw)
	{
		return Pointer<vs_interop_value>(Raw);
	}
	jobject GetHostObject(JNIEnv *Env, void *Raw);
	std::vector<vs_interop_value *> Values(JNIEnv *Env, jlongArray Array);

	struct FLocal
	{
		FLocal(JNIEnv *Env, jobject Value)
			: Env(Env), Value(Value)
		{
		}
		~FLocal()
		{
			if (Value)
			{
				Env->DeleteLocalRef(Value);
			}
		}
		FLocal(const FLocal &) = delete;
		FLocal &operator=(const FLocal &) = delete;

		JNIEnv *Env;
		jobject Value;
	};

	struct FValue
	{
		FValue()
		{
			Check(vs_interop_value_create(&Data));
		}
		~FValue()
		{
			if (Data)
			{
				vs_interop_value_destroy(Data);
			}
		}
		jlong Release()
		{
			auto Result = Handle(Data);
			Data = nullptr;
			return Result;
		}

		vs_interop_value *Data = nullptr;
	};

	struct FCallbackErrors
	{
		void Record(std::string_view Error) noexcept;
		void Check();

		std::mutex Mutex;
		std::string Message;
		bool Failed = false;
	};

	struct FSession;
	struct FSessionControl
	{
		std::mutex Mutex;
		unsigned ActiveCallables = 0;
		std::atomic<unsigned> ActiveCallbacks{0};
		bool Closing = false;
	};
	struct FCallback
	{
		FCallback(JNIEnv *Env, jobject Object, FSession *Session = nullptr);
		~FCallback();
		void Retain()
		{
			References.fetch_add(1, std::memory_order_relaxed);
		}
		void Release()
		{
			if (References.fetch_sub(1, std::memory_order_acq_rel) == 1)
			{
				delete this;
			}
		}

		std::atomic<unsigned> References{1};
		JavaVM *Vm = nullptr;
		jobject Object = nullptr;
		FSession *Session = nullptr;
		std::shared_ptr<FCallbackErrors> Errors;
		std::shared_ptr<FSessionControl> Control;
	};

	struct FSession
	{
		FCallback *Add(JNIEnv *Env, jobject Object);
		~FSession();
		void KeepProtocol(const vs_interop_host_type_protocol &Protocol);
		void RetainProtocols();
		void Finish();

		vs_interop_session *Session = nullptr;
		FCallback *Options = nullptr;
		std::unique_ptr<FCallback> Interceptor;
		std::unique_ptr<FCallback> MutationListener;
		std::vector<FCallback *> Callbacks;
		std::vector<FCallback *> PendingProtocols;
		std::shared_ptr<FCallbackErrors> Errors = std::make_shared<FCallbackErrors>();
		std::shared_ptr<FSessionControl> Control = std::make_shared<FSessionControl>();
	};
	inline FSession &Session(jlong Raw)
	{
		return *Pointer<FSession>(Raw);
	}

	struct FEnv
	{
		explicit FEnv(JavaVM *Vm);
		explicit FEnv(const FCallback &Callback);
		~FEnv();
		static bool InUnboundCallback();

		JavaVM *Vm;
		JNIEnv *Env = nullptr;
		bool Attached = false;

	private:
		std::shared_ptr<FSessionControl> ActiveSession;
		bool UnboundCallback = false;
	};
	std::string TakeException(JNIEnv *Env);
	jclass Bridge();
	void InitBridge(JNIEnv *Env);
	void DestroyBridge(JNIEnv *Env);
	jmethodID BridgeMethod(const char *Name);
	vs_interop_callback_result VS_INTEROP_CALL NativeCallback(vs_interop_call_context *, vs_interop_value *, void *) noexcept;
	vs_interop_callback_result VS_INTEROP_CALL GenericCallback(vs_interop_generic_type_context *, void *) noexcept;
	vs_interop_intercept_result VS_INTEROP_CALL InterceptCallback(vs_interop_intercept_context *, vs_interop_value *, void *) noexcept;
	void VS_INTEROP_CALL MutationCallback(const vs_interop_mutation_event *, void *) noexcept;
	vs_interop_callback_result VS_INTEROP_CALL SerializeCallback(vs_interop_external_serialize_context *, void *) noexcept;
	vs_interop_callback_result VS_INTEROP_CALL DeserializeCallback(vs_interop_external_deserialize_context *, void *) noexcept;
	void VS_INTEROP_CALL ReleaseCallback(void *) noexcept;
	FSession &GenericSession(vs_interop_generic_type_context *);

	/** Keeps descriptor backing arrays and strings stable through one synchronous C call. */
	struct FDescriptors
	{
		explicit FDescriptors(JNIEnv *Env, FSession *Session = nullptr)
			: Env(Env), Session(Session)
		{
		}
		vs_interop_string_view Save(std::string Value);
		vs_interop_string_view String(jobject Value, const char *Name);
		vs_interop_string_list StringArray(jobjectArray Array);
		vs_interop_string_list StringList(jobject List);
		vs_interop_native_type_desc Type(jobject Value, unsigned Depth = 0);
		vs_interop_annotation_list AnnotationList(jobject List);
		void Params(jobject List, const vs_interop_native_param_desc *&OutParams, uint64_t &OutCount,
			vs_interop_string_list &Names, vs_interop_string_list &Documentation,
			const vs_interop_annotation_list *&Annotations, uint64_t &AnnotationCount);
		vs_interop_host_type_desc HostType(jobject Value);
		vs_interop_host_function_desc Function(jobject Value);
		vs_interop_host_member_desc Member(jobject Value);
		vs_interop_host_type_protocol Protocol(jobject Value);

		JNIEnv *Env;
		FSession *Session;
		std::deque<std::string> Strings;
		std::deque<std::vector<vs_interop_string_view>> StringArrays;
		std::deque<std::vector<vs_interop_native_type_desc>> Types;
		std::deque<std::vector<vs_interop_native_param_desc>> Parameters;
		std::deque<std::vector<vs_interop_annotation>> Annotations;
		std::deque<std::vector<vs_interop_annotation_argument>> AnnotationArguments;
		std::deque<std::vector<vs_interop_annotation_list>> AnnotationLists;
	};

	template <class R, class F>
	R Guard(JNIEnv *Env, F &&Function) noexcept
	{
		try
		{
			return Function();
		}
		catch (...)
		{
			TranslateException(Env);
			return R{};
		}
	}
	template <class F>
	void GuardVoid(JNIEnv *Env, F &&Function) noexcept
	{
		try
		{
			Function();
		}
		catch (...)
		{
			TranslateException(Env);
		}
	}

	// Kept local to JNI entry definitions; every entry has an exception boundary.
	#define JAVA_RESULT(Type, Name, Parameters, ...) \
		extern "C" JNIEXPORT Type JNICALL Java_org_veroscript_Native_##Name Parameters \
		{ return VeroScript::Java::Guard<Type>(Env, [&]() -> Type { __VA_ARGS__ }); }
	#define JAVA_VOID(Name, Parameters, ...) \
		extern "C" JNIEXPORT void JNICALL Java_org_veroscript_Native_##Name Parameters \
		{ VeroScript::Java::GuardVoid(Env, [&]() { __VA_ARGS__ }); }
}

