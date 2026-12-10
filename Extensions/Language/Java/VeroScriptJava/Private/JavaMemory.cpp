// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "JavaInternal.h"

#include <cstring>

using namespace VeroScript::Java;

namespace
{
	struct FContext
	{
		vs_interop_session *Session = nullptr;
		vs_interop_call_context *Call = nullptr;
		FContext(jlong SessionHandle, jlong ContextHandle)
		{
			if ((SessionHandle == 0) == (ContextHandle == 0))
			{
				throw FError(VS_INTEROP_STATUS_INVALID_ARGUMENT, "Exactly one memory/numeric context is required");
			}
			if (SessionHandle)
			{
				Session = VeroScript::Java::Session(SessionHandle).Session;
			}
			if (ContextHandle)
			{
				Call = Pointer<vs_interop_call_context>(ContextHandle);
			}
		}
		void Check(vs_interop_status Status)
		{
			VeroScript::Java::Check(Status, Session);
		}
	};
	struct FLease
	{
		vs_interop_memory_lease Lease{};
		bool Active = false;
		FLease(FContext &Context, const vs_interop_value *Input, bool Write)
		{
			Lease.struct_size = sizeof(Lease);
			Context.Check(vs_interop_memory_acquire_lease(Context.Session, Context.Call, Input, Write ? 1 : 0, &Lease));
			Active = true;
		}
		~FLease()
		{
			if (Active)
			{
				vs_interop_memory_release_lease(Lease.token);
			}
		}
	};
	void VS_INTEROP_CALL ReleaseBuffer(void *Owner) noexcept
	{
		static_cast<FCallback *>(Owner)->Release();
	}
} // namespace

JAVA_RESULT(jlong, numericParse, (JNIEnv * Env, jclass, jlong SessionHandle, jlong ContextHandle, jint Kind, jstring Input),
	FContext Context(SessionHandle, ContextHandle);
	auto Source = ReadText(Env, Input);
	FValue Output;
	Context.Check(vs_interop_numeric_parse(Context.Session, Context.Call, static_cast<uint32_t>(Kind), View(Source), Output.Data));
	return Output.Release();
)
JAVA_RESULT(jint, numericKind, (JNIEnv * Env, jclass, jlong Input),
	return static_cast<jint>(vs_interop_value_numeric_kind(Value(Input)));
)
JAVA_RESULT(jstring, numericText, (JNIEnv * Env, jclass, jlong SessionHandle, jlong ContextHandle, jlong Input),
	FContext Context(SessionHandle, ContextHandle);
	FValue Output;
	Context.Check(vs_interop_numeric_to_text(Context.Session, Context.Call, Value(Input), Output.Data));
	vs_interop_string_view Data{};
	Check(vs_interop_value_get_string(Output.Data, &Data));
	return Text(Env, Data);
)
JAVA_RESULT(jlong, numericConvert, (JNIEnv * Env, jclass, jlong SessionHandle, jlong ContextHandle, jlong Input, jint Target, jboolean Exact),
	FContext Context(SessionHandle, ContextHandle);
	FValue Output;
	Context.Check(vs_interop_numeric_convert(Context.Session, Context.Call, Value(Input), static_cast<uint32_t>(Target), Exact, Output.Data));
	return Output.Release();
)

JAVA_RESULT(jlong, memoryBuffer, (JNIEnv * Env, jclass, jlong SessionHandle, jlong ContextHandle, jlong Size),
	FContext Context(SessionHandle, ContextHandle);
	FValue Output;
	Context.Check(vs_interop_memory_create_buffer(Context.Session, Context.Call, static_cast<int64_t>(Nonnegative(Size)), Output.Data));
	return Output.Release();
)
JAVA_RESULT(jlong, memoryView, (JNIEnv * Env, jclass, jlong SessionHandle, jlong ContextHandle, jboolean ReadOnly),
	FContext Context(SessionHandle, ContextHandle);
	FValue Output;
	Context.Check(vs_interop_memory_create_view(Context.Session, Context.Call, ReadOnly, Output.Data));
	return Output.Release();
)
JAVA_RESULT(jlongArray, memoryStats, (JNIEnv * Env, jclass, jlong SessionHandle, jlong ContextHandle),
	FContext Context(SessionHandle, ContextHandle);
	vs_interop_memory_stats Stats{};
	Stats.struct_size = sizeof(Stats);
	Context.Check(vs_interop_memory_get_stats(Context.Session, Context.Call, &Stats));
	return Longs(Env, {Count(Stats.owned_bytes), Count(Stats.borrowed_bytes), Count(Stats.peak_owned_bytes)});
)
JAVA_RESULT(jlong, memorySize, (JNIEnv * Env, jclass, jlong SessionHandle, jlong ContextHandle, jlong Input, jboolean Capacity),
	FContext Context(SessionHandle, ContextHandle);
	int64_t Size = 0;
	Context.Check(Capacity ? vs_interop_memory_capacity(Context.Session, Context.Call, Value(Input), &Size)
						   : vs_interop_memory_size(Context.Session, Context.Call, Value(Input), &Size));
	return Size;
)
JAVA_VOID(memoryResize, (JNIEnv * Env, jclass, jlong SessionHandle, jlong ContextHandle, jlong Input, jlong Size, jboolean Reserve),
	FContext Context(SessionHandle, ContextHandle);
	Context.Check(vs_interop_memory_resize(Context.Session, Context.Call, Value(Input), static_cast<int64_t>(Nonnegative(Size)), Reserve));
)
JAVA_RESULT(jlong, memorySlice, (JNIEnv * Env, jclass, jlong SessionHandle, jlong ContextHandle, jlong Input, jlong Offset, jlong Count, jboolean ReadOnly),
	FContext Context(SessionHandle, ContextHandle);
	FValue Output;
	Context.Check(vs_interop_memory_slice(Context.Session, Context.Call, Value(Input), static_cast<int64_t>(Nonnegative(Offset)),
		static_cast<int64_t>(Nonnegative(Count)), ReadOnly, Output.Data));
	return Output.Release();
)
JAVA_VOID(memoryCopy, (JNIEnv * Env, jclass, jlong SessionHandle, jlong ContextHandle, jlong Destination, jlong DestinationOffset, jlong Source, jlong SourceOffset, jlong Count),
	FContext Context(SessionHandle, ContextHandle);
	Context.Check(vs_interop_memory_copy(Context.Session, Context.Call, Value(Destination), static_cast<int64_t>(Nonnegative(DestinationOffset)),
		Value(Source), static_cast<int64_t>(Nonnegative(SourceOffset)), static_cast<int64_t>(Nonnegative(Count))));
)
JAVA_VOID(memoryFill, (JNIEnv * Env, jclass, jlong SessionHandle, jlong ContextHandle, jlong Input, jlong Offset, jlong Count, jint Fill),
	if (Fill < 0 || Fill > 255)
	{
		throw FError(VS_INTEROP_STATUS_INVALID_ARGUMENT, "Fill byte is out of range");
	}
	FContext Context(SessionHandle, ContextHandle);
	Context.Check(vs_interop_memory_fill(Context.Session, Context.Call, Value(Input), static_cast<int64_t>(Nonnegative(Offset)),
		static_cast<int64_t>(Nonnegative(Count)), static_cast<uint8_t>(Fill)));
)
JAVA_RESULT(jboolean, memoryEqual, (JNIEnv * Env, jclass, jlong SessionHandle, jlong ContextHandle, jlong Left, jlong LeftOffset, jlong Right, jlong RightOffset, jlong Count),
	FContext Context(SessionHandle, ContextHandle);
	uint8_t Equal = 0;
	Context.Check(vs_interop_memory_equal(Context.Session, Context.Call, Value(Left), static_cast<int64_t>(Nonnegative(LeftOffset)),
		Value(Right), static_cast<int64_t>(Nonnegative(RightOffset)), static_cast<int64_t>(Nonnegative(Count)), &Equal));
	return Equal;
)
JAVA_RESULT(jlong, memoryConvert, (JNIEnv * Env, jclass, jlong SessionHandle, jlong ContextHandle, jlong Input, jint Mode),
	FContext Context(SessionHandle, ContextHandle);
	FValue Output;
	switch (Mode)
	{
	case 0:
		{
			Context.Check(vs_interop_memory_clone(Context.Session, Context.Call, Value(Input), Output.Data));
			break;
		}
	case 1:
		{
			Context.Check(vs_interop_memory_from_array(Context.Session, Context.Call, Value(Input), Output.Data));
			break;
		}
	case 2:
		{
			Context.Check(vs_interop_memory_to_array(Context.Session, Context.Call, Value(Input), Output.Data));
			break;
		}
	default:
		{
			throw FError(VS_INTEROP_STATUS_INVALID_ARGUMENT, "Unknown memory conversion");
		}
	}
	return Output.Release();
)
JAVA_RESULT(jlong, memoryRead, (JNIEnv * Env, jclass, jlong SessionHandle, jlong ContextHandle, jlong Input, jlong Offset, jint Type, jint ByteOrder),
	FContext Context(SessionHandle, ContextHandle);
	FValue Output;
	Context.Check(vs_interop_memory_read(Context.Session, Context.Call, Value(Input), static_cast<int64_t>(Nonnegative(Offset)),
		static_cast<uint32_t>(Type), static_cast<uint32_t>(ByteOrder), Output.Data));
	return Output.Release();
)
JAVA_VOID(memoryWrite, (JNIEnv * Env, jclass, jlong SessionHandle, jlong ContextHandle, jlong Input, jlong Offset, jint Type, jint ByteOrder, jlong Data),
	FContext Context(SessionHandle, ContextHandle);
	Context.Check(vs_interop_memory_write(Context.Session, Context.Call, Value(Input), static_cast<int64_t>(Nonnegative(Offset)),
		static_cast<uint32_t>(Type), static_cast<uint32_t>(ByteOrder), Value(Data)));
)
JAVA_RESULT(jlong, memoryWrap, (JNIEnv * Env, jclass, jlong SessionHandle, jlong ContextHandle, jobject Input, jboolean ReadOnly),
	if (!Input)
	{
		throw FError(VS_INTEROP_STATUS_INVALID_ARGUMENT, "Missing direct buffer");
	}
	FContext Context(SessionHandle, ContextHandle);
	auto Size = Env->GetDirectBufferCapacity(Input);
	CheckJvm(Env);
	auto *Data = Env->GetDirectBufferAddress(Input);
	CheckJvm(Env);
	if (Size < 0 || (Size && !Data))
	{
		throw FError(VS_INTEROP_STATUS_INVALID_ARGUMENT, "Expected a supported direct ByteBuffer");
	}
	if (!ReadOnly && Boolean(Env, Input, "isReadOnly"))
	{
		throw FError(VS_INTEROP_STATUS_READ_ONLY, "Direct buffer is read-only");
	}
	auto Owner = std::make_unique<FCallback>(Env, Input);
	FValue Output;
	Context.Check(vs_interop_memory_wrap_external(Context.Session, Context.Call, Data, static_cast<uint64_t>(Size),
		ReadOnly, Owner.get(), ReleaseBuffer, Output.Data));
	Owner.release();
	return Output.Release();
)
JAVA_VOID(memoryInvalidate, (JNIEnv * Env, jclass, jlong SessionHandle, jlong ContextHandle, jlong Input),
	FContext Context(SessionHandle, ContextHandle);
	Context.Check(vs_interop_memory_invalidate_external(Context.Session, Context.Call, Value(Input)));
)
JAVA_RESULT(jbyteArray, memoryBytes, (JNIEnv * Env, jclass, jlong SessionHandle, jlong ContextHandle, jlong Input),
	FContext Context(SessionHandle, ContextHandle);
	FLease Lease(Context, Value(Input), false);
	return Bytes(Env, Lease.Lease.data, Lease.Lease.size);
)
JAVA_VOID(memoryPutBytes, (JNIEnv * Env, jclass, jlong SessionHandle, jlong ContextHandle, jlong Input, jlong Offset, jbyteArray Bytes),
	FContext Context(SessionHandle, ContextHandle);
	auto Data = ReadBytes(Env, Bytes);
	FLease Lease(Context, Value(Input), true);
	const auto Start = Nonnegative(Offset);
	if (Start > Lease.Lease.size || Data.size() > Lease.Lease.size - Start)
	{
		throw FError(VS_INTEROP_STATUS_INVALID_ARGUMENT, "Byte write exceeds the memory region");
	}
	if (!Data.empty())
	{
		std::memcpy(Lease.Lease.writable_data + static_cast<size_t>(Start), Data.data(), Data.size());
	}
)
JAVA_RESULT(jlong, memoryMutationVersion, (JNIEnv * Env, jclass, jlong SessionHandle, jlong ContextHandle, jlong Input),
	FContext Context(SessionHandle, ContextHandle);
	uint64_t Version = 0;
	Context.Check(vs_interop_memory_mutation_version(Context.Session, Context.Call, Value(Input), &Version));
	return static_cast<jlong>(Version);
)
JAVA_RESULT(jlong, memoryObjectId, (JNIEnv * Env, jclass, jlong SessionHandle, jlong ContextHandle, jlong Input),
	FContext Context(SessionHandle, ContextHandle);
	uint64_t Id = 0;
	Context.Check(vs_interop_memory_object_id(Context.Session, Context.Call, Value(Input), &Id));
	return static_cast<jlong>(Id);
)
