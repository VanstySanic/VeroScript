// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "LuaInternal.h"

namespace VeroScript::Lua::Detail
{
	vs_interop_native_type NamedType(lua_State* L, int Index)
	{
		const auto Name = String(L, Index);
		if (const auto Scalar = ScalarType(Name); Scalar != UINT32_MAX)
		{
			return Scalar;
		}
		const std::string_view Type(Name.data, static_cast<size_t>(Name.size));
		if (Type == "object") return VS_INTEROP_NATIVE_HOST_OBJECT;
		if (Type == "enum") return VS_INTEROP_NATIVE_ENUM;
		if (Type == "function") return VS_INTEROP_NATIVE_FUNCTION;
		if (Type == "array") return VS_INTEROP_NATIVE_ARRAY;
		if (Type == "map") return VS_INTEROP_NATIVE_MAP;
		if (Type == "set") return VS_INTEROP_NATIVE_SET;
		if (Type == "queue") return VS_INTEROP_NATIVE_QUEUE;
		if (Type == "deque") return VS_INTEROP_NATIVE_DEQUE;
		if (Type == "stack") return VS_INTEROP_NATIVE_STACK;
		if (Type == "channel") return VS_INTEROP_NATIVE_CHANNEL;
		if (Type == "ordered_map") return VS_INTEROP_NATIVE_ORDERED_MAP;
		if (Type == "multi_map") return VS_INTEROP_NATIVE_MULTI_MAP;
		if (Type == "ordered_multi_map") return VS_INTEROP_NATIVE_ORDERED_MULTI_MAP;
		if (Type == "priority_queue") return VS_INTEROP_NATIVE_PRIORITY_QUEUE;
		if (Type == "multi_set") return VS_INTEROP_NATIVE_MULTI_SET;
		if (Type == "ordered_multi_set") return VS_INTEROP_NATIVE_ORDERED_MULTI_SET;
		luaL_argerror(L, Index, "unknown VeroScript signature type");
		return UINT32_MAX;
	}

	vs_interop_native_type_desc ReadType(FOperation& Op, int Index, unsigned Depth)
	{
		lua_State* L = Op.Lua;
		if (Depth >= 16)
		{
			luaL_argerror(L, Index, "native signature nesting limit reached");
		}
		luaL_checkstack(L, 8, nullptr);
		vs_interop_native_type_desc Type{};
		Type.struct_size = sizeof(Type);
		if (lua_type(L, Index) == LUA_TSTRING)
		{
			Type.type = NamedType(L, Index);
			return Type;
		}
		luaL_checktype(L, Index, LUA_TTABLE);
		Index = lua_absindex(L, Index);
		Field(L, Index, "type");
		Type.type = NamedType(L, -1);
		lua_pop(L, 1);
		Field(L, Index, "name");
		Type.name = Persist(Op, OptionalString(L, -1));
		lua_pop(L, 1);
		if (Field(L, Index, "arguments") != LUA_TNIL)
		{
			const size_t Length = ListLength(L, -1);
			auto* Arguments = Op.SignatureArguments.emplace_back(Length).data();
			for (size_t I = 0; I < Length; ++I)
			{
				lua_rawgeti(L, -1, static_cast<lua_Integer>(I + 1));
				Arguments[I] = ReadType(Op, -1, Depth + 1);
				lua_pop(L, 1);
			}
			Type.type_arguments = Arguments;
			Type.type_argument_count = Length;
		}
		lua_pop(L, 1);
		return Type;
	}

	FCallbackFrame& CallbackFrame(lua_State* L)
	{
		const auto* Context = CheckUserdata<FContext>(L, 1, ContextType);
		if (!Context->Session)
		{
			luaL_error(L, "expired VeroScript call context");
		}
		lua_getiuservalue(L, 1, 1);
		auto* Host = *CheckUserdata<FSession*>(L, -1, SessionType);
		lua_pop(L, 1);
		if (Host && Host == Context->Session && Host->Owner == std::this_thread::get_id())
		{
			auto* Frame = Host->Callback;
			if (Frame && Frame->Id == Context->Id && Host->Active && Host->Active->Lua == L)
			{
				return *Frame;
			}
		}
		luaL_error(L, "expired or inactive VeroScript call context");
		std::terminate();
	}

	void AssignCallbackValue(FOperation& Op, vs_interop_value* Destination, int Index,
		vs_interop_native_type Type)
	{
		if (luaL_testudata(Op.Lua, Index, ValueType))
		{
			Check(Op, vs_interop_value_assign(Destination, Pin<vs_interop_value>(Op, Index, ValueType)));
			return;
		}
		if (Type == VS_INTEROP_NATIVE_HOST_OBJECT && lua_isnil(Op.Lua, Index))
		{
			Check(Op, vs_interop_value_set_null(Destination));
			return;
		}
		SetValue(Op, Destination, Index, Type);
	}

	static bool HasHostReceiver(vs_interop_host_member_kind Kind)
	{
		return Kind == VS_INTEROP_HOST_METHOD || Kind == VS_INTEROP_HOST_PROPERTY_GETTER ||
			Kind == VS_INTEROP_HOST_PROPERTY_SETTER;
	}

	int WriteRef(FOperation& Op)
	{
		auto& Frame = CallbackFrame(Op.Lua);
		const auto Index = Unsigned(Op.Lua, 2);
		if (Index == 0 || Index > Frame.Binding.ParameterTypes.size())
		{
			return luaL_argerror(Op.Lua, 2, "argument indices start at 1");
		}
		vs_interop_value* Argument = nullptr;
		Check(Op, vs_interop_call_context_get_mutable_argument(Frame.Native, Index - 1 + HasHostReceiver(Frame.Binding.MemberKind), &Argument));
		AssignCallbackValue(Op, Argument, 3, Frame.Binding.ParameterTypes[static_cast<size_t>(Index - 1)]);
		return 0;
	}

	int FinishContextCall(FOperation& Op, vs_interop_status Status,
		const vs_interop_nested_result& Result, const vs_interop_value* Return)
	{
		Check(Op, Status);
		if (Result.outcome == VS_INTEROP_NESTED_EXITED)
		{
			lua_State* L = Op.Lua;
			lua_createtable(L, 0, 3);
			lua_pushboolean(L, 1);
			lua_setfield(L, -2, "exit_requested");
			lua_pushinteger(L, Result.exit_code);
			lua_setfield(L, -2, "exit_code");
			lua_pushfstring(L, "VeroScript requested exit (code %d)", static_cast<int>(Result.exit_code));
			lua_setfield(L, -2, "message");
			return lua_error(L);
		}
		if (Result.outcome != VS_INTEROP_NESTED_RETURNED)
		{
			return luaL_error(Op.Lua, "VeroScript: invalid nested call outcome");
		}
		PushValue(Op, Return);
		return 1;
	}

	int CallFromContext(FOperation& Op)
	{
		auto& Frame = CallbackFrame(Op.Lua);
		const auto Name = String(Op.Lua, 2);
		ReadArguments(Op, 3);
		auto* Return = NewTemporary(Op);
		vs_interop_nested_result Result{sizeof(Result), VS_INTEROP_NESTED_FAILED, 0, 0};
		const auto Status = vs_interop_call_context_invoke_function(Frame.Native, Name, Op.Arguments.data(),
			Op.Arguments.size(), Return, &Result);
		return FinishContextCall(Op, Status, Result, Return);
	}

	int InvokeFromContext(FOperation& Op)
	{
		auto& Frame = CallbackFrame(Op.Lua);
		const auto* Callable = Pin<vs_interop_value>(Op, 2, ValueType);
		ReadArguments(Op, 3);
		auto* Return = NewTemporary(Op);
		vs_interop_nested_result Result{sizeof(Result), VS_INTEROP_NESTED_FAILED, 0, 0};
		const auto Status = vs_interop_call_context_invoke_callable(Frame.Native, Callable,
			Op.Arguments.data(), Op.Arguments.size(), Return, &Result);
		return FinishContextCall(Op, Status, Result, Return);
	}

	int ExecuteBinding(FOperation& Op)
	{
		lua_State* L = Op.Lua;
		auto& Frame = *Op.Frame;
		const auto Count = vs_interop_call_context_argument_count(Frame.Native);
		if (Count > static_cast<uint64_t>(INT32_MAX - 8))
		{
			return luaL_error(L, "too many native arguments");
		}
		luaL_checkstack(L, static_cast<int>(Count) + 8, nullptr);
		DrainHostInstances(L, *Frame.Binding.Session, 1);
		lua_getiuservalue(L, 1, 1);
		lua_rawgeti(L, -1, Frame.Binding.Key);
		luaL_checktype(L, -1, LUA_TFUNCTION);
		auto* Context = NewUserdata<FContext>(L, ContextType, 1);
		Context->Session = Frame.Binding.Session;
		Context->Id = Frame.Id;
		lua_pushvalue(L, 1);
		lua_setiuservalue(L, -2, 1);
		lua_pushvalue(L, -1);
		lua_insert(L, 2);
		const auto Kind = Frame.Binding.MemberKind;
		const bool HasReceiver = HasHostReceiver(Kind);
		if (HasReceiver && !Count)
		{
			return luaL_error(L, "native method has no receiver");
		}
		if (HasReceiver)
		{
			PushHostInstance(Op, *Frame.Binding.Class, 1, vs_interop_call_context_host_this(Frame.Native));
		}
		for (uint64_t I = HasReceiver ? 1 : 0; I < Count; ++I)
		{
			const vs_interop_value* Argument = nullptr;
			Check(Op, vs_interop_call_context_get_argument(Frame.Native, I, &Argument));
			PushValue(Op, Argument);
		}
		const int Status = lua_pcall(L, static_cast<int>(Count) + 1, 1, 0);
		Context->Session = nullptr;
		lua_pushnil(L);
		lua_setiuservalue(L, 2, 1);
		if (Status != LUA_OK)
		{
			return lua_error(L);
		}
		if (Kind == VS_INTEROP_HOST_CONSTRUCTOR)
		{
			SetHostInstance(Op, *Frame.Binding.Class, 1, -1, Frame.ReturnValue);
		}
		else if (Frame.Binding.ReturnType != VS_INTEROP_NATIVE_VOID)
		{
			AssignCallbackValue(Op, Frame.ReturnValue, -1, Frame.Binding.ReturnType);
		}
		return 0;
	}

	vs_interop_callback_result VS_INTEROP_CALL OnCall(vs_interop_call_context* Context,
		vs_interop_value* ReturnValue, void* UserData) noexcept
	{
		auto& Binding = *static_cast<FBinding*>(UserData);
		auto& Host = *Binding.Session;
		if (Host.Owner != std::this_thread::get_id() || !Host.Active)
		{
			constexpr char Error[] = "Lua native callbacks require an active call on the Session creator thread";
			vs_interop_call_context_set_error(Context, { Error, sizeof(Error) - 1 });
			return VS_INTEROP_CALLBACK_ERROR;
		}
		lua_State* L = Host.Active->Lua;
		if (!lua_checkstack(L, 3) || Host.NextCallbackId == UINT64_MAX)
		{
			constexpr char Error[] = "Lua native callback stack or identity limit reached";
			vs_interop_call_context_set_error(Context, { Error, sizeof(Error) - 1 });
			return VS_INTEROP_CALLBACK_ERROR;
		}

		FCallbackFrame Frame{ Context, Binding, Host.Callback, ++Host.NextCallbackId, ReturnValue };
		Host.Callback = &Frame;
		FOperation Op(L);
		Op.Frame = &Frame;
		lua_pushcfunction(L, Execute<ExecuteBinding>);
		lua_rawgeti(L, LUA_REGISTRYINDEX, Host.Active->SessionRef);
		lua_pushlightuserdata(L, &Op);
		const int Status = lua_pcall(L, 2, 0, 0);
		Host.Callback = Frame.Previous;
		if (Status == LUA_OK)
		{
			return VS_INTEROP_CALLBACK_OK;
		}

		if (lua_type(L, -1) == LUA_TSTRING)
		{
			vs_interop_call_context_set_error(Context, String(L, -1));
		}
		else
		{
			constexpr char Error[] = "Lua native callback raised a non-string error";
			vs_interop_call_context_set_error(Context, { Error, sizeof(Error) - 1 });
		}
		lua_pop(L, 1);
		return VS_INTEROP_CALLBACK_ERROR;
	}

	int InvokeCallable(FOperation& Op)
	{
		lua_State* L = Op.Lua;
		auto* Callable = Pin<vs_interop_callable>(Op, 1, CallableType);
		const int LastArgument = lua_gettop(L);
		ReadArguments(Op, 2);
		lua_getiuservalue(L, 1, 1);
		auto& Host = Activate(Op, LastArgument + 1);
		auto* Return = NewTemporary(Op);
		vs_interop_run_result Result{};
		Result.struct_size = sizeof(Result);
		CheckCallResult(Op, Host, vs_interop_callable_invoke(Callable, Op.Arguments.data(),
			Op.Arguments.size(), Return, &Result), Result);
		PushValue(Op, Return);
		return 1;
	}

	int ValidCallable(FOperation& Op)
	{
		const auto* Callable = Pin<vs_interop_callable>(Op, 1, CallableType);
		lua_pushboolean(Op.Lua, vs_interop_callable_is_valid(Callable));
		return 1;
	}

	void ReadParameters(FOperation& Op, int Index)
	{
		lua_State* L = Op.Lua;
		Index = lua_absindex(L, Index);
		const auto Length = ListLength(L, Index);
		if (Length > UINT8_MAX)
		{
			luaL_argerror(L, Index, "too many native parameters");
		}
		Op.Parameters.resize(Length);
		for (size_t I = 0; I < Length; ++I)
		{
			lua_rawgeti(L, Index, static_cast<lua_Integer>(I + 1));
			auto& Parameter = Op.Parameters[I];
			Parameter.struct_size = sizeof(Parameter);
			if (lua_istable(L, -1))
			{
				if (Field(L, -1, "ref") != LUA_TNIL)
				{
					const auto Mode = String(L, -1);
					const std::string_view Ref(Mode.data, static_cast<size_t>(Mode.size));
					if (Ref == "ref")
					{
						Parameter.flags = VS_INTEROP_PARAM_REF;
					}
					else if (Ref == "const_ref")
					{
						Parameter.flags = VS_INTEROP_PARAM_CONST_REF;
					}
					else
					{
						luaL_error(L, "native parameter ref must be ref or const_ref");
					}
				}
				lua_pop(L, 1);
			}
			Parameter.type = ReadType(Op, -1);
			lua_pop(L, 1);
		}
	}

	void PrepareBinding(FOperation& Op, FSession& Host, int SessionIndex, int CallbackIndex,
		vs_interop_native_type ReturnType)
	{
		lua_State* L = Op.Lua;
		luaL_checktype(L, CallbackIndex, LUA_TFUNCTION);
		if (Host.Bindings.size() >= static_cast<uint64_t>(LUA_MAXINTEGER))
		{
			luaL_error(L, "host callback registration limit reached");
		}
		auto& Binding = Op.PendingBinding;
		Binding = std::make_unique<FBinding>();
		Binding->Session = &Host;
		Binding->Key = static_cast<lua_Integer>(Host.Bindings.size() + 1);
		Binding->ReturnType = ReturnType;
		Binding->ParameterTypes.reserve(Op.Parameters.size());
		for (const auto& Parameter : Op.Parameters)
		{
			Binding->ParameterTypes.push_back(Parameter.type.type);
		}
		if (Host.Bindings.size() == Host.Bindings.capacity())
		{
			Host.Bindings.reserve(Host.Bindings.size() + Host.Bindings.size() / 2 + 1);
		}
		lua_getiuservalue(L, SessionIndex, 1);
		lua_pushvalue(L, CallbackIndex);
		lua_rawseti(L, -2, Binding->Key);
		lua_pop(L, 1);
	}

	void CommitBinding(FOperation& Op, FSession& Host, int SessionIndex, vs_interop_status Status)
	{
		if (Status != VS_INTEROP_STATUS_OK)
		{
			lua_State* L = Op.Lua;
			lua_getiuservalue(L, SessionIndex, 1);
			lua_pushnil(L);
			lua_rawseti(L, -2, Op.PendingBinding->Key);
			lua_pop(L, 1);
			Check(Op, Status, &Host);
		}
		Host.Bindings.push_back(std::move(Op.PendingBinding));
	}

	int RegisterFunction(FOperation& Op)
	{
		lua_State* L = Op.Lua;
		auto& Host = Activate(Op);
		vs_interop_host_function_desc Function{};
		Function.struct_size = sizeof(Function);
		Function.name = String(L, 2);
		Function.return_type = ReadType(Op, 3);
		Function.documentation = OptionalString(L, 6);
		ReadParameters(Op, 4);
		PrepareBinding(Op, Host, 1, 5, Function.return_type.type);
		Function.parameters = Op.Parameters.data();
		Function.parameter_count = Op.Parameters.size();
		Function.callback = OnCall;
		Function.user_data = Op.PendingBinding.get();
		CommitBinding(Op, Host, 1, vs_interop_session_register_host_function(Host.Native, &Function));
		return 0;
	}

	int RetainCallable(FOperation& Op)
	{
		lua_State* L = Op.Lua;
		auto& Host = Activate(Op);
		const auto* Value = Pin<vs_interop_value>(Op, 2, ValueType);
		const bool WeakThis = !lua_isnoneornil(L, 3) && Boolean(L, 3);
		auto* Output = NewUserdata<FHandle<vs_interop_callable>>(L, CallableType, 1);
		lua_pushvalue(L, 1);
		lua_setiuservalue(L, -2, 1);
		Check(Op, vs_interop_session_retain_callable(Host.Native, Value, 1, WeakThis, &Output->Native), &Host);
		return 1;
	}

	int CallableClose(lua_State* L)
	{
		auto& Callable = *CheckUserdata<FHandle<vs_interop_callable>>(L, 1, CallableType);
		if (Callable.Pins)
		{
			return luaL_error(L, "cannot close a VeroScript callable in use");
		}
		vs_interop_callable_destroy(std::exchange(Callable.Native, nullptr));
		lua_pushnil(L);
		lua_setiuservalue(L, 1, 1);
		return 0;
	}

	const luaL_Reg ContextMethods[] = {
		{ "set_ref", Protect<WriteRef> }, { "call", Protect<CallFromContext> },
		{ "invoke", Protect<InvokeFromContext> }, { nullptr, nullptr },
	};

	const luaL_Reg CallableMethods[] = {
		{ "invoke", Protect<InvokeCallable> }, { "valid", Protect<ValidCallable> },
		{ "close", CallableClose }, { nullptr, nullptr },
	};
}
