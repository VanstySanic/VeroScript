// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "LuaInternal.h"

namespace VeroScript::Lua::Detail
{
	namespace
	{
		template<class T>
		void ReadLimit(lua_State* L, const char* Name, T& Output)
		{
			if (Field(L, 2, Name) != LUA_TNIL)
			{
				const auto Value = Unsigned(L, -1);
				if constexpr (sizeof(T) < sizeof(Value))
				{
					if (Value > static_cast<uint64_t>(static_cast<T>(-1)))
					{
						luaL_error(L, "limit %s is out of range", Name);
					}
				}
				Output = static_cast<T>(Value);
			}
			lua_pop(L, 1);
		}

		int JitStats(FOperation& Op)
		{
			auto& Host = Activate(Op);
			vs_interop_jit_stats Stats{};
			Stats.struct_size = sizeof(Stats);
			Check(Op, vs_interop_session_get_last_jit_stats(Host.Native, &Stats), &Host);
			lua_State* L = Op.Lua;
			lua_newtable(L);
#define VS_LUA_JIT_FIELD(Name) PushField(L, #Name, Stats.Name)
			VS_LUA_JIT_FIELD(compile_attempts);
			VS_LUA_JIT_FIELD(cache_hits);
			VS_LUA_JIT_FIELD(compiled_entries);
			VS_LUA_JIT_FIELD(native_leaf_entries);
			VS_LUA_JIT_FIELD(native_cfg_entries);
			VS_LUA_JIT_FIELD(bridge_trampoline_entries);
			VS_LUA_JIT_FIELD(linear_trampoline_entries);
			VS_LUA_JIT_FIELD(vm_trampoline_entries);
			VS_LUA_JIT_FIELD(unsupported_entries);
			VS_LUA_JIT_FIELD(dispatch_attempts);
			VS_LUA_JIT_FIELD(dispatches);
			VS_LUA_JIT_FIELD(fallbacks);
			VS_LUA_JIT_FIELD(failures);
			VS_LUA_JIT_FIELD(cache_invalidations);
			VS_LUA_JIT_FIELD(hotness_deferrals);
			VS_LUA_JIT_FIELD(hot_functions);
			VS_LUA_JIT_FIELD(compile_budget_skips);
			VS_LUA_JIT_FIELD(cache_capacity_skips);
			VS_LUA_JIT_FIELD(eager_compile_skips);
			VS_LUA_JIT_FIELD(array_fast_path_pushes);
			VS_LUA_JIT_FIELD(array_fast_path_gets);
			VS_LUA_JIT_FIELD(array_fast_path_sets);
			VS_LUA_JIT_FIELD(scalar_map_fast_path_gets);
			VS_LUA_JIT_FIELD(scalar_map_fast_path_sets);
			VS_LUA_JIT_FIELD(scalar_method_fast_path_i32);
			VS_LUA_JIT_FIELD(scalar_method_fast_path_u32);
			VS_LUA_JIT_FIELD(scalar_method_fast_path_f64);
			VS_LUA_JIT_FIELD(scalar_function_fast_path_i32);
			VS_LUA_JIT_FIELD(scalar_function_fast_path_u32);
			VS_LUA_JIT_FIELD(scalar_function_fast_path_f64);
			VS_LUA_JIT_FIELD(scalar_native_fast_path_calls);
			VS_LUA_JIT_FIELD(inlined_call_sites);
			VS_LUA_JIT_FIELD(linear_frame_reuses);
			VS_LUA_JIT_FIELD(linear_scratch_reuses);
			VS_LUA_JIT_FIELD(linear_scratch_allocations);
			VS_LUA_JIT_FIELD(linear_argument_scratch_leases);
			VS_LUA_JIT_FIELD(linear_argument_scratch_reuses);
			VS_LUA_JIT_FIELD(scalar_method_fast_path_mixed);
			VS_LUA_JIT_FIELD(scalar_function_fast_path_mixed);
			VS_LUA_JIT_FIELD(direct_native_calls);
			VS_LUA_JIT_FIELD(cost_model_vm_fallbacks);
			VS_LUA_JIT_FIELD(native_typed_loop_executions);
			VS_LUA_JIT_FIELD(controlled_native_executions);
			VS_LUA_JIT_FIELD(aot_executions);
			VS_LUA_JIT_FIELD(native_leaf_executions);
			VS_LUA_JIT_FIELD(native_cfg_executions);
			VS_LUA_JIT_FIELD(bridge_executions);
			VS_LUA_JIT_FIELD(linear_executions);
			VS_LUA_JIT_FIELD(vm_trampoline_executions);
#undef VS_LUA_JIT_FIELD
			return 1;
		}

		int JitPolicy(FOperation& Op)
		{
			auto& Host = Activate(Op);
			lua_State* L = Op.Lua;
			luaL_checktype(L, 2, LUA_TTABLE);
			vs_interop_jit_policy Policy{};
			Policy.struct_size = sizeof(Policy);
			ReadLimit(L, "mixed_hot_call_threshold", Policy.mixed_hot_call_threshold);
			ReadLimit(L, "max_compile_attempts", Policy.max_compile_attempts);
			ReadLimit(L, "max_cached_entries", Policy.max_cached_entries);
			ReadLimit(L, "eager_compile_budget", Policy.eager_compile_budget);
			Policy.reuse_session_code = Field(L, 2, "reuse_session_code") == LUA_TNIL || Boolean(L, -1);
			lua_pop(L, 1);
			Policy.enable_controlled_mixed = Field(L, 2, "enable_controlled_mixed") != LUA_TNIL && Boolean(L, -1);
			lua_pop(L, 1);
			Check(Op, vs_interop_session_set_jit_policy(Host.Native, &Policy), &Host);
			return 0;
		}

		int SetJitCacheLimits(FOperation& Op)
		{
			auto& Host = Activate(Op);
			lua_State* L = Op.Lua;
			luaL_checktype(L, 2, LUA_TTABLE);
			vs_interop_jit_cache_limits Limits{};
			Limits.struct_size = sizeof(Limits);
			ReadLimit(L, "max_native_bytes", Limits.max_native_bytes);
			ReadLimit(L, "max_retained_payload_bytes", Limits.max_retained_payload_bytes);
			Check(Op, vs_interop_session_set_jit_cache_limits(Host.Native, &Limits), &Host);
			return 0;
		}

		int JitCacheStats(FOperation& Op)
		{
			auto& Host = Activate(Op);
			vs_interop_jit_cache_stats Stats{};
			Stats.struct_size = sizeof(Stats);
			Check(Op, vs_interop_session_get_jit_cache_stats(Host.Native, &Stats), &Host);
			lua_State* L = Op.Lua;
			lua_createtable(L, 0, 4);
			PushField(L, "compile_attempts", Stats.compile_attempts);
			PushField(L, "retained_payload_bytes", Stats.retained_payload_bytes);
			PushField(L, "native_bytes", Stats.native_bytes);
			lua_pushboolean(L, Stats.resource_limit_reached);
			lua_setfield(L, -2, "resource_limit_reached");
			return 1;
		}

		int StdlibLimits(FOperation& Op)
		{
			auto& Host = Activate(Op);
			lua_State* L = Op.Lua;
			luaL_checktype(L, 2, LUA_TTABLE);
			vs_interop_stdlib_limits Limits{};
			Limits.struct_size = sizeof(Limits);
			ReadLimit(L, "max_text_bytes", Limits.max_text_bytes);
			ReadLimit(L, "max_read_bytes", Limits.max_read_bytes);
			ReadLimit(L, "max_split_parts", Limits.max_split_parts);
			Check(Op, vs_interop_session_set_stdlib_limits(Host.Native, &Limits), &Host);
			return 0;
		}

		int NumericLimits(FOperation& Op)
		{
			auto& Host = Activate(Op);
			lua_State* L = Op.Lua;
			luaL_checktype(L, 2, LUA_TTABLE);
			vs_interop_numeric_limits Limits{};
			Limits.struct_size = sizeof(Limits);
			ReadLimit(L, "max_value_bits", Limits.max_value_bits);
			ReadLimit(L, "max_input_bytes", Limits.max_input_bytes);
			ReadLimit(L, "max_output_bytes", Limits.max_output_bytes);
			ReadLimit(L, "max_scratch_bytes", Limits.max_scratch_bytes);
			ReadLimit(L, "max_work_units", Limits.max_work_units);
			Check(Op, vs_interop_session_set_numeric_limits(Host.Native, &Limits), &Host);
			return 0;
		}

		template<uint32_t Kind>
		int ParseNumber(FOperation& Op)
		{
			auto& Host = Activate(Op);
			const auto Text = String(Op.Lua, 2);
			auto* Output = NewValue(Op);
			Check(Op, vs_interop_numeric_parse(Host.Native, nullptr, Kind, Text, Output), &Host);
			return 1;
		}

		int NumberText(FOperation& Op)
		{
			auto& Host = Activate(Op);
			const auto* Value = Pin<vs_interop_value>(Op, 2, ValueType);
			auto* Output = NewTemporary(Op);
			Check(Op, vs_interop_numeric_to_text(Host.Native, nullptr, Value, Output), &Host);
			PushValue(Op, Output);
			return 1;
		}

		int ConvertNumber(FOperation& Op)
		{
			auto& Host = Activate(Op);
			const auto* Value = Pin<vs_interop_value>(Op, 2, ValueType);
			const auto Type = ScalarType(String(Op.Lua, 3));
			if (Type == UINT32_MAX)
			{
				return luaL_argerror(Op.Lua, 3, "expected a VeroScript numeric type");
			}
			const bool Exact = !lua_isnoneornil(Op.Lua, 4) && Boolean(Op.Lua, 4);
			auto* Output = NewValue(Op);
			Check(Op, vs_interop_numeric_convert(Host.Native, nullptr, Value, Type, Exact, Output), &Host);
			return 1;
		}

		int CompileOptions(FOperation& Op)
		{
			lua_State* L = Op.Lua;
			auto& Host = Activate(Op);
			if (lua_isnoneornil(L, 2))
			{
				Check(Op, vs_interop_session_set_script_compile_options(Host.Native, nullptr), &Host);
				return 0;
			}
			luaL_checktype(L, 2, LUA_TTABLE);
			vs_interop_script_compile_options Options{};
			Options.struct_size = sizeof(Options);
			Options.allow_source_imports = Field(L, 2, "allow_source_imports") != LUA_TNIL && Boolean(L, -1);
			lua_pop(L, 1);
			ReadLimit(L, "max_instructions", Options.max_instructions);
			ReadLimit(L, "timeout_milliseconds", Options.timeout_milliseconds);
			if (Field(L, 2, "allowed_roots") != LUA_TNIL)
			{
				const size_t Length = ListLength(L, -1);
				auto& Roots = Op.Lists.emplace_back(Length);
				for (size_t I = 0; I < Length; ++I)
				{
					lua_rawgeti(L, -1, static_cast<lua_Integer>(I + 1));
					Roots[I] = Persist(Op, String(L, -1));
					lua_pop(L, 1);
				}
				Options.allowed_roots = Roots.data();
				Options.allowed_root_count = Roots.size();
			}
			lua_pop(L, 1);
			if (Field(L, 2, "roots") != LUA_TNIL)
			{
				const auto Length = ListLength(L, -1);
				Op.CompileRoots.resize(Length);
				for (size_t I = 0; I < Length; ++I)
				{
					lua_rawgeti(L, -1, static_cast<lua_Integer>(I + 1));
					if (lua_type(L, -1) == LUA_TSTRING)
					{
						Op.CompileRoots[I].path = Persist(Op, String(L, -1));
					}
					else
					{
						luaL_checktype(L, -1, LUA_TTABLE);
						Field(L, -1, "path");
						Op.CompileRoots[I].path = Persist(Op, String(L, -1));
						lua_pop(L, 1);
						Field(L, -1, "registration_entry");
						Op.CompileRoots[I].registration_entry = Persist(Op, OptionalString(L, -1));
						lua_pop(L, 1);
					}
					lua_pop(L, 1);
				}
			}
			lua_pop(L, 1);
			Options.roots = Op.CompileRoots.data();
			Options.root_count = Op.CompileRoots.size();

			if (Field(L, 2, "configuration") != LUA_TNIL)
			{
				luaL_checktype(L, -1, LUA_TTABLE);
				lua_pushnil(L);
				while (lua_next(L, -2))
				{
					Op.CompileConfig.push_back({ Persist(Op, String(L, -2)), Persist(Op, String(L, -1)) });
					lua_pop(L, 1);
				}
			}
			lua_pop(L, 1);
			Options.configuration = Op.CompileConfig.data();
			Options.configuration_count = Op.CompileConfig.size();

			Check(Op, vs_interop_session_set_script_compile_options(Host.Native, &Options), &Host);
			return 0;
		}

		int RegisterEnum(FOperation& Op)
		{
			lua_State* L = Op.Lua;
			auto& Host = Activate(Op);
			vs_interop_host_type_desc Enum{};
			Enum.struct_size = sizeof(Enum);
			Enum.name = String(L, 2);
			Enum.kind = VS_INTEROP_HOST_ENUM;
			Enum.enum_underlying_type_name = OptionalString(L, 3);
			Enum.scoped_enum = lua_isnoneornil(L, 4) || Boolean(L, 4);
			uint32_t Id = 0;
			Check(Op, vs_interop_session_register_host_type(Host.Native, &Enum, &Id), &Host);
			lua_pushinteger(L, Id);
			return 1;
		}

		int RegisterEnumMember(FOperation& Op)
		{
			lua_State* L = Op.Lua;
			auto& Host = Activate(Op);
			const auto Id = Unsigned(L, 2);
			if (Id > UINT32_MAX)
			{
				return luaL_argerror(L, 2, "enum identity out of range");
			}
			if (!lua_isinteger(L, 4))
			{
				return luaL_argerror(L, 4, "expected an enum integer value");
			}
			vs_interop_host_member_desc Member{};
			Member.struct_size = sizeof(Member);
			Member.kind = VS_INTEROP_HOST_ENUM_MEMBER;
			Member.return_type.struct_size = sizeof(Member.return_type);
			Member.return_type.type = VS_INTEROP_NATIVE_VOID;
			Member.name = String(L, 3);
			Member.enum_value = lua_tointeger(L, 4);
			Check(Op, vs_interop_session_register_host_member(Host.Native, static_cast<uint32_t>(Id), &Member), &Host);
			return 0;
		}

		int RegisterAnnotation(FOperation& Op)
		{
			auto& Host = Activate(Op);
			lua_State* L = Op.Lua;
			luaL_checktype(L, 2, LUA_TTABLE);
			vs_interop_annotation_desc Annotation{};
			Annotation.struct_size = sizeof(Annotation);
			Field(L, 2, "name");
			Annotation.name = Persist(Op, String(L, -1));
			lua_pop(L, 1);
			Field(L, 2, "detail");
			Annotation.detail = Persist(Op, OptionalString(L, -1));
			lua_pop(L, 1);
			Field(L, 2, "documentation");
			Annotation.documentation = Persist(Op, OptionalString(L, -1));
			lua_pop(L, 1);
			if (Field(L, 2, "ignore_case") != LUA_TNIL && Boolean(L, -1))
			{
				Annotation.name_flags = VS_INTEROP_ANNOTATION_NAME_IGNORE_CASE;
			}
			lua_pop(L, 1);
			Check(Op, vs_interop_session_register_annotation(Host.Native, &Annotation), &Host);
			return 0;
		}
	}

	const luaL_Reg ServiceMethods[] = {
		{ "jit_stats", Protect<JitStats> }, { "set_jit_policy", Protect<JitPolicy> },
		{ "set_jit_cache_limits", Protect<SetJitCacheLimits> }, { "jit_cache_stats", Protect<JitCacheStats> },
		{ "set_stdlib_limits", Protect<StdlibLimits> }, { "set_numeric_limits", Protect<NumericLimits> },
		{ "bigint", Protect<ParseNumber<1>> }, { "rational", Protect<ParseNumber<2>> },
		{ "numeric_text", Protect<NumberText> }, { "convert_numeric", Protect<ConvertNumber> },
		{ "set_compile_options", Protect<CompileOptions> },
		{ "register_annotation", Protect<RegisterAnnotation> },
		{ "register_enum", Protect<RegisterEnum> }, { "register_enum_member", Protect<RegisterEnumMember> },
		{ nullptr, nullptr },
	};
}
