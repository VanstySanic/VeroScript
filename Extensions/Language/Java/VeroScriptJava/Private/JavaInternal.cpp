// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "JavaInternal.h"

#include <cstring>
#include <unordered_map>

namespace VeroScript::Java
{
	namespace
	{
		jclass CallbackBridge = nullptr;
		std::unordered_map<std::string, jmethodID> CallbackMethods;
		thread_local unsigned UnboundCallbacks = 0;

		struct FScriptExit
		{
			int32_t Code;
		};
	} // namespace
	void CheckJvm(JNIEnv *Env)
	{
		if (Env->ExceptionCheck())
		{
			throw FError(VS_INTEROP_STATUS_CALLBACK_ERROR, "Pending Java exception");
		}
	}
	vs_interop_string_view View(const std::string &Value)
	{
		return {Value.data(), static_cast<uint64_t>(Value.size())};
	}

	std::string ReadText(JNIEnv *Env, jstring Text)
	{
		if (!Text)
		{
			throw FError(VS_INTEROP_STATUS_INVALID_ARGUMENT, "String must not be null");
		}
		const auto Size = Env->GetStringLength(Text);
		std::vector<jchar> Units(static_cast<size_t>(Size));
		if (Size)
		{
			Env->GetStringRegion(Text, 0, Size, Units.data());
		}
		CheckJvm(Env);
		std::string Result;
		Result.reserve(static_cast<size_t>(Size));
		for (size_t Index = 0; Index < Units.size(); ++Index)
		{
			uint32_t Code = Units[Index];
			if (Code >= 0xD800 && Code <= 0xDBFF)
			{
				if (++Index >= Units.size() || Units[Index] < 0xDC00 || Units[Index] > 0xDFFF)
				{
					throw FError(VS_INTEROP_STATUS_INVALID_ARGUMENT, "Unpaired UTF-16 surrogate; use wide-string value APIs to preserve code units");
				}
				Code = 0x10000 + ((Code - 0xD800) << 10) + (Units[Index] - 0xDC00);
			}
			else if (Code >= 0xDC00 && Code <= 0xDFFF)
			{
				throw FError(VS_INTEROP_STATUS_INVALID_ARGUMENT, "Unpaired UTF-16 surrogate");
			}
			if (Code < 0x80)
			{
				Result.push_back(static_cast<char>(Code));
			}
			else if (Code < 0x800)
			{
				Result.push_back(static_cast<char>(0xC0 | (Code >> 6)));
				Result.push_back(static_cast<char>(0x80 | (Code & 63)));
			}
			else
			{
				if (Code >= 0x10000)
				{
					Result.push_back(static_cast<char>(0xF0 | (Code >> 18)));
					Result.push_back(static_cast<char>(0x80 | ((Code >> 12) & 63)));
				}
				else
				{
					Result.push_back(static_cast<char>(0xE0 | (Code >> 12)));
				}
				Result.push_back(static_cast<char>(0x80 | ((Code >> 6) & 63)));
				Result.push_back(static_cast<char>(0x80 | (Code & 63)));
			}
		}
		return Result;
	}

	jstring Text(JNIEnv *Env, vs_interop_string_view Input)
	{
		if (Input.size && !Input.data)
		{
			throw FError(VS_INTEROP_STATUS_INTERNAL_ERROR, "Invalid UTF-8 view");
		}
		std::vector<jchar> Units;
		if (Input.size <= static_cast<uint64_t>(std::numeric_limits<jsize>::max()))
		{
			Units.reserve(static_cast<size_t>(Input.size));
		}
		for (uint64_t Index = 0; Index < Input.size;)
		{
			const auto First = static_cast<unsigned char>(Input.data[Index++]);
			uint32_t Code = 0, Count = 0, Minimum = 0;
			if (First < 0x80)
			{
				Code = First;
			}
			else if ((First & 0xE0) == 0xC0)
			{
				Code = First & 31;
				Count = 1;
				Minimum = 0x80;
			}
			else if ((First & 0xF0) == 0xE0)
			{
				Code = First & 15;
				Count = 2;
				Minimum = 0x800;
			}
			else if ((First & 0xF8) == 0xF0)
			{
				Code = First & 7;
				Count = 3;
				Minimum = 0x10000;
			}
			else
			{
				throw FError(VS_INTEROP_STATUS_TYPE_MISMATCH, "Invalid UTF-8; use the byte-string API");
			}
			if (Count > Input.size - Index)
			{
				throw FError(VS_INTEROP_STATUS_TYPE_MISMATCH, "Truncated UTF-8");
			}
			for (uint32_t Part = 0; Part < Count; ++Part)
			{
				auto Next = static_cast<unsigned char>(Input.data[Index++]);
				if ((Next & 0xC0) != 0x80)
				{
					throw FError(VS_INTEROP_STATUS_TYPE_MISMATCH, "Invalid UTF-8 continuation");
				}
				Code = (Code << 6) | (Next & 63);
			}
			if (Code < Minimum || Code > 0x10FFFF || (Code >= 0xD800 && Code <= 0xDFFF))
			{
				throw FError(VS_INTEROP_STATUS_TYPE_MISMATCH, "Invalid UTF-8 scalar");
			}
			if (Code >= 0x10000)
			{
				Code -= 0x10000;
				Units.push_back(static_cast<jchar>(0xD800 + (Code >> 10)));
				Units.push_back(static_cast<jchar>(0xDC00 + (Code & 1023)));
			}
			else
			{
				Units.push_back(static_cast<jchar>(Code));
			}
			ArraySize(Units.size());
		}
		auto Result = Env->NewString(Units.empty() ? nullptr : Units.data(), ArraySize(Units.size()));
		CheckJvm(Env);
		return Result;
	}
	jstring Text(JNIEnv *Env, const std::string &Value)
	{
		return Text(Env, View(Value));
	}
	jsize ArraySize(uint64_t Size)
	{
		if (Size > static_cast<uint64_t>(std::numeric_limits<jsize>::max()))
		{
			throw FError(VS_INTEROP_STATUS_LIMIT_EXCEEDED, "Native size exceeds the Java array range");
		}
		return static_cast<jsize>(Size);
	}
	jlong Count(uint64_t Value)
	{
		if (Value > static_cast<uint64_t>(std::numeric_limits<jlong>::max()))
		{
			throw FError(VS_INTEROP_STATUS_LIMIT_EXCEEDED, "Native count exceeds signed 64-bit range");
		}
		return static_cast<jlong>(Value);
	}
	uint64_t Nonnegative(jlong Value)
	{
		if (Value < 0)
		{
			throw FError(VS_INTEROP_STATUS_INVALID_ARGUMENT, "Negative count or index");
		}
		return static_cast<uint64_t>(Value);
	}
	jbyteArray Bytes(JNIEnv *Env, const void *Data, uint64_t Size)
	{
		if (Size && !Data)
		{
			throw FError(VS_INTEROP_STATUS_INTERNAL_ERROR, "Missing byte-view data");
		}
		const auto Length = ArraySize(Size);
		auto Result = Env->NewByteArray(Length);
		CheckJvm(Env);
		if (Length)
		{
			Env->SetByteArrayRegion(Result, 0, Length, static_cast<const jbyte *>(Data));
		}
		CheckJvm(Env);
		return Result;
	}
	std::vector<uint8_t> ReadBytes(JNIEnv *Env, jbyteArray Value)
	{
		if (!Value)
		{
			throw FError(VS_INTEROP_STATUS_INVALID_ARGUMENT, "Byte array must not be null");
		}
		auto Size = Env->GetArrayLength(Value);
		std::vector<uint8_t> Result(static_cast<size_t>(Size));
		if (Size)
		{
			Env->GetByteArrayRegion(Value, 0, Size, reinterpret_cast<jbyte *>(Result.data()));
		}
		CheckJvm(Env);
		return Result;
	}
	jlongArray Longs(JNIEnv *Env, const std::vector<jlong> &Values)
	{
		auto Length = ArraySize(Values.size());
		auto Result = Env->NewLongArray(Length);
		CheckJvm(Env);
		if (Length)
		{
			Env->SetLongArrayRegion(Result, 0, Length, Values.data());
		}
		CheckJvm(Env);
		return Result;
	}
	std::vector<vs_interop_value *> Values(JNIEnv *Env, jlongArray Array)
	{
		if (!Array)
		{
			throw FError(VS_INTEROP_STATUS_INVALID_ARGUMENT, "Argument array must not be null");
		}
		const auto Size = Env->GetArrayLength(Array);
		std::vector<jlong> Raw(static_cast<size_t>(Size));
		if (Size)
		{
			Env->GetLongArrayRegion(Array, 0, Size, Raw.data());
		}
		CheckJvm(Env);
		std::vector<vs_interop_value *> Result;
		Result.reserve(Raw.size());
		for (auto Item : Raw)
		{
			Result.push_back(Value(Item));
		}
		return Result;
	}
	jobject Object(JNIEnv *Env, jobject Value, const char *Name, const char *Signature)
	{
		if (!Value)
		{
			throw FError(VS_INTEROP_STATUS_INVALID_ARGUMENT, "Descriptor must not be null");
		}
		FLocal Class(Env, Env->GetObjectClass(Value));
		CheckJvm(Env);
		auto Method = Env->GetMethodID(static_cast<jclass>(Class.Value), Name, Signature);
		CheckJvm(Env);
		auto Result = Env->CallObjectMethod(Value, Method);
		CheckJvm(Env);
		return Result;
	}
	jlong Long(JNIEnv *Env, jobject Value, const char *Name)
	{
		FLocal Class(Env, Env->GetObjectClass(Value));
		CheckJvm(Env);
		auto Method = Env->GetMethodID(static_cast<jclass>(Class.Value), Name, "()J");
		CheckJvm(Env);
		auto Result = Env->CallLongMethod(Value, Method);
		CheckJvm(Env);
		return Result;
	}
	jint Int(JNIEnv *Env, jobject Value, const char *Name)
	{
		FLocal Class(Env, Env->GetObjectClass(Value));
		CheckJvm(Env);
		auto Method = Env->GetMethodID(static_cast<jclass>(Class.Value), Name, "()I");
		CheckJvm(Env);
		auto Result = Env->CallIntMethod(Value, Method);
		CheckJvm(Env);
		return Result;
	}
	bool Boolean(JNIEnv *Env, jobject Value, const char *Name)
	{
		FLocal Class(Env, Env->GetObjectClass(Value));
		CheckJvm(Env);
		auto Method = Env->GetMethodID(static_cast<jclass>(Class.Value), Name, "()Z");
		CheckJvm(Env);
		auto Result = Env->CallBooleanMethod(Value, Method);
		CheckJvm(Env);
		return Result != JNI_FALSE;
	}
	std::string String(JNIEnv *Env, jobject Value, const char *Name)
	{
		FLocal Result(Env, Object(Env, Value, Name, "()Ljava/lang/String;"));
		return ReadText(Env, static_cast<jstring>(Result.Value));
	}
	jobjectArray Items(JNIEnv *Env, jobject List)
	{
		return static_cast<jobjectArray>(Object(Env, List, "toArray", "()[Ljava/lang/Object;"));
	}
	jobject BoxLong(JNIEnv *Env, jlong Value)
	{
		FLocal Type(Env, Env->FindClass("java/lang/Long"));
		CheckJvm(Env);
		auto Factory = Env->GetStaticMethodID(static_cast<jclass>(Type.Value), "valueOf", "(J)Ljava/lang/Long;");
		CheckJvm(Env);
		auto Result = Env->CallStaticObjectMethod(static_cast<jclass>(Type.Value), Factory, Value);
		CheckJvm(Env);
		return Result;
	}
	jobject BoxInt(JNIEnv *Env, jint Value)
	{
		FLocal Type(Env, Env->FindClass("java/lang/Integer"));
		CheckJvm(Env);
		auto Factory = Env->GetStaticMethodID(static_cast<jclass>(Type.Value), "valueOf", "(I)Ljava/lang/Integer;");
		CheckJvm(Env);
		auto Result = Env->CallStaticObjectMethod(static_cast<jclass>(Type.Value), Factory, Value);
		CheckJvm(Env);
		return Result;
	}
	jobject BoxBoolean(JNIEnv *Env, bool Value)
	{
		FLocal Type(Env, Env->FindClass("java/lang/Boolean"));
		CheckJvm(Env);
		auto Factory = Env->GetStaticMethodID(static_cast<jclass>(Type.Value), "valueOf", "(Z)Ljava/lang/Boolean;");
		CheckJvm(Env);
		auto Result = Env->CallStaticObjectMethod(static_cast<jclass>(Type.Value), Factory, static_cast<jboolean>(Value));
		CheckJvm(Env);
		return Result;
	}
	jobjectArray Objects(JNIEnv *Env, const std::vector<jobject> &Values)
	{
		FLocal Type(Env, Env->FindClass("java/lang/Object"));
		CheckJvm(Env);
		auto Result = Env->NewObjectArray(ArraySize(Values.size()), static_cast<jclass>(Type.Value), nullptr);
		CheckJvm(Env);
		for (size_t Index = 0; Index < Values.size(); ++Index)
		{
			Env->SetObjectArrayElement(Result, static_cast<jsize>(Index), Values[Index]);
			CheckJvm(Env);
		}
		return Result;
	}
	std::string LastError(vs_interop_session *Session)
	{
		if (!Session) return {};
		uint64_t Size = 0;
		auto Status = vs_interop_session_copy_last_error(Session, nullptr, 0, &Size);
		if (Status != VS_INTEROP_STATUS_BUFFER_TOO_SMALL && Status != VS_INTEROP_STATUS_OK) return {};
		if (!Size) return {};
		if (Size > static_cast<uint64_t>(std::numeric_limits<size_t>::max())) return "Native error exceeds host size range";
		std::vector<char> Data(static_cast<size_t>(Size));
		if (vs_interop_session_copy_last_error(Session, Data.data(), Size, &Size) != VS_INTEROP_STATUS_OK) return {};
		return std::string(Data.data(), Size ? static_cast<size_t>(Size - 1) : 0);
	}
	void Check(vs_interop_status Status, vs_interop_session *Session)
	{
		if (Status == VS_INTEROP_STATUS_OK) return;
		auto Message = LastError(Session);
		throw FError(Status, Message.empty() ? "VeroScript Interop operation failed (status " + std::to_string(Status) + ")" : Message);
	}
	void CheckRun(vs_interop_status Status, const vs_interop_run_result &Result, vs_interop_session *Session)
	{
		Check(Status, Session);
		if (!Result.success)
		{
			throw FError(VS_INTEROP_STATUS_ENGINE_ERROR, LastError(Session));
		}
		if (Result.exit_requested)
		{
			throw FScriptExit{Result.exit_code};
		}
	}
	void CheckNested(vs_interop_status Status, const vs_interop_nested_result &Result)
	{
		Check(Status);
		if (Result.outcome == VS_INTEROP_NESTED_EXITED)
		{
			throw FScriptExit{Result.exit_code};
		}
		if (Result.outcome != VS_INTEROP_NESTED_RETURNED)
		{
			throw FError(VS_INTEROP_STATUS_ENGINE_ERROR, "Nested VeroScript invocation failed");
		}
	}
	jintArray RunResult(JNIEnv *Env, vs_interop_status Status, const vs_interop_run_result &Result)
	{
		if (Status != VS_INTEROP_STATUS_OK && Status != VS_INTEROP_STATUS_ENGINE_ERROR)
		{
			Check(Status);
		}
		jint Data[] = {static_cast<jint>(Status), Result.success, Result.exit_requested, Result.exit_code};
		auto Output = Env->NewIntArray(4);
		CheckJvm(Env);
		Env->SetIntArrayRegion(Output, 0, 4, Data);
		CheckJvm(Env);
		return Output;
	}
	jbyteArray BufferBytes(JNIEnv *Env, vs_interop_buffer *Buffer)
	{
		std::unique_ptr<vs_interop_buffer, decltype(&vs_interop_buffer_destroy)> Owner(Buffer, vs_interop_buffer_destroy);
		auto Data = vs_interop_buffer_view(Buffer);
		return Bytes(Env, Data.data, Data.size);
	}
	jstring BufferText(JNIEnv *Env, vs_interop_buffer *Buffer)
	{
		std::unique_ptr<vs_interop_buffer, decltype(&vs_interop_buffer_destroy)> Owner(Buffer, vs_interop_buffer_destroy);
		auto Data = vs_interop_buffer_view(Buffer);
		return Text(Env, vs_interop_string_view{reinterpret_cast<const char *>(Data.data), Data.size});
	}
	void TranslateException(JNIEnv *Env) noexcept
	{
		if (Env->ExceptionCheck()) return;
		try
		{
			throw;
		}
		catch (const std::bad_alloc &)
		{
			auto Type = Env->FindClass("java/lang/OutOfMemoryError");
			if (Type)
			{
				Env->ThrowNew(Type, "VeroScript Java native allocation failed");
			}
		}
		catch (const FScriptExit &Exit)
		{
			FLocal Type(Env, Env->FindClass("org/veroscript/VeroScriptExitException"));
			if (Env->ExceptionCheck() || !Type.Value) return;
			auto Class = static_cast<jclass>(Type.Value);
			auto Constructor = Env->GetMethodID(Class, "<init>", "(I)V");
			if (Env->ExceptionCheck() || !Constructor) return;
			FLocal Instance(Env, Env->NewObject(Class, Constructor, static_cast<jint>(Exit.Code)));
			if (!Env->ExceptionCheck() && Instance.Value)
			{
				Env->Throw(static_cast<jthrowable>(Instance.Value));
			}
		}
		catch (const FError &Error)
		{
			try
			{
				FLocal Type(Env, Env->FindClass("org/veroscript/VeroScriptException"));
				CheckJvm(Env);
				auto Constructor = Env->GetMethodID(static_cast<jclass>(Type.Value), "<init>", "(ILjava/lang/String;)V");
				CheckJvm(Env);
				FLocal Message(Env, Text(Env, std::string(Error.what())));
				auto Instance = Env->NewObject(static_cast<jclass>(Type.Value), Constructor, static_cast<jint>(Error.Status), Message.Value);
				if (Instance)
				{
					Env->Throw(static_cast<jthrowable>(Instance));
				}
			}
			catch (...)
			{
				if (!Env->ExceptionCheck())
				{
					auto Type = Env->FindClass("java/lang/IllegalStateException");
					if (Type)
					{
						Env->ThrowNew(Type, "VeroScript error conversion failed");
					}
				}
			}
		}
		catch (const std::exception &Error)
		{
			(void)Error;
			auto Type = Env->FindClass("java/lang/IllegalStateException");
			if (Type)
			{
				Env->ThrowNew(Type, "VeroScript Java native operation failed");
			}
		}
		catch (...)
		{
			auto Type = Env->FindClass("java/lang/IllegalStateException");
			if (Type)
			{
				Env->ThrowNew(Type, "Unknown VeroScript Java native failure");
			}
		}
	}
	FEnv::FEnv(JavaVM *InVm)
		: Vm(InVm)
	{
		if (Vm->GetEnv(reinterpret_cast<void **>(&Env), JNI_VERSION_1_8) == JNI_EDETACHED)
		{
			if (Vm->AttachCurrentThreadAsDaemon(reinterpret_cast<void **>(&Env), nullptr) != JNI_OK)
			{
				throw FError(VS_INTEROP_STATUS_CALLBACK_ERROR, "Cannot attach native callback thread to Java");
			}
			Attached = true;
		}
		if (!Env)
		{
			throw FError(VS_INTEROP_STATUS_CALLBACK_ERROR, "Missing Java thread environment");
		}
	}
	FEnv::FEnv(const FCallback &Callback)
		: FEnv(Callback.Vm)
	{
		ActiveSession = Callback.Control;
		if (ActiveSession)
		{
			++ActiveSession->ActiveCallbacks;
		}
		else
		{
			// Standalone value callbacks may still hold session-owned graphs.
			UnboundCallback = true;
			++UnboundCallbacks;
		}
	}
	FEnv::~FEnv()
	{
		if (Attached)
		{
			Vm->DetachCurrentThread();
		}
		if (ActiveSession)
		{
			--ActiveSession->ActiveCallbacks;
		}
		if (UnboundCallback)
		{
			--UnboundCallbacks;
		}
	}
	bool FEnv::InUnboundCallback()
	{
		return UnboundCallbacks != 0;
	}
	FCallback::FCallback(JNIEnv *Env, jobject InObject, FSession *InSession)
		: Session(InSession)
	{
		if (!InObject)
		{
			throw FError(VS_INTEROP_STATUS_INVALID_ARGUMENT, "Callback must not be null");
		}
		if (Env->GetJavaVM(&Vm) != JNI_OK)
		{
			throw FError(VS_INTEROP_STATUS_INTERNAL_ERROR, "Cannot query Java VM");
		}
		Object = Env->NewGlobalRef(InObject);
		CheckJvm(Env);
		if (!Object)
		{
			throw std::bad_alloc();
		}
		if (Session)
		{
			Errors = Session->Errors;
			Control = Session->Control;
		}
	}
	FCallback::~FCallback()
	{
		try
		{
			FEnv Thread(Vm);
			Thread.Env->DeleteGlobalRef(Object);
		}
		catch (...)
		{ /* JVM teardown cannot be repaired from a native release callback. */
		}
	}
	FCallback *FSession::Add(JNIEnv *Env, jobject Object)
	{
		auto Callback = std::make_unique<FCallback>(Env, Object, this);
		Callbacks.push_back(Callback.get());
		return Callback.release();
	}
	FSession::~FSession()
	{
		for (auto *Callback : Callbacks)
		{
			Callback->Release();
		}
		if (Options)
		{
			Options->Release();
		}
	}
	void FSession::KeepProtocol(const vs_interop_host_type_protocol &Protocol)
	{
		// Capacity was reserved before native registration; committing cannot allocate.
		for (auto *Data : {Protocol.clone_user_data, Protocol.equals_user_data,
				 Protocol.hash_user_data, Protocol.subclass_factory_user_data})
		{
			if (Data)
			{
				PendingProtocols.push_back(static_cast<FCallback *>(Data));
			}
		}
	}
	void FSession::RetainProtocols()
	{
		// Generic factories run inside a native activity. Transfer roots only after
		// the containing operation has returned to the idle session.
		if (Control->ActiveCallbacks != 0) return;
		while (!PendingProtocols.empty())
		{
			auto *Callback = PendingProtocols.back();
			Callback->Retain();
			auto Status = vs_interop_session_retain_callback_user_data(Session, Callback, ReleaseCallback);
			if (Status != VS_INTEROP_STATUS_OK)
			{
				Callback->Release();
			}
			if (Status == VS_INTEROP_STATUS_BUSY)
			{
				break;
			}
			Check(Status, Session);
			PendingProtocols.pop_back();
		}
	}
	void FSession::Finish()
	{
		RetainProtocols();
		Errors->Check();
	}
	void FCallbackErrors::Record(std::string_view Error) noexcept
	{
		try
		{
			std::lock_guard<std::mutex> Lock(Mutex);
			if (Failed) return;
			Failed = true;
			Message.assign(Error);
		}
		catch (...)
		{
		}
	}
	void FCallbackErrors::Check()
	{
		std::string Error;
		{
			std::lock_guard<std::mutex> Lock(Mutex);
			if (!Failed) return;
			Failed = false;
			Error.swap(Message);
		}
		throw FError(VS_INTEROP_STATUS_CALLBACK_ERROR, Error.empty() ? "Java callback failed" : Error);
	}
	std::string TakeException(JNIEnv *Env)
	{
		auto Exception = Env->ExceptionOccurred();
		if (!Exception) return {};
		Env->ExceptionClear();
		try
		{
			FLocal Owner(Env, Exception);
			FLocal Message(Env, Object(Env, Exception, "toString", "()Ljava/lang/String;"));
			return ReadText(Env, static_cast<jstring>(Message.Value));
		}
		catch (...)
		{
			Env->ExceptionClear();
			return {};
		}
	}
	jclass Bridge()
	{
		return CallbackBridge;
	}
	jmethodID BridgeMethod(const char *Name)
	{
		auto It = CallbackMethods.find(Name);
		if (It == CallbackMethods.end())
		{
			throw FError(VS_INTEROP_STATUS_INTERNAL_ERROR, "Unknown Java callback entry");
		}
		return It->second;
	}
	void InitBridge(JNIEnv *Env)
	{
		FLocal Class(Env, Env->FindClass("org/veroscript/CallbackBridge"));
		CheckJvm(Env);
		CallbackBridge = static_cast<jclass>(Env->NewGlobalRef(Class.Value));
		CheckJvm(Env);
		const std::pair<const char *, const char *> Methods[] = {
			{"function", "(Lorg/veroscript/Bindings$NativeFunction;JJ)Z"},
			{"intercept", "(Lorg/veroscript/Bindings$Interceptor;JJ)Z"},
			{"generic", "(Lorg/veroscript/Bindings$GenericFactory;J)V"},
			{"serialize", "(Lorg/veroscript/Bindings$Serializer;JZ)V"},
			{"mutation", "(Lorg/veroscript/Bindings$MutationListener;JLjava/lang/String;Ljava/lang/String;JIJJ)V"},
			{"map", "(Lorg/veroscript/Value$MapVisitor;JJ)V"},
			{"set", "(Lorg/veroscript/Value$SetVisitor;J)V"},
			{"reference", "(Lorg/veroscript/Bindings$ReferenceVisitor;IJ)V"}};
		for (const auto &Method : Methods)
		{
			auto Id = Env->GetStaticMethodID(CallbackBridge, Method.first, Method.second);
			CheckJvm(Env);
			CallbackMethods.emplace(Method.first, Id);
		}
	}
	void DestroyBridge(JNIEnv *Env)
	{
		if (CallbackBridge)
		{
			Env->DeleteGlobalRef(CallbackBridge);
		}
		CallbackBridge = nullptr;
		CallbackMethods.clear();
	}
} // namespace VeroScript::Java

extern "C" JNIEXPORT jint JNICALL JNI_OnLoad(JavaVM *Vm, void *)
{
	JNIEnv *Env = nullptr;
	if (Vm->GetEnv(reinterpret_cast<void**>(&Env), JNI_VERSION_1_8) != JNI_OK) return JNI_ERR;
	try
	{
		VeroScript::Java::InitBridge(Env);
		return JNI_VERSION_1_8;
	}
	catch (...)
	{
		VeroScript::Java::DestroyBridge(Env);
		return JNI_ERR;
	}
}
extern "C" JNIEXPORT void JNICALL JNI_OnUnload(JavaVM *Vm, void *)
{
	JNIEnv *Env = nullptr;
	if (Vm->GetEnv(reinterpret_cast<void **>(&Env), JNI_VERSION_1_8) == JNI_OK)
	{
		VeroScript::Java::DestroyBridge(Env);
	}
}
