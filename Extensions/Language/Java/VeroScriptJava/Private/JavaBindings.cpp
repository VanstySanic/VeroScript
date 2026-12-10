// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "JavaInternal.h"

using namespace VeroScript::Java;

namespace
{
	struct FCallable
	{
		vs_interop_callable *Callable = nullptr;
		std::shared_ptr<FCallbackErrors> Errors;
		std::shared_ptr<FSessionControl> Control;
		~FCallable()
		{
			if (Callable)
			{
				vs_interop_callable_destroy(Callable);
			}
		}
	};
	struct FCallableUse
	{
		std::shared_ptr<FSessionControl> Control;
		explicit FCallableUse(std::shared_ptr<FSessionControl> InControl)
			: Control(std::move(InControl))
		{
			std::lock_guard<std::mutex> Lock(Control->Mutex);
			if (Control->Closing)
			{
				throw FError(VS_INTEROP_STATUS_EXPIRED, "Callable session is closed");
			}
			++Control->ActiveCallables;
		}
		~FCallableUse()
		{
			std::lock_guard<std::mutex> Lock(Control->Mutex);
			--Control->ActiveCallables;
		}
	};
	vs_interop_callback_result VS_INTEROP_CALL ReferenceVisitor(vs_interop_external_reference_kind Kind, const vs_interop_value *Input, void *Raw) noexcept
	{
		auto &Callback = *static_cast<FCallback *>(Raw);
		try
		{
			FEnv Thread(Callback);
			auto *Env = Thread.Env;
			Env->CallStaticVoidMethod(Bridge(), BridgeMethod("reference"), Callback.Object, static_cast<jint>(Kind), Handle(Input));
			if (Env->ExceptionCheck())
			{
				Callback.Errors->Record(TakeException(Env));
				return VS_INTEROP_CALLBACK_ERROR;
			}
			return VS_INTEROP_CALLBACK_OK;
		}
		catch (...)
		{
			Callback.Errors->Record("Java reference visitor failed");
			return VS_INTEROP_CALLBACK_ERROR;
		}
	}
} // namespace

JAVA_VOID(registerFunction, (JNIEnv * Env, jclass, jlong Raw, jobject Input),
	auto &State = Session(Raw);
	FDescriptors Pool(Env, &State);
	auto Description = Pool.Function(Input);
	auto Status = vs_interop_session_register_host_function(State.Session, &Description);
	State.Finish();
	Check(Status, State.Session);
)
JAVA_RESULT(jint, registerType, (JNIEnv * Env, jclass, jlong Raw, jobject Input),
	auto &State = Session(Raw);
	FDescriptors Pool(Env, &State);
	auto Description = Pool.HostType(Input);
	uint32_t Id = 0;
	Check(vs_interop_session_register_host_type(State.Session, &Description, &Id), State.Session);
	return static_cast<jint>(Id);
)
JAVA_VOID(registerMember, (JNIEnv * Env, jclass, jlong Raw, jint TypeId, jobject Input),
	auto &State = Session(Raw);
	FDescriptors Pool(Env, &State);
	auto Description = Pool.Member(Input);
	auto Status = vs_interop_session_register_host_member(State.Session, static_cast<uint32_t>(TypeId), &Description);
	State.Finish();
	Check(Status, State.Session);
)
JAVA_VOID(registerProtocol, (JNIEnv * Env, jclass, jlong Raw, jint TypeId, jobject Input),
	auto &State = Session(Raw);
	FDescriptors Pool(Env, &State);
	auto Description = Pool.Protocol(Input);
	auto Status = vs_interop_session_register_host_protocol(State.Session, static_cast<uint32_t>(TypeId), &Description);
	Check(Status, State.Session);
	State.KeepProtocol(Description);
	State.Finish();
)
JAVA_VOID(registerAnnotation, (JNIEnv * Env, jclass, jlong Raw, jobject Input),
	auto &State = Session(Raw);
	FDescriptors Pool(Env, &State);
	vs_interop_annotation_desc Description{};
	Description.struct_size = sizeof(Description);
	Description.name = Pool.String(Input, "name");
	Description.detail = Pool.String(Input, "detail");
	Description.documentation = Pool.String(Input, "documentation");
	Description.name_flags = Boolean(Env, Input, "ignoreCase") ? VS_INTEROP_ANNOTATION_NAME_IGNORE_CASE : 0;
	FLocal List(Env, Object(Env, Input, "arguments", "()Ljava/util/List;"));
	FLocal Array(Env, Items(Env, List.Value));
	auto Args = static_cast<jobjectArray>(Array.Value);
	auto Size = Env->GetArrayLength(Args);
	std::vector<vs_interop_annotation_argument_desc> Arguments;
	Arguments.reserve(static_cast<size_t>(Size));
	for (jsize Index = 0; Index < Size; ++Index)
	{
		FLocal Argument(Env, Env->GetObjectArrayElement(Args, Index));
		CheckJvm(Env);
		vs_interop_annotation_argument_desc Item{};
		Item.struct_size = sizeof(Item);
		Item.name = Pool.String(Argument.Value, "name");
		Item.detail = Pool.String(Argument.Value, "detail");
		Item.documentation = Pool.String(Argument.Value, "documentation");
		Arguments.push_back(Item);
	}
	Description.arguments = Arguments.data();
	Description.argument_count = Arguments.size();
	Check(vs_interop_session_register_annotation(State.Session, &Description), State.Session);
)
JAVA_VOID(registerAlias, (JNIEnv * Env, jclass, jlong Raw, jstring Name, jobjectArray Params, jstring Target, jstring Documentation),
	auto &State = Session(Raw);
	FDescriptors Pool(Env, &State);
	auto Alias = ReadText(Env, Name), Type = ReadText(Env, Target), Docs = ReadText(Env, Documentation);
	Check(vs_interop_session_register_type_alias(State.Session, View(Alias), Pool.StringArray(Params), View(Type), View(Docs)), State.Session);
)
JAVA_RESULT(jint, registerGeneric, (JNIEnv * Env, jclass, jlong Raw, jstring Name, jint Arity, jstring Documentation, jobject Factory),
	auto &State = Session(Raw);
	auto Type = ReadText(Env, Name), Docs = ReadText(Env, Documentation);
	auto *Callback = State.Add(Env, Factory);
	uint32_t Template = 0;
	Check(vs_interop_session_register_generic_host_type_template(State.Session, View(Type),
			  static_cast<uint32_t>(Nonnegative(Arity)), View(Docs), GenericCallback, Callback, &Template),
		State.Session);
	return static_cast<jint>(Template);
)
JAVA_RESULT(jint, instantiateGeneric, (JNIEnv * Env, jclass, jlong Raw, jint Template, jobjectArray Arguments),
	auto &State = Session(Raw);
	FDescriptors Pool(Env, &State);
	uint32_t Type = 0;
	auto Status = vs_interop_session_instantiate_generic_host_type(State.Session, static_cast<uint32_t>(Template), Pool.StringArray(Arguments), &Type);
	State.Finish();
	Check(Status, State.Session);
	return static_cast<jint>(Type);
)
JAVA_VOID(sessionInterceptor, (JNIEnv * Env, jclass, jlong Raw, jobject Input),
	auto &State = Session(Raw);
	auto Callback = Input ? std::make_unique<FCallback>(Env, Input, &State) : nullptr;
	Check(vs_interop_session_set_instance_call_interceptor(State.Session, Input ? InterceptCallback : nullptr,
			  Callback.get()),
		State.Session);
	State.Interceptor = std::move(Callback);
)
JAVA_VOID(sessionMutation, (JNIEnv * Env, jclass, jlong Raw, jobject Input),
	auto &State = Session(Raw);
	auto Callback = Input ? std::make_unique<FCallback>(Env, Input, &State) : nullptr;
	Check(vs_interop_session_set_mutation_callback(State.Session, Input ? MutationCallback : nullptr,
			  Callback.get()),
		State.Session);
	State.MutationListener = std::move(Callback);
)
JAVA_VOID(sessionSerializer, (JNIEnv * Env, jclass, jlong Raw, jstring Type, jint Version, jobject Input),
	auto &State = Session(Raw);
	auto Name = ReadText(Env, Type);
	Check(vs_interop_session_register_external_serializer(State.Session, View(Name), static_cast<uint32_t>(Version),
			  SerializeCallback, DeserializeCallback, State.Add(Env, Input)),
		State.Session);
)
JAVA_RESULT(jbyteArray, sessionSerialize, (JNIEnv * Env, jclass, jlong Raw, jlong Input, jintArray Version),
	if (!Version || Env->GetArrayLength(Version) != 1)
	{
		throw FError(VS_INTEROP_STATUS_INVALID_ARGUMENT, "Version output must contain one element");
	}
	auto &State = Session(Raw);
	vs_interop_buffer *Output = nullptr;
	uint32_t EncodedVersion = 0;
	auto Status = vs_interop_session_serialize_object(State.Session, Value(Input), &Output, &EncodedVersion);
	std::unique_ptr<vs_interop_buffer, decltype(&vs_interop_buffer_destroy)> Owner(Output, vs_interop_buffer_destroy);
	State.Finish();
	Check(Status, State.Session);
	const auto VersionValue = static_cast<jint>(EncodedVersion);
	Env->SetIntArrayRegion(Version, 0, 1, &VersionValue);
	CheckJvm(Env);
	return BufferBytes(Env, Owner.release());
)
JAVA_VOID(sessionDeserialize, (JNIEnv * Env, jclass, jlong Raw, jlong Input, jbyteArray Bytes, jint Version),
	auto &State = Session(Raw);
	auto Data = ReadBytes(Env, Bytes);
	auto Status = vs_interop_session_deserialize_object(State.Session, Value(Input), {Data.data(), static_cast<uint64_t>(Data.size())}, static_cast<uint32_t>(Version));
	State.Finish();
	Check(Status, State.Session);
)
JAVA_VOID(sessionReferences, (JNIEnv * Env, jclass, jlong Raw, jlong Input, jobject Visitor),
	auto &State = Session(Raw);
	FCallback Callback(Env, Visitor, &State);
	auto Status = vs_interop_session_enumerate_object_references(State.Session, Value(Input), ReferenceVisitor, &Callback);
	State.Finish();
	Check(Status, State.Session);
)

JAVA_RESULT(jlong, contextArgumentCount, (JNIEnv * Env, jclass, jlong Raw),
	return Count(vs_interop_call_context_argument_count(Pointer<vs_interop_call_context>(Raw)));
)
JAVA_RESULT(jlong, contextArgument, (JNIEnv * Env, jclass, jlong Raw, jlong Index, jboolean Mutable),
	auto *Context = Pointer<vs_interop_call_context>(Raw);
	if (Mutable)
	{
		vs_interop_value *Output = nullptr;
		Check(vs_interop_call_context_get_mutable_argument(Context, Nonnegative(Index), &Output));
		return Handle(Output);
	}
	const vs_interop_value *Output = nullptr;
	Check(vs_interop_call_context_get_argument(Context, Nonnegative(Index), &Output));
	return Handle(Output);
)
JAVA_RESULT(jobject, contextThis, (JNIEnv * Env, jclass, jlong Raw),
	return GetHostObject(Env, vs_interop_call_context_host_this(Pointer<vs_interop_call_context>(Raw)));
)
JAVA_RESULT(jlong, contextGeneration, (JNIEnv * Env, jclass, jlong Raw),
	return static_cast<jlong>(vs_interop_call_context_program_generation(Pointer<vs_interop_call_context>(Raw)));
)
JAVA_VOID(contextError, (JNIEnv * Env, jclass, jlong Raw, jstring Error),
	auto Message = ReadText(Env, Error);
	vs_interop_call_context_set_error(Pointer<vs_interop_call_context>(Raw), View(Message));
)
JAVA_RESULT(jlong, contextInvoke, (JNIEnv * Env, jclass, jlong Raw, jstring Name, jlong Function, jlongArray Arguments),
	auto *Context = Pointer<vs_interop_call_context>(Raw);
	auto Args = Values(Env, Arguments);
	FValue Output;
	vs_interop_nested_result Result{};
	Result.struct_size = sizeof(Result);
	Result.outcome = VS_INTEROP_NESTED_FAILED;
	if (Function)
	{
		CheckNested(vs_interop_call_context_invoke_callable(Context, Value(Function), Args.data(), Args.size(), Output.Data, &Result), Result);
	}
	else
	{
		auto Target = ReadText(Env, Name);
		CheckNested(vs_interop_call_context_invoke_function(Context, View(Target), Args.data(), Args.size(), Output.Data, &Result), Result);
	}
	return Output.Release();
)
JAVA_RESULT(jlong, interceptReceiver, (JNIEnv * Env, jclass, jlong Raw),
	return Handle(vs_interop_intercept_context_receiver(Pointer<vs_interop_intercept_context>(Raw)));
)
JAVA_RESULT(jlong, interceptCount, (JNIEnv * Env, jclass, jlong Raw),
	return Count(vs_interop_intercept_context_argument_count(Pointer<vs_interop_intercept_context>(Raw)));
)
JAVA_RESULT(jlong, interceptArgument, (JNIEnv * Env, jclass, jlong Raw, jlong Index),
	const vs_interop_value *Output = nullptr;
	Check(vs_interop_intercept_context_get_argument(Pointer<vs_interop_intercept_context>(Raw), Nonnegative(Index), &Output));
	return Handle(Output);
)
JAVA_VOID(interceptProceed, (JNIEnv * Env, jclass, jlong Raw, jlong Output),
	Check(vs_interop_intercept_context_proceed(Pointer<vs_interop_intercept_context>(Raw), Value(Output)));
)
JAVA_RESULT(jobject, interceptTarget, (JNIEnv * Env, jclass, jlong Raw),
	vs_interop_resolved_method Target{};
	Target.struct_size = sizeof(Target);
	Check(vs_interop_intercept_context_get_target(Pointer<vs_interop_intercept_context>(Raw), &Target));
	FLocal Type(Env, Env->FindClass("org/veroscript/Bindings$MethodTarget"));
	CheckJvm(Env);
	auto Constructor = Env->GetMethodID(static_cast<jclass>(Type.Value), "<init>",
		"(JJJJJLjava/lang/String;Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;ZZZ)V");
	CheckJvm(Env);
	FLocal Module(Env, Text(Env, Target.module_name)), Declaring(Env, Text(Env, Target.declaring_type_name)),
		Method(Env, Text(Env, Target.method_name)), Qualified(Env, Text(Env, Target.qualified_name));
	auto Result = Env->NewObject(static_cast<jclass>(Type.Value), Constructor,
		static_cast<jlong>(Target.program_generation), static_cast<jlong>(Target.module_identity),
		static_cast<jlong>(Target.declaring_type_identity), static_cast<jlong>(Target.method_identity),
		static_cast<jlong>(Target.function_index), Module.Value, Declaring.Value, Method.Value, Qualified.Value,
		static_cast<jboolean>(Target.is_virtual), static_cast<jboolean>(Target.is_const), static_cast<jboolean>(Target.returns_void));
	CheckJvm(Env);
	return Result;
)
JAVA_VOID(genericType, (JNIEnv * Env, jclass, jlong Raw, jobject Input),
	auto *Context = Pointer<vs_interop_generic_type_context>(Raw);
	FDescriptors Pool(Env, &GenericSession(Context));
	auto Description = Pool.HostType(Input);
	Check(vs_interop_generic_type_context_set_type(Context, &Description));
)
JAVA_VOID(genericMember, (JNIEnv * Env, jclass, jlong Raw, jobject Input),
	auto *Context = Pointer<vs_interop_generic_type_context>(Raw);
	FDescriptors Pool(Env, &GenericSession(Context));
	auto Description = Pool.Member(Input);
	Check(vs_interop_generic_type_context_add_member(Context, &Description));
)
JAVA_VOID(genericProtocol, (JNIEnv * Env, jclass, jlong Raw, jobject Input),
	auto *Context = Pointer<vs_interop_generic_type_context>(Raw);
	FDescriptors Pool(Env, &GenericSession(Context));
	auto Description = Pool.Protocol(Input);
	Check(vs_interop_generic_type_context_set_protocol(Context, &Description));
	GenericSession(Context).KeepProtocol(Description);
)
JAVA_RESULT(jobjectArray, genericArguments, (JNIEnv * Env, jclass, jlong Raw),
	auto *Context = Pointer<vs_interop_generic_type_context>(Raw);
	auto Count = vs_interop_generic_type_context_argument_count(Context);
	FLocal Type(Env, Env->FindClass("java/lang/String"));
	CheckJvm(Env);
	auto Result = Env->NewObjectArray(ArraySize(Count), static_cast<jclass>(Type.Value), nullptr);
	CheckJvm(Env);
	for (uint64_t Index = 0; Index < Count; ++Index)
	{
		vs_interop_string_view Argument{};
		Check(vs_interop_generic_type_context_get_argument(Context, Index, &Argument));
		FLocal Name(Env, Text(Env, Argument));
		Env->SetObjectArrayElement(Result, static_cast<jsize>(Index), Name.Value);
		CheckJvm(Env);
	}
	return Result;
)
JAVA_RESULT(jobjectArray, serializeField, (JNIEnv * Env, jclass, jlong Raw, jlong Index),
	auto *Context = Pointer<vs_interop_external_serialize_context>(Raw);
	vs_interop_string_view Name{}, Declared{}, Runtime{};
	uint32_t FieldIndex = 0;
	const vs_interop_value *Output = nullptr;
	Check(vs_interop_external_serialize_context_get_field(Context, Nonnegative(Index), &Name, &Declared, &Runtime, &FieldIndex, &Output));
	return Objects(Env, {Text(Env, Name), Text(Env, Declared), Text(Env, Runtime), BoxLong(Env, FieldIndex), BoxLong(Env, Handle(Output))});
)
JAVA_RESULT(jstring, serializeType, (JNIEnv * Env, jclass, jlong Raw),
	return Text(Env, vs_interop_external_serialize_context_type_name(Pointer<vs_interop_external_serialize_context>(Raw)));
)
JAVA_RESULT(jlong, serializeVersion, (JNIEnv * Env, jclass, jlong Raw),
	return static_cast<jlong>(vs_interop_external_serialize_context_mutation_version(Pointer<vs_interop_external_serialize_context>(Raw)));
)
JAVA_RESULT(jlong, serializeFieldCount, (JNIEnv * Env, jclass, jlong Raw),
	return Count(vs_interop_external_serialize_context_field_count(Pointer<vs_interop_external_serialize_context>(Raw)));
)
JAVA_VOID(serializeBytes, (JNIEnv * Env, jclass, jlong Raw, jbyteArray Input),
	auto Bytes = ReadBytes(Env, Input);
	Check(vs_interop_external_serialize_context_set_bytes(Pointer<vs_interop_external_serialize_context>(Raw), {Bytes.data(), static_cast<uint64_t>(Bytes.size())}));
)
JAVA_RESULT(jbyteArray, deserializeBytes, (JNIEnv * Env, jclass, jlong Raw),
	auto View = vs_interop_external_deserialize_context_bytes(Pointer<vs_interop_external_deserialize_context>(Raw));
	return Bytes(Env, View.data, View.size);
)
JAVA_RESULT(jint, deserializeVersion, (JNIEnv * Env, jclass, jlong Raw),
	return static_cast<jint>(vs_interop_external_deserialize_context_encoded_version(Pointer<vs_interop_external_deserialize_context>(Raw)));
)
JAVA_VOID(deserializeField, (JNIEnv * Env, jclass, jlong Raw, jstring Name, jlong Input),
	auto Field = ReadText(Env, Name);
	Check(vs_interop_external_deserialize_context_add_field(Pointer<vs_interop_external_deserialize_context>(Raw), View(Field), Value(Input)));
)

JAVA_RESULT(jlong, callableRetain, (JNIEnv * Env, jclass, jlong Raw, jlong Input, jboolean OwnerOnly, jboolean WeakThis),
	auto &State = Session(Raw);
	auto Output = std::make_unique<FCallable>();
	Output->Errors = State.Errors;
	Output->Control = State.Control;
	Check(vs_interop_session_retain_callable(State.Session, Value(Input), OwnerOnly, WeakThis, &Output->Callable), State.Session);
	return Handle(Output.release());
)
JAVA_RESULT(jboolean, callableValid, (JNIEnv * Env, jclass, jlong Raw),
	return vs_interop_callable_is_valid(Pointer<FCallable>(Raw)->Callable);
)
JAVA_VOID(callableDestroy, (JNIEnv * Env, jclass, jlong Raw),
	delete Pointer<FCallable>(Raw);
)
JAVA_RESULT(jlong, callableInvoke, (JNIEnv * Env, jclass, jlong Raw, jlongArray Arguments),
	auto *Callable = Pointer<FCallable>(Raw);
	auto Errors = Callable->Errors;
	FCallableUse Use(Callable->Control);
	auto *CoreCallable = Callable->Callable;
	auto Args = Values(Env, Arguments);
	FValue Output;
	vs_interop_run_result Result{};
	Result.struct_size = sizeof(Result);
	auto Status = vs_interop_callable_invoke(CoreCallable, Args.data(), Args.size(), Output.Data, &Result);
	Errors->Check();
	CheckRun(Status, Result);
	return Output.Release();
)
