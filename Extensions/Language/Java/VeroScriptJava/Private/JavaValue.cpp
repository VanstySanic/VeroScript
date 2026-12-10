// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "JavaInternal.h"

#include <cstring>
#include <unordered_set>

using namespace VeroScript::Java;

namespace
{
	std::mutex HostMutex;
	std::unordered_set<void *> HostPayloads;

	struct FHost
	{
		FCallback Payload;
		std::unique_ptr<FCallback> Predicate;
		FHost(JNIEnv *Env, jobject Object, jobject IsType)
			: Payload(Env, Object)
		{
			if (IsType)
			{
				Predicate = std::make_unique<FCallback>(Env, IsType);
			}
			std::lock_guard<std::mutex> Lock(HostMutex);
			HostPayloads.insert(this);
		}
		~FHost()
		{
			std::lock_guard<std::mutex> Lock(HostMutex);
			HostPayloads.erase(this);
		}
	};
	void VS_INTEROP_CALL DestroyHost(void *Payload) noexcept
	{
		delete static_cast<FHost *>(Payload);
	}
	uint8_t VS_INTEROP_CALL HostIsType(void *Payload, void *, vs_interop_string_view Expected) noexcept
	{
		auto &Host = *static_cast<FHost *>(Payload);
		try
		{
			FEnv Thread(*Host.Predicate);
			auto *Env = Thread.Env;
			if (Env->PushLocalFrame(16) < 0)
			{
				Env->ExceptionClear();
				return 0;
			}
			uint8_t Result = 0;
			try
			{
				FLocal Class(Env, Env->GetObjectClass(Host.Predicate->Object));
				CheckJvm(Env);
				auto Method = Env->GetMethodID(static_cast<jclass>(Class.Value), "isType", "(Ljava/lang/Object;Ljava/lang/String;)Z");
				CheckJvm(Env);
				FLocal Name(Env, Text(Env, Expected));
				Result = Env->CallBooleanMethod(Host.Predicate->Object, Method, Host.Payload.Object, Name.Value);
				if (Env->ExceptionCheck())
				{
					TakeException(Env);
					Result = 0;
				}
			}
			catch (...)
			{
				Env->ExceptionClear();
			}
			Env->PopLocalFrame(nullptr);
			return Result;
		}
		catch (...)
		{
			return 0;
		}
	}
	jobject HostObject(JNIEnv *Env, void *Raw)
	{
		if (!Raw) return nullptr;
		std::lock_guard<std::mutex> Lock(HostMutex);
		if (!HostPayloads.count(Raw))
		{
			throw FError(VS_INTEROP_STATUS_TYPE_MISMATCH, "Host object was not created by the Java SDK");
		}
		auto Result = Env->NewLocalRef(static_cast<FHost *>(Raw)->Payload.Object);
		CheckJvm(Env);
		return Result;
	}

	vs_interop_callback_result VS_INTEROP_CALL MapVisitor(const vs_interop_value *Key, const vs_interop_value *Mapped, void *Raw) noexcept
	{
		auto &Callback = *static_cast<FCallback *>(Raw);
		try
		{
			FEnv Thread(Callback);
			auto *Env = Thread.Env;
			Env->CallStaticVoidMethod(Bridge(), BridgeMethod("map"), Callback.Object, Handle(Key), Handle(Mapped));
			if (Env->ExceptionCheck())
			{
				Callback.Errors->Record(TakeException(Env));
				return VS_INTEROP_CALLBACK_ERROR;
			}
			return VS_INTEROP_CALLBACK_OK;
		}
		catch (...)
		{
			Callback.Errors->Record("Java map visitor failed");
			return VS_INTEROP_CALLBACK_ERROR;
		}
	}
	vs_interop_callback_result VS_INTEROP_CALL SetVisitor(const vs_interop_value *Value, void *Raw) noexcept
	{
		auto &Callback = *static_cast<FCallback *>(Raw);
		try
		{
			FEnv Thread(Callback);
			auto *Env = Thread.Env;
			Env->CallStaticVoidMethod(Bridge(), BridgeMethod("set"), Callback.Object, Handle(Value));
			if (Env->ExceptionCheck())
			{
				Callback.Errors->Record(TakeException(Env));
				return VS_INTEROP_CALLBACK_ERROR;
			}
			return VS_INTEROP_CALLBACK_OK;
		}
		catch (...)
		{
			Callback.Errors->Record("Java set visitor failed");
			return VS_INTEROP_CALLBACK_ERROR;
		}
	}
} // namespace

namespace VeroScript::Java
{
	jobject GetHostObject(JNIEnv *Env, void *Raw)
	{
		return HostObject(Env, Raw);
	}
} // namespace VeroScript::Java

JAVA_RESULT(jlong, valueCreate, (JNIEnv * Env, jclass),
	FValue Output;
	return Output.Release();
)
JAVA_RESULT(jlong, valueClone, (JNIEnv * Env, jclass, jlong Input),
	vs_interop_value *Output = nullptr;
	Check(vs_interop_value_clone(Value(Input), &Output));
	return Handle(Output);
)
JAVA_VOID(valueDestroy, (JNIEnv * Env, jclass, jlong Input),
	vs_interop_value_destroy(Value(Input));
)
JAVA_VOID(valueAssign, (JNIEnv * Env, jclass, jlong Destination, jlong Source),
	Check(vs_interop_value_assign(Value(Destination), Value(Source)));
)
JAVA_RESULT(jint, valueKind, (JNIEnv * Env, jclass, jlong Input),
	return static_cast<jint>(vs_interop_value_get_kind(Value(Input)));
)
JAVA_RESULT(jstring, valueTypeName, (JNIEnv * Env, jclass, jlong Input),
	vs_interop_string_view Output{};
	Check(vs_interop_value_get_type_name(Value(Input), &Output));
	return Text(Env, Output);
)
JAVA_VOID(valueReset, (JNIEnv * Env, jclass, jlong Input),
	Check(vs_interop_value_reset(Value(Input)));
)
JAVA_VOID(valueNull, (JNIEnv * Env, jclass, jlong Input),
	Check(vs_interop_value_set_null(Value(Input)));
)
JAVA_RESULT(jboolean, valueIsNull, (JNIEnv * Env, jclass, jlong Input),
	uint8_t Output = 0;
	Check(vs_interop_value_is_null(Value(Input), &Output));
	return Output;
)
JAVA_VOID(valueSetString, (JNIEnv * Env, jclass, jlong Input, jstring String),
	auto Data = ReadText(Env, String);
	Check(vs_interop_value_set_string(Value(Input), View(Data)));
)
JAVA_RESULT(jstring, valueGetString, (JNIEnv * Env, jclass, jlong Input),
	vs_interop_string_view Output{};
	Check(vs_interop_value_get_string(Value(Input), &Output));
	return Text(Env, Output);
)
JAVA_VOID(valueSetUtf8, (JNIEnv * Env, jclass, jlong Input, jbyteArray Array),
	auto Data = ReadBytes(Env, Array);
	Check(vs_interop_value_set_string(Value(Input), {reinterpret_cast<const char *>(Data.data()), static_cast<uint64_t>(Data.size())}));
)
JAVA_RESULT(jbyteArray, valueGetUtf8, (JNIEnv * Env, jclass, jlong Input),
	vs_interop_string_view Output{};
	Check(vs_interop_value_get_string(Value(Input), &Output));
	return Bytes(Env, Output.data, Output.size);
)
JAVA_VOID(valueSetWstring, (JNIEnv * Env, jclass, jlong Input, jcharArray Array),
	if (!Array)
	{
		throw FError(VS_INTEROP_STATUS_INVALID_ARGUMENT, "Missing UTF-16 array");
	}
	const auto Size = Env->GetArrayLength(Array);
	std::vector<jchar> Data(static_cast<size_t>(Size));
	if (Size)
	{
		Env->GetCharArrayRegion(Array, 0, Size, Data.data());
	}
	CheckJvm(Env);
	Check(vs_interop_value_set_wstring(Value(Input), reinterpret_cast<const uint16_t *>(Data.data()), static_cast<uint64_t>(Size)));
)
JAVA_RESULT(jcharArray, valueGetWstring, (JNIEnv * Env, jclass, jlong Input),
	const uint16_t *Data = nullptr;
	uint64_t Size = 0;
	Check(vs_interop_value_get_wstring(Value(Input), &Data, &Size));
	auto Length = ArraySize(Size);
	auto Output = Env->NewCharArray(Length);
	CheckJvm(Env);
	if (Length)
	{
		Env->SetCharArrayRegion(Output, 0, Length, reinterpret_cast<const jchar *>(Data));
	}
	CheckJvm(Env);
	return Output;
)
JAVA_VOID(valueSetEnum, (JNIEnv * Env, jclass, jlong Input, jstring Type, jlong Number),
	auto Name = ReadText(Env, Type);
	Check(vs_interop_value_set_enum(Value(Input), View(Name), Number));
)
JAVA_RESULT(jlong, valueGetEnum, (JNIEnv * Env, jclass, jlong Input),
	int64_t Number = 0;
	vs_interop_string_view Type{};
	Check(vs_interop_value_get_enum(Value(Input), &Type, &Number));
	return Number;
)
JAVA_VOID(valueSetHost, (JNIEnv * Env, jclass, jlong Input, jint TypeId, jstring Type, jobject Payload, jobject Predicate),
	auto Name = ReadText(Env, Type);
	auto Owner = std::make_unique<FHost>(Env, Payload, Predicate);
	Check(vs_interop_value_set_host_object_ex(Value(Input), static_cast<uint32_t>(TypeId), View(Name), Owner.get(),
		DestroyHost, Predicate ? HostIsType : nullptr, nullptr));
	Owner.release();
)
JAVA_RESULT(jobject, valueGetHost, (JNIEnv * Env, jclass, jlong Input),
	uint32_t TypeId = 0;
	vs_interop_string_view Type{};
	void *Payload = nullptr;
	Check(vs_interop_value_get_host_object(Value(Input), &TypeId, &Type, &Payload));
	return HostObject(Env, Payload);
)

JAVA_VOID(valueSequence, (JNIEnv * Env, jclass, jlong Input, jint Kind, jstring Element, jlongArray Array),
	auto Name = ReadText(Env, Element);
	auto Elements = Values(Env, Array);
	std::vector<const vs_interop_value *> Entries(Elements.begin(), Elements.end());
	Check(vs_interop_value_create_sequence(Value(Input), static_cast<uint32_t>(Kind), View(Name), Entries.data(), Entries.size()));
)
JAVA_RESULT(jlong, valueSequenceCount, (JNIEnv * Env, jclass, jlong Input),
	uint64_t Size = 0;
	Check(vs_interop_value_sequence_count(Value(Input), &Size));
	return Count(Size);
)
JAVA_RESULT(jlong, valueSequenceGet, (JNIEnv * Env, jclass, jlong Input, jlong Index),
	FValue Output;
	Check(vs_interop_value_sequence_get(Value(Input), Nonnegative(Index), Output.Data));
	return Output.Release();
)
JAVA_VOID(valueMap, (JNIEnv * Env, jclass, jlong Input, jint Kind, jstring KeyType, jstring ValueType, jlongArray Keys, jlongArray Mapped),
	auto KeyName = ReadText(Env, KeyType);
	auto ValueName = ReadText(Env, ValueType);
	auto K = Values(Env, Keys);
	auto V = Values(Env, Mapped);
	if (K.size() != V.size())
	{
		throw FError(VS_INTEROP_STATUS_INVALID_ARGUMENT, "Map arrays differ in length");
	}
	std::vector<const vs_interop_value *> KeyViews(K.begin(), K.end()), ValueViews(V.begin(), V.end());
	Check(vs_interop_value_create_map_kind(Value(Input), static_cast<uint32_t>(Kind), View(KeyName), View(ValueName), KeyViews.data(), ValueViews.data(), K.size()));
)
JAVA_RESULT(jlong, valueMapCount, (JNIEnv * Env, jclass, jlong Input),
	uint64_t Size = 0;
	Check(vs_interop_value_map_count(Value(Input), &Size));
	return Count(Size);
)
JAVA_RESULT(jlong, valueMapGet, (JNIEnv * Env, jclass, jlong Input, jlong Key),
	FValue Output;
	uint8_t Found = 0;
	Check(vs_interop_value_map_get(Value(Input), Value(Key), Output.Data, &Found));
	return Found ? Output.Release() : 0;
)
JAVA_VOID(valueMapVisit, (JNIEnv * Env, jclass, jlong Input, jobject Visitor),
	FCallback Callback(Env, Visitor);
	Callback.Errors = std::make_shared<FCallbackErrors>();
	auto Status = vs_interop_value_map_enumerate(Value(Input), MapVisitor, &Callback);
	Callback.Errors->Check();
	Check(Status);
)
JAVA_VOID(valueSet, (JNIEnv * Env, jclass, jlong Input, jint Kind, jstring Element, jlongArray Array),
	auto Name = ReadText(Env, Element);
	auto Elements = Values(Env, Array);
	std::vector<const vs_interop_value *> Entries(Elements.begin(), Elements.end());
	Check(vs_interop_value_create_set_kind(Value(Input), static_cast<uint32_t>(Kind), View(Name), Entries.data(), Entries.size()));
)
JAVA_RESULT(jlong, valueSetCount, (JNIEnv * Env, jclass, jlong Input),
	uint64_t Size = 0;
	Check(vs_interop_value_set_count(Value(Input), &Size));
	return Count(Size);
)
JAVA_RESULT(jboolean, valueSetContains, (JNIEnv * Env, jclass, jlong Input, jlong Element),
	uint8_t Found = 0;
	Check(vs_interop_value_set_contains(Value(Input), Value(Element), &Found));
	return Found;
)
JAVA_VOID(valueSetVisit, (JNIEnv * Env, jclass, jlong Input, jobject Visitor),
	FCallback Callback(Env, Visitor);
	Callback.Errors = std::make_shared<FCallbackErrors>();
	auto Status = vs_interop_value_set_enumerate(Value(Input), SetVisitor, &Callback);
	Callback.Errors->Check();
	Check(Status);
)
JAVA_VOID(valueChannel, (JNIEnv * Env, jclass, jlong Input, jstring Element, jlong Capacity),
	auto Name = ReadText(Env, Element);
	Check(vs_interop_value_create_bounded_channel(Value(Input), View(Name), Nonnegative(Capacity)));
)
JAVA_RESULT(jboolean, channelSend, (JNIEnv * Env, jclass, jlong Channel, jlong Input, jlong Timeout, jint Mode),
	uint8_t Sent = 0;
	if (Mode == 1)
	{
		Check(vs_interop_value_channel_try_send(Value(Channel), Value(Input), &Sent));
	}
	else if (Mode == 2)
	{
		Check(vs_interop_value_channel_send_for(Value(Channel), Value(Input), Nonnegative(Timeout), &Sent));
	}
	else
	{
		vs_interop_buffer *Error = nullptr;
		auto Status = vs_interop_value_channel_send(Value(Channel), Value(Input), &Error);
		std::unique_ptr<vs_interop_buffer, decltype(&vs_interop_buffer_destroy)> Owner(Error, vs_interop_buffer_destroy);
		if (Status != VS_INTEROP_STATUS_OK && Error)
		{
			auto Bytes = vs_interop_buffer_view(Error);
			throw FError(Status, std::string(reinterpret_cast<const char *>(Bytes.data), static_cast<size_t>(Bytes.size)));
		}
		Check(Status);
		Sent = 1;
	}
	return Sent;
)
JAVA_RESULT(jboolean, channelReceive, (JNIEnv * Env, jclass, jlong Channel, jlong Output, jlong Timeout, jint Mode),
	uint8_t Received = 0;
	if (Mode == 1)
	{
		Check(vs_interop_value_channel_try_receive(Value(Channel), Value(Output), &Received));
	}
	else if (Mode == 2)
	{
		Check(vs_interop_value_channel_receive_for(Value(Channel), Nonnegative(Timeout), Value(Output), &Received));
	}
	else
	{
		vs_interop_buffer *Error = nullptr;
		auto Status = vs_interop_value_channel_receive(Value(Channel), Value(Output), &Error);
		std::unique_ptr<vs_interop_buffer, decltype(&vs_interop_buffer_destroy)> Owner(Error, vs_interop_buffer_destroy);
		if (Status != VS_INTEROP_STATUS_OK && Error)
		{
			auto Bytes = vs_interop_buffer_view(Error);
			throw FError(Status, std::string(reinterpret_cast<const char *>(Bytes.data), static_cast<size_t>(Bytes.size)));
		}
		Check(Status);
		Received = 1;
	}
	return Received;
)
JAVA_RESULT(jlong, channelCount, (JNIEnv * Env, jclass, jlong Channel, jboolean Capacity),
	uint64_t Size = 0;
	Check(Capacity ? vs_interop_value_channel_capacity(Value(Channel), &Size) : vs_interop_value_channel_count(Value(Channel), &Size));
	return Count(Size);
)
JAVA_RESULT(jboolean, channelClosed, (JNIEnv * Env, jclass, jlong Channel),
	uint8_t Closed = 0;
	Check(vs_interop_value_channel_is_closed(Value(Channel), &Closed));
	return Closed;
)
JAVA_VOID(channelClose, (JNIEnv * Env, jclass, jlong Channel),
	Check(vs_interop_value_channel_close(Value(Channel)));
)
JAVA_VOID(valueVariantEmpty, (JNIEnv * Env, jclass, jlong Input),
	Check(vs_interop_value_set_variant_empty(Value(Input)));
)
JAVA_VOID(valueVariant, (JNIEnv * Env, jclass, jlong Raw, jlong Input, jstring Type, jlong Payload),
	auto Name = ReadText(Env, Type);
	auto &State = Session(Raw);
	auto Status = vs_interop_value_set_variant(State.Session, Value(Input), View(Name), Value(Payload));
	State.Finish();
	Check(Status, State.Session);
)
JAVA_RESULT(jboolean, variantHasValue, (JNIEnv * Env, jclass, jlong Input),
	uint8_t Present = 0;
	Check(vs_interop_variant_has_value(Value(Input), &Present));
	return Present;
)
JAVA_RESULT(jstring, variantType, (JNIEnv * Env, jclass, jlong Input),
	vs_interop_string_view Name{};
	Check(vs_interop_variant_get_type_name(Value(Input), &Name));
	return Text(Env, Name);
)
JAVA_RESULT(jlong, variantGet, (JNIEnv * Env, jclass, jlong Input),
	FValue Output;
	Check(vs_interop_variant_get(Value(Input), Output.Data));
	return Output.Release();
)

JAVA_VOID(valueSetInt32, (JNIEnv * Env, jclass, jlong Input, jint Data),
	Check(vs_interop_value_set_int32(Value(Input), Data));
)
JAVA_RESULT(jint, valueGetInt32, (JNIEnv * Env, jclass, jlong Input),
	int32_t Data{};
	Check(vs_interop_value_get_int32(Value(Input), &Data));

	return static_cast<jint>(Data);
)

JAVA_VOID(valueSetUInt32, (JNIEnv * Env, jclass, jlong Input, jlong Data),
	Check(vs_interop_value_set_uint32(Value(Input), static_cast<uint32_t>(Data)));
)
JAVA_RESULT(jlong, valueGetUInt32, (JNIEnv * Env, jclass, jlong Input),
	uint32_t Data{};
	Check(vs_interop_value_get_uint32(Value(Input), &Data));

	return static_cast<jlong>(Data);
)

JAVA_VOID(valueSetInt64, (JNIEnv * Env, jclass, jlong Input, jlong Data),
	Check(vs_interop_value_set_int64(Value(Input), Data));
)
JAVA_RESULT(jlong, valueGetInt64, (JNIEnv * Env, jclass, jlong Input),
	int64_t Data{};
	Check(vs_interop_value_get_int64(Value(Input), &Data));

	return Data;
)

JAVA_VOID(valueSetUInt64Bits, (JNIEnv * Env, jclass, jlong Input, jlong Data),
	Check(vs_interop_value_set_uint64(Value(Input), static_cast<uint64_t>(Data)));
)
JAVA_RESULT(jlong, valueGetUInt64Bits, (JNIEnv * Env, jclass, jlong Input),
	uint64_t Data{};
	Check(vs_interop_value_get_uint64(Value(Input), &Data));
	jlong Output = 0;
	static_assert(sizeof(Output) == sizeof(Data));
	std::memcpy(&Output, &Data, sizeof(Data));
	return Output;
)

JAVA_VOID(valueSetDouble, (JNIEnv * Env, jclass, jlong Input, jdouble Data),
	Check(vs_interop_value_set_double(Value(Input), Data));
)
JAVA_RESULT(jdouble, valueGetDouble, (JNIEnv * Env, jclass, jlong Input),
	double Data{};
	Check(vs_interop_value_get_double(Value(Input), &Data));

	return Data;
)

JAVA_VOID(valueSetFloat, (JNIEnv * Env, jclass, jlong Input, jfloat Data),
	Check(vs_interop_value_set_float(Value(Input), Data));
)
JAVA_RESULT(jfloat, valueGetFloat, (JNIEnv * Env, jclass, jlong Input),
	float Data{};
	Check(vs_interop_value_get_float(Value(Input), &Data));

	return Data;
)

JAVA_VOID(valueSetInt8, (JNIEnv * Env, jclass, jlong Input, jbyte Data),
	Check(vs_interop_value_set_int8(Value(Input), Data));
)
JAVA_RESULT(jbyte, valueGetInt8, (JNIEnv * Env, jclass, jlong Input),
	int8_t Data{};
	Check(vs_interop_value_get_int8(Value(Input), &Data));

	return Data;
)

JAVA_VOID(valueSetUInt8, (JNIEnv * Env, jclass, jlong Input, jshort Data),
	Check(vs_interop_value_set_uint8(Value(Input), static_cast<uint8_t>(Data)));
)
JAVA_RESULT(jshort, valueGetUInt8, (JNIEnv * Env, jclass, jlong Input),
	uint8_t Data{};
	Check(vs_interop_value_get_uint8(Value(Input), &Data));

	return Data;
)

JAVA_VOID(valueSetInt16, (JNIEnv * Env, jclass, jlong Input, jshort Data),
	Check(vs_interop_value_set_int16(Value(Input), Data));
)
JAVA_RESULT(jshort, valueGetInt16, (JNIEnv * Env, jclass, jlong Input),
	int16_t Data{};
	Check(vs_interop_value_get_int16(Value(Input), &Data));

	return Data;
)

JAVA_VOID(valueSetUInt16, (JNIEnv * Env, jclass, jlong Input, jchar Data),
	Check(vs_interop_value_set_uint16(Value(Input), Data));
)
JAVA_RESULT(jchar, valueGetUInt16, (JNIEnv * Env, jclass, jlong Input),
	uint16_t Data{};
	Check(vs_interop_value_get_uint16(Value(Input), &Data));

	return Data;
)

JAVA_VOID(valueSetBoolean, (JNIEnv * Env, jclass, jlong Input, jboolean Data),
	Check(vs_interop_value_set_bool(Value(Input), static_cast<uint8_t>(Data != JNI_FALSE)));
)
JAVA_RESULT(jboolean, valueGetBoolean, (JNIEnv * Env, jclass, jlong Input),
	uint8_t Data{};
	Check(vs_interop_value_get_bool(Value(Input), &Data));

	return static_cast<jboolean>(Data != 0);
)
