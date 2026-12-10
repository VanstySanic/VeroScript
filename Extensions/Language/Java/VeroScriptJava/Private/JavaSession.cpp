// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "JavaInternal.h"

using namespace VeroScript::Java;

namespace
{
	void Line(vs_interop_string_view Message, void *Raw, const char *Name) noexcept
	{
		auto &Callback = *static_cast<FCallback *>(Raw);
		try
		{
			FEnv Thread(Callback);
			auto *Env = Thread.Env;
			if (Env->PushLocalFrame(16) < 0)
			{
				Env->ExceptionClear();
				Callback.Errors->Record("Cannot allocate Java callback frame");
				return;
			}
			try
			{
				FLocal Consumer(Env, Object(Env, Callback.Object, Name, "()Ljava/util/function/Consumer;"));
				if (Consumer.Value)
				{
					FLocal Class(Env, Env->GetObjectClass(Consumer.Value));
					CheckJvm(Env);
					auto Method = Env->GetMethodID(static_cast<jclass>(Class.Value), "accept", "(Ljava/lang/Object;)V");
					CheckJvm(Env);
					FLocal TextValue(Env, Text(Env, Message));
					Env->CallVoidMethod(Consumer.Value, Method, TextValue.Value);
					if (Env->ExceptionCheck())
					{
						Callback.Errors->Record(TakeException(Env));
					}
				}
			}
			catch (...)
			{
				Callback.Errors->Record(Env->ExceptionCheck() ? TakeException(Env) : "Java output callback failed");
			}
			Env->PopLocalFrame(nullptr);
		}
		catch (...)
		{
			Callback.Errors->Record("Cannot enter Java output callback");
		}
	}
	void VS_INTEROP_CALL Print(vs_interop_string_view Message, void *Raw) noexcept
	{
		Line(Message, Raw, "print");
	}
	void VS_INTEROP_CALL DiagnosticLine(vs_interop_string_view Message, void *Raw) noexcept
	{
		Line(Message, Raw, "diagnostic");
	}

	uint8_t VS_INTEROP_CALL ConsoleQuery(vs_interop_console_info *Output, void *Raw) noexcept
	{
		auto &Callback = *static_cast<FCallback *>(Raw);
		try
		{
			FEnv Thread(Callback);
			auto *Env = Thread.Env;
			if (Env->PushLocalFrame(16) < 0)
			{
				Env->ExceptionClear();
				return 0;
			}
			uint8_t Success = 0;
			try
			{
				FLocal Query(Env, Object(Env, Callback.Object, "consoleQuery", "()Lorg/veroscript/Session$ConsoleQuery;"));
				FLocal Info(Env, Object(Env, Query.Value, "query", "()Lorg/veroscript/Session$ConsoleInfo;"));
				if (!Info.Value)
				{
					Callback.Errors->Record("Java console query returned null");
				}
				else
				{
					Output->flags = static_cast<uint32_t>(Int(Env, Info.Value, "capabilities")) |
									(Boolean(Env, Info.Value, "terminal") ? VS_INTEROP_CONSOLE_OUTPUT_TERMINAL : 0u);
					Output->width = Int(Env, Info.Value, "columns");
					Output->height = Int(Env, Info.Value, "rows");
					Success = 1;
				}
			}
			catch (...)
			{
				Callback.Errors->Record(Env->ExceptionCheck() ? TakeException(Env) : "Java console query failed");
			}
			Env->PopLocalFrame(nullptr);
			return Success;
		}
		catch (...)
		{
			Callback.Errors->Record("Cannot enter Java console query");
			return 0;
		}
	}
	uint8_t VS_INTEROP_CALL ConsoleControl(uint32_t Operation, int32_t First, int32_t Second, void *Raw) noexcept
	{
		auto &Callback = *static_cast<FCallback *>(Raw);
		try
		{
			FEnv Thread(Callback);
			auto *Env = Thread.Env;
			if (Env->PushLocalFrame(16) < 0)
			{
				Env->ExceptionClear();
				return 0;
			}
			uint8_t Success = 0;
			try
			{
				FLocal Control(Env, Object(Env, Callback.Object, "consoleControl", "()Lorg/veroscript/Session$ConsoleControl;"));
				FLocal Class(Env, Env->GetObjectClass(Control.Value));
				CheckJvm(Env);
				auto Method = Env->GetMethodID(static_cast<jclass>(Class.Value), "control", "(III)Z");
				CheckJvm(Env);
				Success = Env->CallBooleanMethod(Control.Value, Method, static_cast<jint>(Operation), First, Second);
				if (Env->ExceptionCheck())
				{
					Callback.Errors->Record(TakeException(Env));
					Success = 0;
				}
			}
			catch (...)
			{
				Callback.Errors->Record(Env->ExceptionCheck() ? TakeException(Env) : "Java console control failed");
			}
			Env->PopLocalFrame(nullptr);
			return Success;
		}
		catch (...)
		{
			Callback.Errors->Record("Cannot enter Java console control");
			return 0;
		}
	}
	uint8_t VS_INTEROP_CALL ConsoleWrite(vs_interop_string_view Message, void *Raw) noexcept
	{
		auto &Callback = *static_cast<FCallback *>(Raw);
		try
		{
			FEnv Thread(Callback);
			auto *Env = Thread.Env;
			if (Env->PushLocalFrame(16) < 0)
			{
				Env->ExceptionClear();
				return 0;
			}
			uint8_t Success = 0;
			try
			{
				FLocal Write(Env, Object(Env, Callback.Object, "consoleWrite", "()Lorg/veroscript/Session$ConsoleWrite;"));
				FLocal Class(Env, Env->GetObjectClass(Write.Value));
				CheckJvm(Env);
				auto Method = Env->GetMethodID(static_cast<jclass>(Class.Value), "write", "(Ljava/lang/String;)Z");
				CheckJvm(Env);
				FLocal MessageText(Env, Text(Env, Message));
				Success = Env->CallBooleanMethod(Write.Value, Method, MessageText.Value);
				if (Env->ExceptionCheck())
				{
					Callback.Errors->Record(TakeException(Env));
					Success = 0;
				}
			}
			catch (...)
			{
				Callback.Errors->Record(Env->ExceptionCheck() ? TakeException(Env) : "Java console write failed");
			}
			Env->PopLocalFrame(nullptr);
			return Success;
		}
		catch (...)
		{
			Callback.Errors->Record("Cannot enter Java console write");
			return 0;
		}
	}
	vs_interop_string_list ConfigList(JNIEnv *Env, FDescriptors &Pool, jobject Config, const char *Name)
	{
		FLocal List(Env, Object(Env, Config, Name, "()Ljava/util/List;"));
		return Pool.StringList(List.Value);
	}
	vs_interop_config Config(JNIEnv *Env, FDescriptors &Pool, jobject Input)
	{
		vs_interop_config Result{};
		Result.struct_size = sizeof(Result);
		Result.import_paths = ConfigList(Env, Pool, Input, "importPaths");
		Result.implicit_import_paths = ConfigList(Env, Pool, Input, "implicitImports");
		Result.script_args = ConfigList(Env, Pool, Input, "arguments");
		Result.defines = ConfigList(Env, Pool, Input, "defines");
		Result.stdlib_search_paths = ConfigList(Env, Pool, Input, "stdlibPaths");
		Result.bytecode_cache_directory = Pool.String(Input, "cacheDirectory");
		Result.max_call_depth = Nonnegative(Long(Env, Input, "maxCallDepth"));
		Result.max_instructions = Nonnegative(Long(Env, Input, "maxInstructions"));
		Result.timeout_milliseconds = Nonnegative(Long(Env, Input, "timeoutMilliseconds"));
		FLocal Backend(Env, Object(Env, Input, "backend", "()Lorg/veroscript/Configuration$Backend;"));
		Result.execution_backend = static_cast<uint32_t>(Int(Env, Backend.Value, "ordinal"));
		Result.use_bytecode_cache = Boolean(Env, Input, "useCache");
		Result.allow_circular_imports = Boolean(Env, Input, "allowCircularImports");
		Result.allow_project_wide_access = Boolean(Env, Input, "allowProjectWideAccess");
		Result.enable_execution_control = Boolean(Env, Input, "executionControl");
		Result.capability_policy_enabled = Boolean(Env, Input, "capabilityPolicy");
		Result.allowed_script_capabilities = static_cast<uint32_t>(Int(Env, Input, "allowedCapabilities"));
		return Result;
	}
} // namespace

JAVA_RESULT(jlong, sessionCreate, (JNIEnv * Env, jclass, jobject Options),
	auto State = std::make_unique<FSession>();
	State->Options = new FCallback(Env, Options, State.get());
	vs_interop_session_options NativeOptions{};
	NativeOptions.struct_size = sizeof(NativeOptions);
	FLocal PrintCallback(Env, Object(Env, Options, "print", "()Ljava/util/function/Consumer;"));
	FLocal DiagnosticCallback(Env, Object(Env, Options, "diagnostic", "()Ljava/util/function/Consumer;"));
	FLocal Query(Env, Object(Env, Options, "consoleQuery", "()Lorg/veroscript/Session$ConsoleQuery;"));
	FLocal Control(Env, Object(Env, Options, "consoleControl", "()Lorg/veroscript/Session$ConsoleControl;"));
	FLocal Write(Env, Object(Env, Options, "consoleWrite", "()Lorg/veroscript/Session$ConsoleWrite;"));
	NativeOptions.print_callback = PrintCallback.Value ? Print : nullptr;
	NativeOptions.diagnostic_callback = DiagnosticCallback.Value ? DiagnosticLine : nullptr;
	NativeOptions.console_query_callback = Query.Value ? ConsoleQuery : nullptr;
	NativeOptions.console_control_callback = Control.Value ? ConsoleControl : nullptr;
	NativeOptions.console_write_callback = Write.Value ? ConsoleWrite : nullptr;
	NativeOptions.user_data = State->Options;
	Check(vs_interop_session_create(&NativeOptions, &State->Session));
	return Handle(State.release());
)
JAVA_VOID(sessionDestroy, (JNIEnv * Env, jclass, jlong Raw, jbooleanArray Consumed),
	if (!Consumed || Env->GetArrayLength(Consumed) != 1)
	{
		throw FError(VS_INTEROP_STATUS_INVALID_ARGUMENT, "Missing destruction receipt");
	}
	auto *State = Pointer<FSession>(Raw);
	auto Errors = State->Errors;
	{
		std::lock_guard<std::mutex> Lock(State->Control->Mutex);
		if (State->Control->ActiveCallables || State->Control->ActiveCallbacks != 0 || FEnv::InUnboundCallback())
		{
			throw FError(VS_INTEROP_STATUS_BUSY, "Cannot close a session during a native callback or callable invocation");
		}
		State->Control->Closing = true;
	}
	// Callback roots survive all synchronous Core finalization.
	try
	{
		State->RetainProtocols();
		Check(vs_interop_session_destroy(State->Session));
	}
	catch (...)
	{
		{
			std::lock_guard<std::mutex> Lock(State->Control->Mutex);
			State->Control->Closing = false;
		}
		throw;
	}
	State->Session = nullptr;
	const jboolean True = JNI_TRUE;
	Env->SetBooleanArrayRegion(Consumed, 0, 1, &True);
	delete State;
	CheckJvm(Env);
	Errors->Check();
)
JAVA_VOID(sessionConfigure, (JNIEnv * Env, jclass, jlong Raw, jobject Input, jlong Environment, jboolean Replace),
	auto &State = Session(Raw);
	FDescriptors Pool(Env, &State);
	auto NativeConfig = Config(Env, Pool, Input);
	FLocal OverlayList(Env, Object(Env, Input, "overlays", "()Ljava/util/List;"));
	FLocal OverlayItems(Env, Items(Env, OverlayList.Value));
	std::vector<vs_interop_source_overlay> Overlays;
	const auto OverlayCount = Env->GetArrayLength(static_cast<jobjectArray>(OverlayItems.Value));
	Overlays.reserve(static_cast<size_t>(OverlayCount));
	for (jsize Index = 0; Index < OverlayCount; ++Index)
	{
		FLocal Item(Env, Env->GetObjectArrayElement(static_cast<jobjectArray>(OverlayItems.Value), Index));
		CheckJvm(Env);
		Overlays.push_back({Pool.String(Item.Value, "path"), Pool.String(Item.Value, "source")});
	}
	NativeConfig.source_overlays = Overlays.data();
	NativeConfig.source_overlay_count = Overlays.size();
	FLocal MacroList(Env, Object(Env, Input, "macros", "()Ljava/util/List;"));
	FLocal MacroItems(Env, Items(Env, MacroList.Value));
	std::vector<vs_interop_predefined_macro> Macros;
	const auto MacroCount = Env->GetArrayLength(static_cast<jobjectArray>(MacroItems.Value));
	Macros.reserve(static_cast<size_t>(MacroCount));
	for (jsize Index = 0; Index < MacroCount; ++Index)
	{
		FLocal Item(Env, Env->GetObjectArrayElement(static_cast<jobjectArray>(MacroItems.Value), Index));
		CheckJvm(Env);
		vs_interop_predefined_macro Macro{};
		Macro.struct_size = sizeof(Macro);
		Macro.name = Pool.String(Item.Value, "name");
		Macro.body = Pool.String(Item.Value, "body");
		Macro.source_name = Pool.String(Item.Value, "sourceName");
		Macro.variadic = Boolean(Env, Item.Value, "variadic");
		FLocal Parameters(Env, Object(Env, Item.Value, "parameters", "()Ljava/util/List;"));
		Macro.parameters = Pool.StringList(Parameters.Value);
		Macros.push_back(Macro);
	}
	NativeConfig.predefined_macros = Macros.data();
	NativeConfig.predefined_macro_count = Macros.size();
	auto Status = Replace ? vs_interop_session_apply_config_with_environment(State.Session, &NativeConfig, Environment ? Pointer<vs_interop_module_environment>(Environment) : nullptr) : vs_interop_session_apply_config(State.Session, &NativeConfig);
	State.Finish();
	Check(Status, State.Session);
)
JAVA_RESULT(jintArray, sessionLoadSource, (JNIEnv * Env, jclass, jlong Raw, jstring Source, jstring Label),
	auto &State = Session(Raw);
	auto Code = ReadText(Env, Source);
	auto File = ReadText(Env, Label);
	vs_interop_run_result Result{};
	Result.struct_size = sizeof(Result);
	auto Status = vs_interop_session_load_source(State.Session, View(Code), View(File), &Result);
	State.Finish();
	return RunResult(Env, Status, Result);
)
JAVA_RESULT(jintArray, sessionLoadFile, (JNIEnv * Env, jclass, jlong Raw, jstring Path),
	auto &State = Session(Raw);
	auto File = ReadText(Env, Path);
	vs_interop_run_result Result{};
	Result.struct_size = sizeof(Result);
	auto Status = vs_interop_session_load_file(State.Session, View(File), &Result);
	State.Finish();
	return RunResult(Env, Status, Result);
)
JAVA_RESULT(jintArray, sessionRun, (JNIEnv * Env, jclass, jlong Raw, jint Mode),
	auto &State = Session(Raw);
	vs_interop_run_result Result{};
	Result.struct_size = sizeof(Result);
	auto Status = vs_interop_session_run(State.Session, static_cast<uint32_t>(Mode), &Result);
	State.Finish();
	return RunResult(Env, Status, Result);
)
JAVA_RESULT(jintArray, sessionReload, (JNIEnv * Env, jclass, jlong Raw),
	auto &State = Session(Raw);
	vs_interop_run_result Result{};
	Result.struct_size = sizeof(Result);
	auto Status = vs_interop_session_reload(State.Session, &Result);
	State.Finish();
	return RunResult(Env, Status, Result);
)
JAVA_RESULT(jlongArray, sessionReloadStatus, (JNIEnv * Env, jclass, jlong Raw),
	auto &State = Session(Raw);
	vs_interop_reload_status Status{};
	Status.struct_size = sizeof(Status);
	Check(vs_interop_session_get_reload_status(State.Session, &Status), State.Session);
	return Longs(Env, {static_cast<jlong>(Status.state), static_cast<jlong>(Status.operation_id),
						  static_cast<jlong>(Status.previous_generation), static_cast<jlong>(Status.candidate_generation),
						  static_cast<jlong>(Status.current_generation), static_cast<jlong>(Status.committed_generation)});
)
JAVA_VOID(sessionClear, (JNIEnv * Env, jclass, jlong Raw),
	auto &State = Session(Raw);
	auto Status = vs_interop_session_clear(State.Session);
	State.Finish();
	Check(Status, State.Session);
)
JAVA_RESULT(jboolean, sessionLoaded, (JNIEnv * Env, jclass, jlong Raw),
	return vs_interop_session_is_loaded(Session(Raw).Session);
)
JAVA_VOID(sessionInput, (JNIEnv * Env, jclass, jlong Raw, jstring Text),
	auto &State = Session(Raw);
	auto Input = ReadText(Env, Text);
	Check(vs_interop_session_set_input(State.Session, View(Input)), State.Session);
)
JAVA_VOID(sessionHotReload, (JNIEnv * Env, jclass, jlong Raw, jboolean Enabled),
	auto &State = Session(Raw);
	auto Status = vs_interop_session_set_hot_reload_enabled(State.Session, Enabled);
	State.Finish();
	Check(Status, State.Session);
)
JAVA_RESULT(jboolean, sessionHotReloadEnabled, (JNIEnv * Env, jclass, jlong Raw),
	return vs_interop_session_is_hot_reload_enabled(Session(Raw).Session);
)
JAVA_VOID(sessionCancel, (JNIEnv * Env, jclass, jlong Raw),
	Check(vs_interop_session_request_cancel(Session(Raw).Session));
)
JAVA_RESULT(jstring, sessionError, (JNIEnv * Env, jclass, jlong Raw),
	return Text(Env, LastError(Session(Raw).Session));
)
JAVA_RESULT(jlong, sessionCall, (JNIEnv * Env, jclass, jlong Raw, jstring Name, jlong Receiver, jlongArray Arguments, jboolean Bypass),
	auto &State = Session(Raw);
	auto Target = ReadText(Env, Name);
	auto Args = Values(Env, Arguments);
	FValue Output;
	vs_interop_run_result Result{};
	Result.struct_size = sizeof(Result);
	auto Status = !Receiver ? vs_interop_session_call_function(State.Session, View(Target), Args.data(), Args.size(), Output.Data, &Result)
				  : Bypass	? vs_interop_session_call_method_bypassing_interceptor(State.Session, Value(Receiver), View(Target), Args.data(), Args.size(), Output.Data, &Result)
							: vs_interop_session_call_method(State.Session, Value(Receiver), View(Target), Args.data(), Args.size(), Output.Data, &Result);
	State.Finish();
	CheckRun(Status, Result, State.Session);
	return Output.Release();
)
JAVA_RESULT(jlong, sessionConstruct, (JNIEnv * Env, jclass, jlong Raw, jstring Name, jlongArray Arguments),
	auto &State = Session(Raw);
	auto Target = ReadText(Env, Name);
	auto Args = Values(Env, Arguments);
	FValue Output;
	vs_interop_run_result Result{};
	Result.struct_size = sizeof(Result);
	auto Status = vs_interop_session_construct_object(State.Session, View(Target), Args.data(), Args.size(), Output.Data, &Result);
	State.Finish();
	CheckRun(Status, Result, State.Session);
	return Output.Release();
)
JAVA_RESULT(jboolean, sessionHas, (JNIEnv * Env, jclass, jlong Raw, jstring Name, jlong Receiver, jint ArgumentCount),
	if (ArgumentCount < 0)
	{
		throw FError(VS_INTEROP_STATUS_INVALID_ARGUMENT, "Negative argument count");
	}
	auto &State = Session(Raw);
	auto Target = ReadText(Env, Name);
	uint8_t Has = 0;
	Check(Receiver ? vs_interop_session_has_method(State.Session, Value(Receiver), View(Target), static_cast<uint32_t>(ArgumentCount), &Has)
				   : vs_interop_session_has_function(State.Session, View(Target), static_cast<uint32_t>(ArgumentCount), &Has),
		State.Session);
	return Has;
)
JAVA_RESULT(jlong, sessionGet, (JNIEnv * Env, jclass, jlong Raw, jlong Receiver, jstring Name),
	auto &State = Session(Raw);
	auto Field = ReadText(Env, Name);
	FValue Output;
	vs_interop_run_result Result{};
	Result.struct_size = sizeof(Result);
	auto Status = Receiver ? vs_interop_session_get_field(State.Session, Value(Receiver), View(Field), Output.Data, &Result)
						   : vs_interop_session_get_global(State.Session, View(Field), Output.Data, &Result);
	State.Finish();
	CheckRun(Status, Result, State.Session);
	return Output.Release();
)
JAVA_VOID(sessionSet, (JNIEnv * Env, jclass, jlong Raw, jlong Receiver, jstring Name, jlong Input),
	auto &State = Session(Raw);
	auto Field = ReadText(Env, Name);
	vs_interop_run_result Result{};
	Result.struct_size = sizeof(Result);
	auto Status = Receiver ? vs_interop_session_set_field(State.Session, Value(Receiver), View(Field), Value(Input), &Result)
						   : vs_interop_session_set_global(State.Session, View(Field), Value(Input), &Result);
	State.Finish();
	CheckRun(Status, Result, State.Session);
)
JAVA_VOID(sessionDefaults, (JNIEnv * Env, jclass, jlong Raw, jlong Input),
	auto &State = Session(Raw);
	vs_interop_run_result Result{};
	Result.struct_size = sizeof(Result);
	auto Status = vs_interop_session_apply_class_defaults(State.Session, Value(Input), &Result);
	State.Finish();
	CheckRun(Status, Result, State.Session);
)
JAVA_RESULT(jstring, sessionExport, (JNIEnv * Env, jclass, jlong Raw, jboolean Reflection),
	auto &State = Session(Raw);
	vs_interop_buffer *Output = nullptr;
	auto Status = Reflection ? vs_interop_session_export_reflection_json(State.Session, &Output) : vs_interop_session_export_bindings_json(State.Session, &Output);
	std::unique_ptr<vs_interop_buffer, decltype(&vs_interop_buffer_destroy)> Owner(Output, vs_interop_buffer_destroy);
	Check(Status, State.Session);
	return BufferText(Env, Owner.release());
)
JAVA_VOID(sessionBackend, (JNIEnv * Env, jclass, jlong Raw, jstring Path, jboolean Vm),
	auto &State = Session(Raw);
	auto Name = ReadText(Env, Path);
	Check(Vm ? vs_interop_session_set_vm_backend(State.Session, View(Name)) : vs_interop_session_set_jit_backend(State.Session, View(Name)), State.Session);
)
JAVA_RESULT(jobjectArray, sessionBackendInfo, (JNIEnv * Env, jclass, jlong Raw, jboolean Vm),
	auto &State = Session(Raw);
	if (Vm)
	{
		vs_interop_vm_backend_info Info{};
		Info.struct_size = sizeof(Info);
		Check(vs_interop_session_get_vm_backend_info(State.Session, &Info), State.Session);
		return Objects(Env, {BoxInt(Env, 0), BoxInt(Env, static_cast<jint>(Info.flags)), Text(Env, Info.id), Text(Env, Info.version),
								Text(Env, Info.target), Text(Env, Info.library_path), BoxLong(Env, static_cast<jlong>(Info.capabilities)), BoxBoolean(Env, false)});
	}
	vs_interop_jit_backend_info Info{};
	Info.struct_size = sizeof(Info);
	Check(vs_interop_session_get_jit_backend_info(State.Session, &Info), State.Session);
	return Objects(Env, {BoxInt(Env, static_cast<jint>(Info.backend)), BoxInt(Env, 0), Text(Env, Info.id), Text(Env, std::string()), Text(Env, Info.target), Text(Env, std::string()), BoxLong(Env, static_cast<jlong>(Info.capabilities)), BoxBoolean(Env, Info.native_code != 0)});
)
JAVA_VOID(sessionJitPolicy, (JNIEnv * Env, jclass, jlong Raw, jint Threshold, jlong Attempts, jlong Entries, jlong Eager, jboolean Reuse, jboolean Controlled),
	auto &State = Session(Raw);
	vs_interop_jit_policy Policy{};
	Policy.struct_size = sizeof(Policy);
	Policy.mixed_hot_call_threshold = static_cast<uint32_t>(Nonnegative(Threshold));
	Policy.max_compile_attempts = Nonnegative(Attempts);
	Policy.max_cached_entries = Nonnegative(Entries);
	Policy.eager_compile_budget = Nonnegative(Eager);
	Policy.reuse_session_code = Reuse;
	Policy.enable_controlled_mixed = Controlled;
	Check(vs_interop_session_set_jit_policy(State.Session, &Policy), State.Session);
)
JAVA_VOID(sessionJitLimits, (JNIEnv * Env, jclass, jlong Raw, jlong NativeBytes, jlong RetainedBytes),
	auto &State = Session(Raw);
	vs_interop_jit_cache_limits Limits{};
	Limits.struct_size = sizeof(Limits);
	Limits.max_native_bytes = Nonnegative(NativeBytes);
	Limits.max_retained_payload_bytes = Nonnegative(RetainedBytes);
	Check(vs_interop_session_set_jit_cache_limits(State.Session, &Limits), State.Session);
)
JAVA_RESULT(jlongArray, sessionGetJitLimits, (JNIEnv * Env, jclass, jlong Raw),
	auto &State = Session(Raw);
	vs_interop_jit_cache_limits Limits{};
	Limits.struct_size = sizeof(Limits);
	Check(vs_interop_session_get_jit_cache_limits(State.Session, &Limits), State.Session);
	return Longs(Env, {Count(Limits.max_native_bytes), Count(Limits.max_retained_payload_bytes)});
)
JAVA_VOID(sessionLimits, (JNIEnv * Env, jclass, jlong Raw, jint Kind, jlongArray Input),
	auto &State = Session(Raw);
	if (!Input)
	{
		throw FError(VS_INTEROP_STATUS_INVALID_ARGUMENT, "Missing limits");
	}
	auto Count = Env->GetArrayLength(Input);
	std::vector<jlong> Data(static_cast<size_t>(Count));
	if (Count)
	{
		Env->GetLongArrayRegion(Input, 0, Count, Data.data());
	}
	CheckJvm(Env);
	if (Kind == 0 && Count == 2)
	{
		vs_interop_memory_limits Limits{};
		Limits.struct_size = sizeof(Limits);
		Limits.max_buffer_bytes = Nonnegative(Data[0]);
		Limits.max_retained_bytes = Nonnegative(Data[1]);
		Check(vs_interop_session_set_memory_limits(State.Session, &Limits), State.Session);
	}
	else if (Kind == 1 && Count == 5)
	{
		vs_interop_numeric_limits Limits{};
		Limits.struct_size = sizeof(Limits);
		Limits.max_value_bits = Nonnegative(Data[0]);
		Limits.max_input_bytes = Nonnegative(Data[1]);
		Limits.max_output_bytes = Nonnegative(Data[2]);
		Limits.max_scratch_bytes = Nonnegative(Data[3]);
		Limits.max_work_units = Nonnegative(Data[4]);
		Check(vs_interop_session_set_numeric_limits(State.Session, &Limits), State.Session);
	}
	else if (Kind == 2 && Count == 3)
	{
		vs_interop_stdlib_limits Limits{};
		Limits.struct_size = sizeof(Limits);
		Limits.max_text_bytes = Nonnegative(Data[0]);
		Limits.max_read_bytes = Nonnegative(Data[1]);
		Limits.max_split_parts = Nonnegative(Data[2]);
		Check(vs_interop_session_set_stdlib_limits(State.Session, &Limits), State.Session);
	}
	else
	{
		throw FError(VS_INTEROP_STATUS_INVALID_ARGUMENT, "Invalid limit descriptor");
	}
)

JAVA_RESULT(jlongArray, sessionJitStats, (JNIEnv * Env, jclass, jlong Raw, jboolean Cache),
	auto &State = Session(Raw);
	if (Cache)
	{
		vs_interop_jit_cache_stats Stats{};
		Stats.struct_size = sizeof(Stats);
		Check(vs_interop_session_get_jit_cache_stats(State.Session, &Stats), State.Session);
		return Longs(Env, {Count(Stats.compile_attempts), Count(Stats.retained_payload_bytes), Count(Stats.native_bytes), Stats.resource_limit_reached});
	}
	vs_interop_jit_stats Stats{};
	Stats.struct_size = sizeof(Stats);
	Check(vs_interop_session_get_last_jit_stats(State.Session, &Stats), State.Session);
	return Longs(Env, {Count(Stats.compile_attempts), Count(Stats.cache_hits), Count(Stats.compiled_entries), Count(Stats.native_leaf_entries), Count(Stats.native_cfg_entries), Count(Stats.bridge_trampoline_entries), Count(Stats.linear_trampoline_entries), Count(Stats.vm_trampoline_entries), Count(Stats.unsupported_entries), Count(Stats.dispatch_attempts), Count(Stats.dispatches), Count(Stats.fallbacks), Count(Stats.failures), Count(Stats.cache_invalidations), Count(Stats.hotness_deferrals), Count(Stats.hot_functions), Count(Stats.compile_budget_skips), Count(Stats.cache_capacity_skips), Count(Stats.eager_compile_skips), Count(Stats.array_fast_path_pushes), Count(Stats.array_fast_path_gets), Count(Stats.array_fast_path_sets), Count(Stats.scalar_map_fast_path_gets), Count(Stats.scalar_map_fast_path_sets), Count(Stats.scalar_method_fast_path_i32), Count(Stats.scalar_method_fast_path_u32), Count(Stats.scalar_method_fast_path_f64), Count(Stats.scalar_function_fast_path_i32), Count(Stats.scalar_function_fast_path_u32), Count(Stats.scalar_function_fast_path_f64), Count(Stats.scalar_native_fast_path_calls), Count(Stats.inlined_call_sites), Count(Stats.linear_frame_reuses), Count(Stats.linear_scratch_reuses), Count(Stats.linear_scratch_allocations), Count(Stats.linear_argument_scratch_leases), Count(Stats.linear_argument_scratch_reuses), Count(Stats.scalar_method_fast_path_mixed), Count(Stats.scalar_function_fast_path_mixed), Count(Stats.direct_native_calls), Count(Stats.cost_model_vm_fallbacks), Count(Stats.native_typed_loop_executions), Count(Stats.controlled_native_executions), Count(Stats.aot_executions), Count(Stats.native_leaf_executions), Count(Stats.native_cfg_executions), Count(Stats.bridge_executions), Count(Stats.linear_executions), Count(Stats.vm_trampoline_executions)});
)
