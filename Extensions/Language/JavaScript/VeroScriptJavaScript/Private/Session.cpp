// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "Addon.h"

#include <limits>

namespace VeroScript::JavaScript
{
	namespace
	{
		constexpr napi_type_tag SessionTag{0x597ceda55b0a4d16ULL, 0x8e1b0f8d91832f3dULL};
		using FBuffer = std::unique_ptr<vs_interop_buffer, decltype(&vs_interop_buffer_destroy)>;
		using FPackage = std::unique_ptr<vs_interop_package, decltype(&vs_interop_package_destroy)>;

		napi_value BufferText(napi_env Env, const vs_interop_buffer* Buffer)
		{
			const auto Bytes = vs_interop_buffer_view(Buffer);
			return Text(Env, vs_interop_string_view{reinterpret_cast<const char*>(Bytes.data), Bytes.size});
		}

		template<class T, class Read>
		T ConfigOption(napi_env Env, napi_value Options, const char* Key, T Default, Read Reader)
		{
			const auto Item = Get(Env, Options, Key);
			return Type(Env, Item) == napi_undefined ? Default : Reader(Item);
		}

		struct FStringList
		{
			std::vector<std::string> Strings;
			std::vector<vs_interop_string_view> Views;

			FStringList(napi_env Env, napi_value Options, const char* Name)
			{
				const auto Items = Get(Env, Options, Name);
				if (Type(Env, Items) == napi_undefined)
				{
					return;
				}
				const uint32_t Size = Length(Env, Items);
				Strings.reserve(Size);
				Views.reserve(Size);
				for (uint32_t Index = 0; Index < Size; ++Index)
				{
					Strings.push_back(String(Env, At(Env, Items, Index)));
				}
				for (const auto& Item : Strings)
				{
					Views.push_back(View(Item));
				}
			}

			vs_interop_string_list GetList() const { return {Views.data(), Views.size()}; }
		};

		vs_interop_execution_backend Backend(std::string_view Name)
		{
			if (Name == "vm") return VS_INTEROP_BACKEND_VM;
			if (Name == "mixed") return VS_INTEROP_BACKEND_MIXED;
			if (Name == "jit") return VS_INTEROP_BACKEND_JIT;
			throw std::invalid_argument("Expected vm, mixed or jit");
		}

		vs_interop_run_mode RunMode(std::string_view Name)
		{
			if (Name == "script") return VS_INTEROP_RUN_SCRIPT;
			if (Name == "eval") return VS_INTEROP_RUN_EVAL;
			if (Name == "evalOnce") return VS_INTEROP_RUN_EVAL_ONCE;
			throw std::invalid_argument("Expected script, eval or evalOnce");
		}

		napi_value Create(napi_env Env, napi_callback_info)
		{
			auto State = std::make_unique<FSession>(Env);
			const auto Handle = Object(Env);
			Check(Env, napi_type_tag_object(Env, Handle, &SessionTag));
			Check(Env, napi_wrap(Env, Handle, State.get(),
				[](napi_env, void* Raw, void*) { delete static_cast<FSession*>(Raw); }, nullptr, nullptr));
			State.release();
			return Handle;
		}

		napi_value Close(napi_env Env, napi_callback_info Info)
		{
			const FCall Call(Env, Info, 1);
			Session(Env, Call[0], true).Close();
			return Undefined(Env);
		}

		napi_value Configure(napi_env Env, napi_callback_info Info)
		{
			const FCall Call(Env, Info, 2);
			auto& State = Session(Env, Call[0]);
			const FSessionOperation Operation(State);
			const auto Options = Call[1];
			if (Type(Env, Options) != napi_object)
			{
				throw std::invalid_argument("Expected session options");
			}
			const auto UIntOption = [Env, Options](const char* Key, uint64_t Default)
			{
				return ConfigOption(Env, Options, Key, Default, [Env](napi_value Item) { return UInt(Env, Item); });
			};
			const auto BoolOption = [Env, Options](const char* Key)
			{
				return ConfigOption(Env, Options, Key, false, [Env](napi_value Item) { return Bool(Env, Item); });
			};
			const auto StringOption = [Env, Options](const char* Key, std::string Default = {})
			{
				return ConfigOption(Env, Options, Key, std::move(Default), [Env](napi_value Item) { return String(Env, Item); });
			};
			const FStringList Imports(Env, Options, "importPaths");
			const FStringList ImplicitImports(Env, Options, "implicitImports");
			const FStringList Arguments(Env, Options, "scriptArgs");
			const FStringList Defines(Env, Options, "defines");
			const FStringList Stdlib(Env, Options, "stdlibPaths");
			std::vector<std::pair<std::string, std::string>> OverlayText;
			std::vector<vs_interop_source_overlay> OverlayViews;
			const auto OverlayItems = Get(Env, Options, "sourceOverlays");
			if (Type(Env, OverlayItems) != napi_undefined)
			{
				const auto Size = Length(Env, OverlayItems);
				OverlayText.reserve(Size);
				OverlayViews.reserve(Size);
				for (uint32_t Index = 0; Index < Size; ++Index)
				{
					const auto Item = At(Env, OverlayItems, Index);
					OverlayText.emplace_back(String(Env, Get(Env, Item, "path")), String(Env, Get(Env, Item, "source")));
				}
				for (const auto& Item : OverlayText)
				{
					OverlayViews.push_back({View(Item.first), View(Item.second)});
				}
			}
			const auto Cache = StringOption("bytecodeCacheDirectory");
			vs_interop_config Config{};
			Config.struct_size = sizeof(Config);
			Config.import_paths = Imports.GetList();
			Config.implicit_import_paths = ImplicitImports.GetList();
			Config.script_args = Arguments.GetList();
			Config.defines = Defines.GetList();
			Config.stdlib_search_paths = Stdlib.GetList();
			Config.source_overlays = OverlayViews.data();
			Config.source_overlay_count = OverlayViews.size();
			Config.bytecode_cache_directory = View(Cache);
			Config.use_bytecode_cache = BoolOption("useBytecodeCache");
			Config.allow_circular_imports = BoolOption("allowCircularImports");
			Config.allow_project_wide_access = BoolOption("allowProjectWideAccess");
			Config.execution_backend = Backend(StringOption("backend", "vm"));
			Config.max_call_depth = UIntOption("maxCallDepth", 0);
			Config.max_instructions = UIntOption("maxInstructions", 0);
			Config.timeout_milliseconds = UIntOption("timeoutMilliseconds", 0);
			Config.enable_execution_control = BoolOption("executionControl");
			const auto Capabilities = Get(Env, Options, "allowedScriptCapabilities");
			if (Type(Env, Capabilities) != napi_undefined)
			{
				Config.capability_policy_enabled = 1;
				Config.allowed_script_capabilities = static_cast<uint32_t>(UInt(Env, Capabilities, UINT32_MAX));
			}
			SessionStatus(State.Handle, vs_interop_session_apply_config(State.Handle, &Config), "Configure session");
			return Undefined(Env);
		}

		enum class EOperation { LoadSource, LoadFile, Run, Reload, Clear, Cancel, IsLoaded, Input, HotReload };
		constexpr EOperation LoadSource = EOperation::LoadSource, LoadFile = EOperation::LoadFile,
			Run = EOperation::Run, Reload = EOperation::Reload, Clear = EOperation::Clear,
			Cancel = EOperation::Cancel, IsLoaded = EOperation::IsLoaded, Input = EOperation::Input, HotReload = EOperation::HotReload;

		template<EOperation Command>
		napi_value Operate(napi_env Env, napi_callback_info Info)
		{
			constexpr size_t Required = Command == LoadSource ? 3 :
				(Command == LoadFile || Command == Run || Command == Input || Command == HotReload ? 2 : 1);
			const FCall Call(Env, Info, Required);
			auto& State = Session(Env, Call[0]);
			auto* Handle = State.Handle;
			if constexpr (Command == Cancel)
			{
				// The ABI allows this operation during a script callback.
				Require(vs_interop_session_request_cancel(Handle), "Request cancellation");
				return Undefined(Env);
			}
			else
			{
				const FSessionOperation Operation(State);
				vs_interop_run_result Out{};
				Out.struct_size = sizeof(Out);
				if constexpr (Command == LoadSource)
				{
					const auto Source = String(Env, Call[1]);
					const auto Label = String(Env, Call[2]);
					return Result(Env, Handle, vs_interop_session_load_source(Handle, View(Source), View(Label), &Out), Out, "Load source");
				}
				else if constexpr (Command == LoadFile)
				{
					return Result(Env, Handle, vs_interop_session_load_file(Handle, View(String(Env, Call[1])), &Out), Out, "Load file");
				}
				else if constexpr (Command == Run)
				{
					return Result(Env, Handle, vs_interop_session_run(Handle, RunMode(String(Env, Call[1])), &Out), Out, "Run script");
				}
				else if constexpr (Command == Reload)
				{
					return Result(Env, Handle, vs_interop_session_reload(Handle, &Out), Out, "Reload script");
				}
				else if constexpr (Command == IsLoaded)
				{
					return Boolean(Env, vs_interop_session_is_loaded(Handle) != 0);
				}
				else
				{
					if constexpr (Command == Input)
					{
						SessionStatus(Handle, vs_interop_session_set_input(Handle, View(String(Env, Call[1]))), "Set input");
					}
					if constexpr (Command == Clear)
					{
						SessionStatus(Handle, vs_interop_session_clear(Handle), "Clear session");
					}
					if constexpr (Command == HotReload)
					{
						SessionStatus(Handle, vs_interop_session_set_hot_reload_enabled(Handle, Bool(Env, Call[1])), "Set hot reload");
					}
					return Undefined(Env);
				}
			}
		}

		enum class ECall { Function, Method, Construct, GetField, SetField, GetGlobal, SetGlobal };
		template<ECall Command>
		napi_value CallValue(napi_env Env, napi_callback_info Info)
		{
			constexpr bool Receiver = Command == ECall::Method || Command == ECall::GetField || Command == ECall::SetField;
			constexpr bool Write = Command == ECall::SetField || Command == ECall::SetGlobal;
			constexpr bool HasArgs = Command == ECall::Function || Command == ECall::Method || Command == ECall::Construct;
			constexpr size_t NameIndex = Receiver ? 2 : 1;
			const FCall Call(Env, Info, NameIndex + 1 + (Write || HasArgs));
			auto& State = Session(Env, Call[0]);
			const FSessionOperation Operation(State);
			auto* Handle = State.Handle;
			const auto Name = String(Env, Call[NameIndex]);
			const auto Object = Receiver ? Value(Env, Call[1]) : FValue{};
			auto Out = Write ? Box(Env, Call[NameIndex + 1]) : NewValue();
			vs_interop_run_result RunResult{};
			RunResult.struct_size = sizeof(RunResult);
			vs_interop_status Status{};
			if constexpr (HasArgs)
			{
				const FArguments Args(Env, Call[NameIndex + 1]);
				if constexpr (Command == ECall::Function)
				{
					Status = vs_interop_session_call_function(Handle, View(Name), Args.Data(), Args.Size(), Out.get(), &RunResult);
				}
				if constexpr (Command == ECall::Method)
				{
					Status = vs_interop_session_call_method(Handle, Object.get(), View(Name), Args.Data(), Args.Size(), Out.get(), &RunResult);
				}
				if constexpr (Command == ECall::Construct)
				{
					Status = vs_interop_session_construct_object(Handle, View(Name), Args.Data(), Args.Size(), Out.get(), &RunResult);
				}
			}
			if constexpr (Command == ECall::GetField)
			{
				Status = vs_interop_session_get_field(Handle, Object.get(), View(Name), Out.get(), &RunResult);
			}
			if constexpr (Command == ECall::SetField)
			{
				Status = vs_interop_session_set_field(Handle, Object.get(), View(Name), Out.get(), &RunResult);
			}
			if constexpr (Command == ECall::GetGlobal)
			{
				Status = vs_interop_session_get_global(Handle, View(Name), Out.get(), &RunResult);
			}
			if constexpr (Command == ECall::SetGlobal)
			{
				Status = vs_interop_session_set_global(Handle, View(Name), Out.get(), &RunResult);
			}
			CheckValueCallResult(Handle, Status, RunResult, "Access script value");
			return Write ? Undefined(Env) : WrapValue(Env, std::move(Out));
		}

		template<bool Jit>
		napi_value SetBackend(napi_env Env, napi_callback_info Info)
		{
			const FCall Call(Env, Info, 2);
			auto& State = Session(Env, Call[0]);
			const FSessionOperation Operation(State);
			const auto Name = String(Env, Call[1]);
			if (Name.find('\0') != std::string::npos)
			{
				throw FStatusError(VS_INTEROP_STATUS_INVALID_ARGUMENT, "Backend selection contains a null character");
			}
			if constexpr (Jit)
			{
				SessionStatus(State.Handle, vs_interop_session_set_jit_backend(State.Handle, View(Name)), "Select JIT backend", true);
			}
			else
			{
				SessionStatus(State.Handle, vs_interop_session_set_vm_backend(State.Handle, View(Name)), "Select VM backend", true);
			}
			return Undefined(Env);
		}

		template<bool Jit>
		napi_value BackendInfo(napi_env Env, napi_callback_info Info)
		{
			const FCall Call(Env, Info, 1);
			auto& State = Session(Env, Call[0]);
			const FSessionOperation Operation(State);
			auto Out = Object(Env);
			if constexpr (Jit)
			{
				vs_interop_jit_backend_info Data{};
				Data.struct_size = sizeof(Data);
				SessionStatus(State.Handle, vs_interop_session_get_jit_backend_info(State.Handle, &Data), "Read JIT backend");
				Put(Env, Out, "id", Text(Env, Data.id));
				Put(Env, Out, "target", Text(Env, Data.target));
				Put(Env, Out, "capabilities", Unsigned(Env, Data.capabilities));
				Put(Env, Out, "nativeCode", Boolean(Env, Data.native_code != 0));
			}
			else
			{
				vs_interop_vm_backend_info Data{};
				Data.struct_size = sizeof(Data);
				SessionStatus(State.Handle, vs_interop_session_get_vm_backend_info(State.Handle, &Data), "Read VM backend");
				Put(Env, Out, "id", Text(Env, Data.id));
				Put(Env, Out, "version", Text(Env, Data.version));
				Put(Env, Out, "target", Text(Env, Data.target));
				Put(Env, Out, "libraryPath", Text(Env, Data.library_path));
				Put(Env, Out, "capabilities", Unsigned(Env, Data.capabilities));
				Put(Env, Out, "selected", Boolean(Env, (Data.flags & VS_INTEROP_VM_SELECTED) != 0));
				Put(Env, Out, "frozen", Boolean(Env, (Data.flags & VS_INTEROP_VM_FROZEN) != 0));
			}
			return Out;
		}

		napi_value ReloadStatus(napi_env Env, napi_callback_info Info)
		{
			const FCall Call(Env, Info, 1);
			auto& State = Session(Env, Call[0]);
			const FSessionOperation Operation(State);
			vs_interop_reload_status Data{};
			Data.struct_size = sizeof(Data);
			SessionStatus(State.Handle, vs_interop_session_get_reload_status(State.Handle, &Data), "Read reload status");
			auto Out = Object(Env);
			Put(Env, Out, "state", Number(Env, Data.state));
			Put(Env, Out, "operationId", Unsigned(Env, Data.operation_id));
			Put(Env, Out, "previousGeneration", Unsigned(Env, Data.previous_generation));
			Put(Env, Out, "candidateGeneration", Unsigned(Env, Data.candidate_generation));
			Put(Env, Out, "currentGeneration", Unsigned(Env, Data.current_generation));
			Put(Env, Out, "committedGeneration", Unsigned(Env, Data.committed_generation));
			return Out;
		}

		napi_value JitStats(napi_env Env, napi_callback_info Info)
		{
			const FCall Call(Env, Info, 1);
			auto& State = Session(Env, Call[0]);
			const FSessionOperation Operation(State);
			vs_interop_jit_stats Stats{};
			Stats.struct_size = sizeof(Stats);
			SessionStatus(State.Handle, vs_interop_session_get_last_jit_stats(State.Handle, &Stats), "Read JIT statistics");
			auto Out = Object(Env);
#define VS_JS_STAT(Field) Put(Env, Out, #Field, Unsigned(Env, Stats.Field))
			VS_JS_STAT(compile_attempts);
			VS_JS_STAT(cache_hits);
			VS_JS_STAT(compiled_entries);
			VS_JS_STAT(native_leaf_entries);
			VS_JS_STAT(native_cfg_entries);
			VS_JS_STAT(bridge_trampoline_entries);
			VS_JS_STAT(linear_trampoline_entries);
			VS_JS_STAT(vm_trampoline_entries);
			VS_JS_STAT(unsupported_entries);
			VS_JS_STAT(dispatch_attempts);
			VS_JS_STAT(dispatches);
			VS_JS_STAT(fallbacks);
			VS_JS_STAT(failures);
			VS_JS_STAT(cache_invalidations);
			VS_JS_STAT(hotness_deferrals);
			VS_JS_STAT(hot_functions);
			VS_JS_STAT(compile_budget_skips);
			VS_JS_STAT(cache_capacity_skips);
			VS_JS_STAT(eager_compile_skips);
			VS_JS_STAT(array_fast_path_pushes);
			VS_JS_STAT(array_fast_path_gets);
			VS_JS_STAT(array_fast_path_sets);
			VS_JS_STAT(scalar_map_fast_path_gets);
			VS_JS_STAT(scalar_map_fast_path_sets);
			VS_JS_STAT(scalar_method_fast_path_i32);
			VS_JS_STAT(scalar_method_fast_path_u32);
			VS_JS_STAT(scalar_method_fast_path_f64);
			VS_JS_STAT(scalar_function_fast_path_i32);
			VS_JS_STAT(scalar_function_fast_path_u32);
			VS_JS_STAT(scalar_function_fast_path_f64);
			VS_JS_STAT(scalar_native_fast_path_calls);
			VS_JS_STAT(inlined_call_sites);
			VS_JS_STAT(linear_frame_reuses);
			VS_JS_STAT(linear_scratch_reuses);
			VS_JS_STAT(linear_scratch_allocations);
			VS_JS_STAT(linear_argument_scratch_leases);
			VS_JS_STAT(linear_argument_scratch_reuses);
			VS_JS_STAT(scalar_method_fast_path_mixed);
			VS_JS_STAT(scalar_function_fast_path_mixed);
			VS_JS_STAT(direct_native_calls);
			VS_JS_STAT(cost_model_vm_fallbacks);
			VS_JS_STAT(native_typed_loop_executions);
			VS_JS_STAT(controlled_native_executions);
			VS_JS_STAT(aot_executions);
			VS_JS_STAT(native_leaf_executions);
			VS_JS_STAT(native_cfg_executions);
			VS_JS_STAT(bridge_executions);
			VS_JS_STAT(linear_executions);
			VS_JS_STAT(vm_trampoline_executions);
#undef VS_JS_STAT
			return Out;
		}

		napi_value GetDiagnostics(napi_env Env, napi_callback_info Info)
		{
			const FCall Call(Env, Info, 1);
			auto& State = Session(Env, Call[0]);
			const FSessionOperation Operation(State);
			return Diagnostics(Env, State.Handle);
		}

		napi_value DrainOutput(napi_env Env, napi_callback_info Info)
		{
			const FCall Call(Env, Info, 1);
			auto& State = Session(Env, Call[0]);
			std::vector<std::string> Lines;
			{
				std::lock_guard Lock(State.OutputMutex);
				if (State.OutputLost)
				{
					State.OutputLost = false;
					throw FStatusError(VS_INTEROP_STATUS_OUT_OF_MEMORY, "One or more output lines were lost");
				}
				Lines.swap(State.Output);
			}
			auto Out = Array(Env, Lines.size());
			for (uint32_t Index = 0; Index < Lines.size(); ++Index)
			{
				Put(Env, Out, Index, Text(Env, Lines[Index]));
			}
			return Out;
		}

		template<bool Reflection>
		napi_value ExportJson(napi_env Env, napi_callback_info Info)
		{
			const FCall Call(Env, Info, 1);
			auto& State = Session(Env, Call[0]);
			const FSessionOperation Operation(State);
			vs_interop_buffer* Raw{};
			const auto Status = Reflection ? vs_interop_session_export_reflection_json(State.Handle, &Raw) :
				vs_interop_session_export_bindings_json(State.Handle, &Raw);
			const FBuffer Buffer(Raw, vs_interop_buffer_destroy);
			SessionStatus(State.Handle, Status, "Export metadata");
			return BufferText(Env, Buffer.get());
		}

		template<bool Reloading>
		napi_value LoadPackage(napi_env Env, napi_callback_info Info)
		{
			const FCall Call(Env, Info, 3);
			auto& State = Session(Env, Call[0]);
			const FSessionOperation Operation(State);
			bool IsBuffer = false;
			Check(Env, napi_is_buffer(Env, Call[1], &IsBuffer));
			if (!IsBuffer)
			{
				throw std::invalid_argument("Expected a Node.js Buffer");
			}
			void* Data{};
			size_t Size{};
			Check(Env, napi_get_buffer_info(Env, Call[1], &Data, &Size));
			const auto Name = String(Env, Call[2]);
			vs_interop_package* RawPackage{};
			vs_interop_buffer* RawError{};
			const auto ReadStatus = vs_interop_package_read(
				{static_cast<const uint8_t*>(Data), Size}, &RawPackage, &RawError);
			const FBuffer Error(RawError, vs_interop_buffer_destroy);
			const FPackage Package(RawPackage, vs_interop_package_destroy);
			if (ReadStatus != VS_INTEROP_STATUS_OK && Error)
			{
				const auto Bytes = vs_interop_buffer_view(Error.get());
				throw FStatusError(ReadStatus, Copy({reinterpret_cast<const char*>(Bytes.data), Bytes.size}));
			}
			Require(ReadStatus, "Read package");
			vs_interop_run_result Out{};
			Out.struct_size = sizeof(Out);
			const auto Status = Reloading ? vs_interop_session_reload_package(State.Handle, Package.get(), View(Name), &Out) :
				vs_interop_session_load_package(State.Handle, Package.get(), View(Name), &Out);
			return Result(Env, State.Handle, Status, Out, "Load package");
		}

		napi_value BuildPackage(napi_env Env, napi_callback_info Info)
		{
			const FCall Call(Env, Info, 6);
			auto& State = Session(Env, Call[0]);
			const FSessionOperation Operation(State);
			const auto Path = String(Env, Call[1]);
			const auto Kind = String(Env, Call[2]);
			const auto Name = String(Env, Call[3]);
			vs_interop_package_build_options Options{};
			Options.struct_size = sizeof(Options);
			if (Kind == "application")
			{
				Options.kind = VS_INTEROP_PACKAGE_APPLICATION;
			}
			else if (Kind == "library")
			{
				Options.kind = VS_INTEROP_PACKAGE_LIBRARY;
			}
			else
			{
				throw std::invalid_argument("Expected application or library");
			}
			Options.package_name = View(Name);
			Options.package_version = UInt(Env, Call[4]);
			Options.strip_debug_info = Bool(Env, Call[5]);
			vs_interop_buffer* Raw{};
			vs_interop_run_result Out{};
			Out.struct_size = sizeof(Out);
			const auto Status = vs_interop_session_build_package_file(State.Handle, View(Path), &Options, &Raw, &Out);
			const FBuffer Buffer(Raw, vs_interop_buffer_destroy);
			auto Outcome = Result(Env, State.Handle, Status, Out, "Build package");
			if (Out.success && Buffer)
			{
				const auto Bytes = vs_interop_buffer_view(Buffer.get());
				napi_value Copy{};
				Check(Env, napi_create_buffer_copy(Env, static_cast<size_t>(Bytes.size), Bytes.data, nullptr, &Copy));
				Put(Env, Outcome, "bytes", Copy);
			}
			return Outcome;
		}

		napi_value BoxVariant(napi_env Env, napi_callback_info Info)
		{
			const FCall Call(Env, Info, 3);
			auto& State = Session(Env, Call[0]);
			const FSessionOperation Operation(State);
			auto Out = NewValue();
			if (Type(Env, Call[1]) == napi_undefined)
			{
				Require(vs_interop_value_set_variant_empty(Out.get()), "Create empty variant");
			}
			else
			{
				const auto TypeName = String(Env, Call[1]);
				const auto Payload = Box(Env, Call[2]);
				SessionStatus(State.Handle, vs_interop_value_set_variant(State.Handle, Out.get(), View(TypeName), Payload.get()), "Box variant");
			}
			return WrapValue(Env, std::move(Out));
		}

		void VS_INTEROP_CALL OutputLine(vs_interop_string_view Line, void* UserData) noexcept
		{
			auto& State = *static_cast<FSession*>(UserData);
			try
			{
				std::lock_guard Lock(State.OutputMutex);
				try
				{
					State.Output.push_back(Copy(Line));
				}
				catch (...)
				{
					State.OutputLost = true;
				}
			}
			catch (...)
			{}
		}
	}

	FSession::FSession(napi_env Env) : Env(Env)
	{
		vs_interop_session_options Options{};
		Options.struct_size = sizeof(Options);
		Options.print_callback = OutputLine;
		Options.user_data = this;
		Require(vs_interop_session_create(&Options, &Handle), "Create session");
	}

	FSession::~FSession()
	{
		Finalizing = true;
		if (Handle)
		{
			vs_interop_session_destroy(Handle);
		}
	}

	void FSession::Close()
	{
		if (!Handle)
		{
			return;
		}
		const FSessionOperation Operation(*this);
		Require(vs_interop_session_destroy(Handle), "Close session");
		Handle = nullptr;
		Bindings.clear();
	}

	FSession& Session(napi_env Env, napi_value Object, bool AllowClosed)
	{
		bool Matches = false;
		if (Type(Env, Object) == napi_object)
		{
			Check(Env, napi_check_object_type_tag(Env, Object, &SessionTag, &Matches));
		}
		if (!Matches)
		{
			throw std::invalid_argument("Expected a VeroScript Session");
		}
		void* Data{};
		Check(Env, napi_unwrap(Env, Object, &Data));
		auto& State = *static_cast<FSession*>(Data);
		if (!State.Handle && !AllowClosed)
		{
			throw FStatusError(VS_INTEROP_STATUS_EXPIRED, "The VeroScript session is closed");
		}
		return State;
	}

	FSessionOperation::FSessionOperation(FSession& State) : State(State)
	{
		if (State.Busy)
		{
			throw FStatusError(VS_INTEROP_STATUS_BUSY, "The VeroScript session is executing a call");
		}
		State.Busy = true;
	}

	FSessionOperation::~FSessionOperation()
	{
		State.Busy = false;
	}

	void SessionStatus(vs_interop_session* Session, vs_interop_status Status, const char* Operation,
		bool HasDetailedInvalidArgument)
	{
		if (Status == VS_INTEROP_STATUS_OK)
		{
			return;
		}
		if (Status == VS_INTEROP_STATUS_ENGINE_ERROR || Status == VS_INTEROP_STATUS_CALLBACK_ERROR ||
			(HasDetailedInvalidArgument && Status == VS_INTEROP_STATUS_INVALID_ARGUMENT))
		{
			uint64_t Required = 0;
			vs_interop_session_copy_last_error(Session, nullptr, 0, &Required);
			if (Required > 1 && Required <= std::numeric_limits<size_t>::max())
			{
				std::string Message(static_cast<size_t>(Required), '\0');
				if (vs_interop_session_copy_last_error(Session, Message.data(), Required, &Required) == VS_INTEROP_STATUS_OK &&
					Required > 1)
				{
					Message.resize(static_cast<size_t>(Required - 1));
					throw FStatusError(Status, std::move(Message));
				}
			}
		}
		Require(Status, Operation);
	}

	napi_value Diagnostics(napi_env Env, vs_interop_session* Session)
	{
		const auto Count = vs_interop_session_diagnostic_count(Session);
		if (Count > UINT32_MAX)
		{
			throw std::range_error("Too many diagnostics");
		}
		auto Out = Array(Env, static_cast<size_t>(Count));
		for (uint32_t Index = 0; Index < Count; ++Index)
		{
			vs_interop_diagnostic Diagnostic{};
			Diagnostic.struct_size = sizeof(Diagnostic);
			Require(vs_interop_session_get_diagnostic(Session, Index, &Diagnostic), "Read diagnostic");
			uint32_t Severity{};
			Require(vs_interop_session_get_diagnostic_severity(Session, Index, &Severity), "Read diagnostic severity");
			auto Item = Object(Env);
			Put(Env, Item, "message", Text(Env, Diagnostic.message));
			Put(Env, Item, "messageId", Text(Env, Diagnostic.message_id));
			Put(Env, Item, "fileLabel", Text(Env, Diagnostic.file_label));
			Put(Env, Item, "line", Number(Env, Diagnostic.line));
			Put(Env, Item, "column", Number(Env, Diagnostic.column));
			Put(Env, Item, "severity", Number(Env, Severity));
			uint64_t ArgumentCount{};
			Require(vs_interop_session_diagnostic_argument_count(Session, Index, &ArgumentCount), "Read diagnostic arguments");
			auto Arguments = Array(Env, static_cast<size_t>(ArgumentCount));
			for (uint32_t ArgumentIndex = 0; ArgumentIndex < ArgumentCount; ++ArgumentIndex)
			{
				vs_interop_string_view Argument{};
				Require(vs_interop_session_get_diagnostic_argument(Session, Index, ArgumentIndex, &Argument), "Read diagnostic argument");
				Put(Env, Arguments, ArgumentIndex, Text(Env, Argument));
			}
			Put(Env, Item, "arguments", Arguments);
			vs_interop_buffer* Raw{};
			const auto FormatStatus = vs_interop_session_format_diagnostic(Session, Index, &Raw);
			const FBuffer Formatted(Raw, vs_interop_buffer_destroy);
			Require(FormatStatus, "Format diagnostic");
			Put(Env, Item, "formattedMessage", BufferText(Env, Formatted.get()));
			Put(Env, Out, Index, Item);
		}
		return Out;
	}

	napi_value Result(napi_env Env, vs_interop_session* Session, vs_interop_status Status,
		const vs_interop_run_result& Data, const char* Operation)
	{
		if (Status != VS_INTEROP_STATUS_ENGINE_ERROR)
		{
			SessionStatus(Session, Status, Operation);
		}
		auto Out = Object(Env);
		Put(Env, Out, "success", Boolean(Env, Data.success != 0));
		Put(Env, Out, "exitRequested", Boolean(Env, Data.exit_requested != 0));
		Put(Env, Out, "exitCode", Number(Env, Data.exit_code));
		Put(Env, Out, "diagnostics", Diagnostics(Env, Session));
		return Out;
	}

	void CheckValueCallResult(vs_interop_session* Session, vs_interop_status Status,
		const vs_interop_run_result& Data, const char* Operation)
	{
		SessionStatus(Session, Status, Operation);
		if (Data.exit_requested)
		{
			throw FStatusError(VS_INTEROP_STATUS_ENGINE_ERROR,
					"Script requested exit with code " + std::to_string(Data.exit_code));
		}
	}

	void AddSession(napi_env Env, napi_value Exports)
	{
		const napi_property_descriptor Functions[]{
			VS_JS_FUNCTION("sessionCreate", Create), VS_JS_FUNCTION("sessionClose", Close),
			VS_JS_FUNCTION("sessionConfigure", Configure),
			VS_JS_FUNCTION("sessionLoadSource", Operate<LoadSource>), VS_JS_FUNCTION("sessionLoadFile", Operate<LoadFile>),
			VS_JS_FUNCTION("sessionRun", Operate<Run>), VS_JS_FUNCTION("sessionReload", Operate<Reload>),
			VS_JS_FUNCTION("sessionClear", Operate<Clear>), VS_JS_FUNCTION("sessionCancel", Operate<Cancel>),
			VS_JS_FUNCTION("sessionIsLoaded", Operate<IsLoaded>), VS_JS_FUNCTION("sessionSetInput", Operate<Input>),
			VS_JS_FUNCTION("sessionSetHotReload", Operate<HotReload>), VS_JS_FUNCTION("sessionReloadStatus", ReloadStatus),
			VS_JS_FUNCTION("sessionCall", CallValue<ECall::Function>), VS_JS_FUNCTION("sessionCallMethod", CallValue<ECall::Method>),
			VS_JS_FUNCTION("sessionConstruct", CallValue<ECall::Construct>), VS_JS_FUNCTION("sessionGetField", CallValue<ECall::GetField>),
			VS_JS_FUNCTION("sessionSetField", CallValue<ECall::SetField>), VS_JS_FUNCTION("sessionGetGlobal", CallValue<ECall::GetGlobal>),
			VS_JS_FUNCTION("sessionSetGlobal", CallValue<ECall::SetGlobal>),
			VS_JS_FUNCTION("sessionSetVm", SetBackend<false>), VS_JS_FUNCTION("sessionSetJit", SetBackend<true>),
			VS_JS_FUNCTION("sessionVmInfo", BackendInfo<false>), VS_JS_FUNCTION("sessionJitInfo", BackendInfo<true>),
			VS_JS_FUNCTION("sessionJitStats", JitStats), VS_JS_FUNCTION("sessionDiagnostics", GetDiagnostics),
			VS_JS_FUNCTION("sessionDrainOutput", DrainOutput), VS_JS_FUNCTION("sessionReflection", ExportJson<true>),
			VS_JS_FUNCTION("sessionBindings", ExportJson<false>), VS_JS_FUNCTION("sessionLoadPackage", LoadPackage<false>),
			VS_JS_FUNCTION("sessionReloadPackage", LoadPackage<true>), VS_JS_FUNCTION("sessionBuildPackage", BuildPackage),
			VS_JS_FUNCTION("sessionVariant", BoxVariant)
		};
		Check(Env, napi_define_properties(Env, Exports, sizeof(Functions) / sizeof(*Functions), Functions));
	}
}
