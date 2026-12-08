// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "LuaInternal.h"

#include <filesystem>

namespace VeroScript::Lua::Detail
{
	namespace
	{
		void VS_INTEROP_CALL CaptureLine(vs_interop_string_view Line, void* UserData) noexcept
		{
			auto& Session = *static_cast<FSession*>(UserData);
			try
			{
				const std::lock_guard<std::mutex> Lock(Session.OutputMutex);
				constexpr size_t MaxBufferedOutput = 1024 * 1024;
				const size_t Remaining = MaxBufferedOutput - Session.Output.size();
				if (!Session.OutputTruncated && Line.size < Remaining)
				{
					if (Line.size)
					{
						Session.Output.append(Line.data, static_cast<size_t>(Line.size));
					}
					Session.Output.push_back('\n');
				}
				else
				{
					Session.OutputTruncated = true;
				}
			}
			catch (...)
			{
				// Interop callbacks cannot unwind into the runtime.
			}
		}

		uint64_t ReadUnsigned(lua_State* L, int Table, const char* Name, uint64_t Default = 0)
		{
			const auto Value = Field(L, Table, Name) == LUA_TNIL ? Default : Unsigned(L, -1);
			lua_pop(L, 1);
			return Value;
		}

		bool ReadBoolean(lua_State* L, int Table, const char* Name, bool Default = false)
		{
			const bool Value = Field(L, Table, Name) == LUA_TNIL ? Default : Boolean(L, -1);
			lua_pop(L, 1);
			return Value;
		}

		vs_interop_string_view ReadString(FOperation& Op, int Table, const char* Name)
		{
			lua_State* L = Op.Lua;
			Field(L, Table, Name);
			const auto Value = Persist(Op, OptionalString(L, -1));
			lua_pop(L, 1);
			return Value;
		}

		vs_interop_string_list ReadList(FOperation& Op, int Table, const char* Name,
			vs_interop_string_list Default = {})
		{
			lua_State* L = Op.Lua;
			if (Field(L, Table, Name) == LUA_TNIL)
			{
				lua_pop(L, 1);
				return Default;
			}
			const auto Length = ListLength(L, -1);
			auto& Items = Op.Lists.emplace_back();
			Items.reserve(Length);
			for (size_t I = 0; I < Length; ++I)
			{
				lua_rawgeti(L, -1, static_cast<lua_Integer>(I + 1));
				Items.push_back(Persist(Op, String(L, -1)));
				lua_pop(L, 1);
			}
			lua_pop(L, 1);
			return { Items.data(), Items.size() };
		}

		void Configure(FOperation& Op, FSession& Session, int Options)
		{
			lua_State* L = Op.Lua;
			luaL_checktype(L, Options, LUA_TTABLE);
			vs_interop_config Config{};
			Config.struct_size = sizeof(Config);
			if (const auto Backend = ReadString(Op, Options, "backend"); Backend.size)
			{
				std::string_view Name(Backend.data, static_cast<size_t>(Backend.size));
				if (Name == "vm")
				{
					Config.execution_backend = VS_INTEROP_BACKEND_VM;
				}
				else if (Name == "mixed")
				{
					Config.execution_backend = VS_INTEROP_BACKEND_MIXED;
				}
				else if (Name == "jit")
				{
					Config.execution_backend = VS_INTEROP_BACKEND_JIT;
				}
				else
				{
					luaL_argerror(L, Options, "backend must be vm, mixed or jit");
				}
			}
			Config.import_paths = ReadList(Op, Options, "import_paths");
			Config.implicit_import_paths = ReadList(Op, Options, "implicit_import_paths");
			const vs_interop_string_view BundledStdlib = { Session.DefaultStdlib.data(), Session.DefaultStdlib.size() };
			Config.stdlib_search_paths = ReadList(Op, Options, "stdlib_search_paths",
				BundledStdlib.size ? vs_interop_string_list{ &BundledStdlib, 1 } : vs_interop_string_list{});
			Config.defines = ReadList(Op, Options, "defines");
			Config.script_args = ReadList(Op, Options, "script_args");
			if (Field(L, Options, "source_overlays") != LUA_TNIL)
			{
				luaL_checktype(L, -1, LUA_TTABLE);
				lua_pushnil(L);
				while (lua_next(L, -2))
				{
					Op.Overlays.push_back({ Persist(Op, String(L, -2)), Persist(Op, String(L, -1)) });
					lua_pop(L, 1);
				}
			}
			lua_pop(L, 1);
			Config.source_overlays = Op.Overlays.data();
			Config.source_overlay_count = Op.Overlays.size();
			Config.bytecode_cache_directory = ReadString(Op, Options, "bytecode_cache_directory");
			Config.use_bytecode_cache = ReadBoolean(L, Options, "use_bytecode_cache");
			Config.allow_circular_imports = ReadBoolean(L, Options, "allow_circular_imports");
			Config.allow_project_wide_access = ReadBoolean(L, Options, "allow_project_wide_access");
			Config.max_call_depth = ReadUnsigned(L, Options, "max_call_depth");
			Config.max_instructions = ReadUnsigned(L, Options, "max_instructions");
			Config.timeout_milliseconds = ReadUnsigned(L, Options, "timeout_milliseconds");
			Config.enable_execution_control = ReadBoolean(L, Options, "enable_execution_control");
			if (Field(L, Options, "allowed_script_capabilities") != LUA_TNIL)
			{
				const auto Mask = Unsigned(L, -1);
				if (Mask > UINT32_MAX)
				{
					luaL_argerror(L, Options, "invalid script capability mask");
				}
				Config.allowed_script_capabilities = static_cast<uint32_t>(Mask);
				Config.capability_policy_enabled = 1;
			}
			lua_pop(L, 1);
			Check(Op, vs_interop_session_apply_config(Session.Native, &Config), &Session);
		}

		int NewSession(FOperation& Op)
		{
			lua_State* L = Op.Lua;
			const auto BundledStdlib = OptionalString(L, 2);
			bool HasConfig = !lua_isnoneornil(L, 1);
			if (HasConfig)
			{
				luaL_checktype(L, 1, LUA_TTABLE);
			}
			else if (BundledStdlib.size)
			{
				lua_newtable(L);
				lua_replace(L, 1);
				HasConfig = true;
			}
			auto** Userdata = NewUserdata<FSession*>(L, SessionType, 2);
			lua_newtable(L);
			lua_setiuservalue(L, -2, 1);
			*Userdata = new FSession;
			auto& Session = **Userdata;
			if (BundledStdlib.size)
			{
				// package.searchpath uses the Lua host's native filename encoding.
				// Interop configuration uses UTF-8 on every platform.
				const std::filesystem::path Directory(std::string_view(
					BundledStdlib.data, static_cast<size_t>(BundledStdlib.size)));
				const auto Bytes = std::filesystem::absolute(Directory).lexically_normal().u8string();
				Session.DefaultStdlib.assign(Bytes.begin(), Bytes.end());
			}
			vs_interop_session_options Options{};
			Options.struct_size = sizeof(Options);
			Options.print_callback = CaptureLine;
			Options.user_data = *Userdata;
			Check(Op, vs_interop_session_create(&Options, &Session.Native));
			if (HasConfig)
			{
				Configure(Op, Session, 1);
				const auto Vm = ReadString(Op, 1, "vm_backend");
				const auto Jit = ReadString(Op, 1, "jit_backend");
				if (Vm.data)
				{
					Check(Op, vs_interop_session_set_vm_backend(Session.Native, Vm), &Session);
				}
				if (Jit.data)
				{
					Check(Op, vs_interop_session_set_jit_backend(Session.Native, Jit), &Session);
				}
			}
			return 1;
		}

		int ApplyConfig(FOperation& Op)
		{
			Configure(Op, Activate(Op), 2);
			return 0;
		}

		int LoadSource(FOperation& Op)
		{
			auto& Session = Activate(Op);
			vs_interop_run_result Result{};
			Result.struct_size = sizeof(Result);
			const auto Source = String(Op.Lua, 2);
			auto Label = OptionalString(Op.Lua, 3);
			if (!Label.size)
			{
				Label = { "lua-input.vs", sizeof("lua-input.vs") - 1 };
			}
			Check(Op, vs_interop_session_load_source(Session.Native, Source, Label, &Result), &Session);
			PushResult(Op.Lua, Result);
			return 1;
		}

		int LoadFile(FOperation& Op)
		{
			auto& Session = Activate(Op);
			vs_interop_run_result Result{};
			Result.struct_size = sizeof(Result);
			Check(Op, vs_interop_session_load_file(Session.Native, String(Op.Lua, 2), &Result), &Session);
			PushResult(Op.Lua, Result);
			return 1;
		}

		int Run(FOperation& Op)
		{
			auto& Session = Activate(Op);
			const auto Mode = OptionalString(Op.Lua, 2);
			vs_interop_run_mode RunMode = VS_INTEROP_RUN_SCRIPT;
			if (Mode.size)
			{
				const std::string_view Name(Mode.data, static_cast<size_t>(Mode.size));
				if (Name == "eval")
				{
					RunMode = VS_INTEROP_RUN_EVAL;
				}
				else if (Name == "eval_once")
				{
					RunMode = VS_INTEROP_RUN_EVAL_ONCE;
				}
				else if (Name != "script")
				{
					return luaL_argerror(Op.Lua, 2, "mode must be script, eval or eval_once");
				}
			}
			vs_interop_run_result Result{};
			Result.struct_size = sizeof(Result);
			Check(Op, vs_interop_session_run(Session.Native, RunMode, &Result), &Session);
			PushResult(Op.Lua, Result);
			return 1;
		}

		int Call(FOperation& Op)
		{
			auto& Session = Activate(Op);
			const auto Name = String(Op.Lua, 2);
			ReadArguments(Op, 3);
			auto* Return = NewTemporary(Op);
			vs_interop_run_result Result{};
			Result.struct_size = sizeof(Result);
			CheckCallResult(Op, Session, vs_interop_session_call_function(Session.Native, Name,
				Op.Arguments.data(), Op.Arguments.size(), Return, &Result), Result);
			PushValue(Op, Return);
			return 1;
		}

		int CallMethod(FOperation& Op)
		{
			auto& Session = Activate(Op);
			const auto* Object = Pin<vs_interop_value>(Op, 2, ValueType);
			const auto Name = String(Op.Lua, 3);
			ReadArguments(Op, 4);
			auto* Return = NewTemporary(Op);
			vs_interop_run_result Result{};
			Result.struct_size = sizeof(Result);
			CheckCallResult(Op, Session, vs_interop_session_call_method(Session.Native, Object, Name,
				Op.Arguments.data(), Op.Arguments.size(), Return, &Result), Result);
			PushValue(Op, Return);
			return 1;
		}

		int Construct(FOperation& Op)
		{
			auto& Session = Activate(Op);
			const auto Name = String(Op.Lua, 2);
			ReadArguments(Op, 3);
			auto* Object = NewValue(Op);
			vs_interop_run_result Result{};
			Result.struct_size = sizeof(Result);
			CheckCallResult(Op, Session, vs_interop_session_construct_object(Session.Native, Name,
				Op.Arguments.data(), Op.Arguments.size(), Object, &Result), Result);
			return 1;
		}

		int GetField(FOperation& Op)
		{
			auto& Session = Activate(Op);
			const auto* Object = Pin<vs_interop_value>(Op, 2, ValueType);
			auto* Value = NewTemporary(Op);
			Check(Op, vs_interop_session_get_field(Session.Native, Object, String(Op.Lua, 3),
				Value, nullptr), &Session);
			PushValue(Op, Value);
			return 1;
		}

		int SetField(FOperation& Op)
		{
			auto& Session = Activate(Op);
			const auto* Object = Pin<vs_interop_value>(Op, 2, ValueType);
			Check(Op, vs_interop_session_set_field(Session.Native, Object, String(Op.Lua, 3),
				InputValue(Op, 4), nullptr), &Session);
			return 0;
		}

		int GetGlobal(FOperation& Op)
		{
			auto& Session = Activate(Op);
			auto* Value = NewTemporary(Op);
			Check(Op, vs_interop_session_get_global(Session.Native, String(Op.Lua, 2), Value, nullptr), &Session);
			PushValue(Op, Value);
			return 1;
		}

		int SetGlobal(FOperation& Op)
		{
			auto& Session = Activate(Op);
			Check(Op, vs_interop_session_set_global(Session.Native, String(Op.Lua, 2), InputValue(Op, 3),
				nullptr), &Session);
			return 0;
		}

		int Clear(FOperation& Op)
		{
			auto& Session = Activate(Op);
			Check(Op, vs_interop_session_clear(Session.Native), &Session);
			return 0;
		}

		int IsLoaded(FOperation& Op)
		{
			auto& Session = Activate(Op);
			lua_pushboolean(Op.Lua, vs_interop_session_is_loaded(Session.Native));
			return 1;
		}

		int SetInput(FOperation& Op)
		{
			auto& Session = Activate(Op);
			Check(Op, vs_interop_session_set_input(Session.Native, String(Op.Lua, 2)), &Session);
			return 0;
		}

		int TakeOutput(FOperation& Op)
		{
			auto& Session = Activate(Op);
			bool Truncated;
			{
				const std::lock_guard<std::mutex> Lock(Session.OutputMutex);
				Session.Output.swap(Op.Text);
				Truncated = Session.OutputTruncated;
				Session.OutputTruncated = false;
			}
			lua_pushlstring(Op.Lua, Op.Text.data(), Op.Text.size());
			lua_pushboolean(Op.Lua, Truncated);
			return 2;
		}

		int SetHotReload(FOperation& Op)
		{
			auto& Session = Activate(Op);
			Check(Op, vs_interop_session_set_hot_reload_enabled(Session.Native, Boolean(Op.Lua, 2)), &Session);
			return 0;
		}

		int Reload(FOperation& Op)
		{
			auto& Session = Activate(Op);
			vs_interop_run_result Result{};
			Result.struct_size = sizeof(Result);
			Check(Op, vs_interop_session_reload(Session.Native, &Result), &Session);
			PushResult(Op.Lua, Result);
			return 1;
		}

		int ReloadStatus(FOperation& Op)
		{
			auto& Session = Activate(Op);
			vs_interop_reload_status Status{};
			Status.struct_size = sizeof(Status);
			Check(Op, vs_interop_session_get_reload_status(Session.Native, &Status), &Session);
			lua_State* L = Op.Lua;
			lua_createtable(L, 0, 6);
			PushField(L, "state", Status.state);
			PushField(L, "operation_id", Status.operation_id);
			PushField(L, "previous_generation", Status.previous_generation);
			PushField(L, "candidate_generation", Status.candidate_generation);
			PushField(L, "current_generation", Status.current_generation);
			PushField(L, "committed_generation", Status.committed_generation);
			return 1;
		}

		int Diagnostics(FOperation& Op)
		{
			auto& Session = Activate(Op);
			lua_State* L = Op.Lua;
			const auto Count = vs_interop_session_diagnostic_count(Session.Native);
			lua_newtable(L);
			for (uint64_t I = 0; I < Count; ++I)
			{
				vs_interop_diagnostic Entry{};
				Entry.struct_size = sizeof(Entry);
				uint32_t Severity = 0;
				Check(Op, vs_interop_session_get_diagnostic(Session.Native, I, &Entry), &Session);
				Check(Op, vs_interop_session_get_diagnostic_severity(Session.Native, I, &Severity), &Session);
				lua_createtable(L, 0, 6);
				PushField(L, "message", Entry.message);
				PushField(L, "message_id", Entry.message_id);
				PushField(L, "file", Entry.file_label);
				PushField(L, "line", Entry.line);
				PushField(L, "column", Entry.column);
				PushField(L, "severity", Severity);
				lua_rawseti(L, -2, static_cast<lua_Integer>(I + 1));
			}
			return 1;
		}

		template<auto Export>
		int ExportJson(FOperation& Op)
		{
			auto& Session = Activate(Op);
			Check(Op, Export(Session.Native, &Op.Buffer), &Session);
			PushBytes(Op.Lua, vs_interop_buffer_view(Op.Buffer));
			return 1;
		}

		template<auto Select>
		int SelectBackend(FOperation& Op)
		{
			auto& Session = Activate(Op);
			Check(Op, Select(Session.Native, String(Op.Lua, 2)), &Session);
			return 0;
		}

		int VmInfo(FOperation& Op)
		{
			auto& Session = Activate(Op);
			vs_interop_vm_backend_info Info{};
			Info.struct_size = sizeof(Info);
			Check(Op, vs_interop_session_get_vm_backend_info(Session.Native, &Info), &Session);
			lua_State* L = Op.Lua;
			lua_createtable(L, 0, 6);
			PushField(L, "id", Info.id);
			PushField(L, "version", Info.version);
			PushField(L, "target", Info.target);
			PushField(L, "library_path", Info.library_path);
			PushField(L, "flags", Info.flags);
			PushField(L, "capabilities", Info.capabilities);
			return 1;
		}

		int JitInfo(FOperation& Op)
		{
			auto& Session = Activate(Op);
			vs_interop_jit_backend_info Info{};
			Info.struct_size = sizeof(Info);
			Check(Op, vs_interop_session_get_jit_backend_info(Session.Native, &Info), &Session);
			lua_State* L = Op.Lua;
			lua_createtable(L, 0, 5);
			PushField(L, "id", Info.id);
			PushField(L, "target", Info.target);
			PushField(L, "backend", Info.backend);
			PushField(L, "capabilities", Info.capabilities);
			lua_pushboolean(L, Info.native_code);
			lua_setfield(L, -2, "native_code");
			return 1;
		}

		int Cancel(FOperation& Op)
		{
			auto& Session = VeroScript::Lua::Detail::Session(Op.Lua);
			Check(Op, vs_interop_session_request_cancel(Session.Native), &Session);
			return 0;
		}

		int BoxVariant(FOperation& Op)
		{
			auto& Session = Activate(Op);
			const auto Name = String(Op.Lua, 2);
			auto* Input = InputValue(Op, 3);
			auto* Value = NewValue(Op);
			Check(Op, vs_interop_value_set_variant(Session.Native, Value, Name, Input), &Session);
			return 1;
		}
	}

	FSession& Session(lua_State* L, int Index)
	{
		auto* Session = CheckHandle<FSession>(L, Index, SessionType);
		if (!Session->Native)
		{
			luaL_argerror(L, Index, "closed session");
		}
		if (Session->Owner != std::this_thread::get_id())
		{
			luaL_error(L, "VeroScript Session requires its creator thread");
		}
		return *Session;
	}

	FSession& Activate(FOperation& Op, int Index)
	{
		lua_State* L = Op.Lua;
		auto& Host = Session(L, Index);
		if (Host.Active)
		{
			luaL_error(L, "VeroScript Session is active; use the native call context for nested calls");
		}
		Op.Session = &Host;
		lua_pushvalue(L, Index);
		Op.SessionRef = luaL_ref(L, LUA_REGISTRYINDEX);
		Host.Active = &Op;
		DrainHostInstances(L, Host, Index);
		return Host;
	}

	int SessionCollect(lua_State* L)
	{
		auto** Handle = CheckUserdata<FSession*>(L, 1, SessionType);
		auto* Host = *Handle;
		if (!Host || Host->Owner != std::this_thread::get_id() || Host->Active)
		{
			return 0;
		}
		if (!Host->Native || vs_interop_session_destroy(Host->Native) == VS_INTEROP_STATUS_OK)
		{
			delete Host;
			*Handle = nullptr;
		}
		return 0;
	}

	static int CloseSession(FOperation& Op)
	{
		lua_State* L = Op.Lua;
		auto** Handle = CheckUserdata<FSession*>(L, 1, SessionType);
		auto* Host = *Handle;
		if (!Host)
		{
			return 0;
		}
		Activate(Op);
		const auto Status = vs_interop_session_destroy(Host->Native);
		if (Status != VS_INTEROP_STATUS_OK)
		{
			return luaL_error(L, "VeroScript: %s (%d)", StatusName(Status), static_cast<int>(Status));
		}
		Host->Native = nullptr;
		*Handle = nullptr;
		Op.ClosedSession.reset(Host);
		lua_pushnil(L);
		lua_setiuservalue(L, 1, 1);
		lua_pushnil(L);
		lua_setiuservalue(L, 1, 2);
		return 0;
	}

	int SessionClose(lua_State* L)
	{
		return Protect<CloseSession>(L);
	}

	void PushField(lua_State* L, const char* Name, uint64_t Value)
	{
		PushInteger(L, Value);
		lua_setfield(L, -2, Name);
	}

	void PushField(lua_State* L, const char* Name, vs_interop_string_view Value)
	{
		PushString(L, Value);
		lua_setfield(L, -2, Name);
	}

	void PushResult(lua_State* L, const vs_interop_run_result& Result)
	{
		lua_createtable(L, 0, 4);
		lua_pushboolean(L, Result.success);
		lua_setfield(L, -2, "success");
		lua_pushboolean(L, Result.exit_requested);
		lua_setfield(L, -2, "exit_requested");
		lua_pushinteger(L, Result.exit_code);
		lua_setfield(L, -2, "exit_code");
		PushField(L, "diagnostic_count", Result.diagnostic_count);
	}

	const luaL_Reg SessionMethods[] = {
		{ "close", SessionClose }, { "configure", Protect<ApplyConfig> },
		{ "load_source", Protect<LoadSource> }, { "load_file", Protect<LoadFile> },
		{ "run", Protect<Run> }, { "loaded", Protect<IsLoaded> }, { "clear", Protect<Clear> },
		{ "call", Protect<Call> }, { "call_method", Protect<CallMethod> }, { "construct", Protect<Construct> },
		{ "get_global", Protect<GetGlobal> }, { "set_global", Protect<SetGlobal> },
		{ "get_field", Protect<GetField> }, { "set_field", Protect<SetField> },
		{ "set_input", Protect<SetInput> }, { "take_output", Protect<TakeOutput> },
		{ "set_hot_reload", Protect<SetHotReload> }, { "reload", Protect<Reload> },
		{ "reload_status", Protect<ReloadStatus> },
		{ "diagnostics", Protect<Diagnostics> },
		{ "bindings_json", Protect<ExportJson<vs_interop_session_export_bindings_json>> },
		{ "reflection_json", Protect<ExportJson<vs_interop_session_export_reflection_json>> },
		{ "set_vm_backend", Protect<SelectBackend<vs_interop_session_set_vm_backend>> },
		{ "set_jit_backend", Protect<SelectBackend<vs_interop_session_set_jit_backend>> },
		{ "vm_info", Protect<VmInfo> }, { "jit_info", Protect<JitInfo> },
		{ "cancel", Protect<Cancel> }, { "variant", Protect<BoxVariant> },
		{ "register_function", Protect<RegisterFunction> },
		{ "register_class", Protect<RegisterClass> },
		{ "retain_callable", Protect<RetainCallable> },
		{ "load_package", Protect<LoadPackage> }, { "reload_package", Protect<ReloadPackage> },
		{ "build_package", Protect<BuildPackage> },
		{ "load_application", Protect<LoadApplication> },
		{ nullptr, nullptr },
	};

	const luaL_Reg SessionFunctions[] = {
		{ "new", Protect<NewSession> }, { "read_package", Protect<ReadPackage> },
		{ "application_services", Protect<OpenApplicationServices> },
		{ "read_application", Protect<ReadApplication> }, { nullptr, nullptr },
	};
}
