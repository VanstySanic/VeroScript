// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "LuaInternal.h"

namespace VeroScript::Lua::Detail
{
	FHostObjects::~FHostObjects()
	{
		while (auto* Object = Retired)
		{
			Retired = Object->Next;
			delete Object;
		}
	}

	void VS_INTEROP_CALL DestroyHostInstance(void* Payload) noexcept
	{
		auto* Object = static_cast<FHostInstance*>(Payload);
		if (!Object)
		{
			return;
		}
		// Final release can occur on a VM worker, including after Session close.
		// Only the owner thread edits Lua roots. Keep Lua entirely out of release.
		if (auto Store = Object->Store.lock())
		{
			const std::lock_guard<std::mutex> Lock(Store->Mutex);
			Store->Live.erase(Object);
			Object->Next = Store->Retired;
			Store->Retired = Object;
		}
		else
		{
			delete Object;
		}
	}

	void DrainHostInstances(lua_State* L, FSession& Host, int SessionIndex)
	{
		if (!Host.Objects)
		{
			return;
		}
		lua_getiuservalue(L, SessionIndex, 2);
		for (;;)
		{
			lua_Integer Key;
			{
				const std::lock_guard<std::mutex> Lock(Host.Objects->Mutex);
				auto* Object = Host.Objects->Retired;
				if (!Object)
				{
					break;
				}
				Host.Objects->Retired = Object->Next;
				Key = Object->Key;
				delete Object;
			}
			lua_pushnil(L);
			lua_rawseti(L, -2, Key);
		}
		lua_pop(L, 1);
	}

	FHostClass& HostClass(lua_State* L, int Index)
	{
		Index = lua_absindex(L, Index);
		auto* Class = CheckHandle<FHostClass>(L, Index, ClassType);
		lua_getiuservalue(L, Index, 1);
		auto& Host = Session(L, -1);
		lua_pop(L, 1);
		if (Class->Owner != &Host)
		{
			luaL_error(L, "invalid Lua host class owner");
		}
		return *Class;
	}

	static lua_Integer InstanceKey(const FHostClass& Class, void* Payload)
	{
		const std::lock_guard<std::mutex> Lock(Class.Owner->Objects->Mutex);
		const auto Entry = Class.Owner->Objects->Live.find(static_cast<FHostInstance*>(Payload));
		if (Entry != Class.Owner->Objects->Live.end() && (*Entry)->Class == &Class)
		{
			return (*Entry)->Key;
		}
		return 0;
	}

	static bool ReuseBorrowedInstance(FOperation& Op, const FHostClass& Class, int SessionIndex, int Index,
		vs_interop_value* Output)
	{
		lua_State* L = Op.Lua;
		auto& Host = *Class.Owner;
		if (!Host.Callback || !Host.Active || Host.Active->Lua != L)
		{
			return false;
		}

		const auto* Call = Host.Callback->Native;
		const auto Count = vs_interop_call_context_argument_count(Call);
		lua_getiuservalue(L, SessionIndex, 2);
		for (uint64_t Argument = 0; Argument < Count; ++Argument)
		{
			const vs_interop_value* Value = nullptr;
			uint32_t Id = 0;
			vs_interop_string_view Name{};
			void* Payload = nullptr;
			if (vs_interop_call_context_get_argument(Call, Argument, &Value) != VS_INTEROP_STATUS_OK ||
				vs_interop_value_get_host_object(Value, &Id, &Name, &Payload) != VS_INTEROP_STATUS_OK || Id != Class.Id)
			{
				continue;
			}
			const auto Key = InstanceKey(Class, Payload);
			if (!Key)
			{
				continue;
			}
			lua_rawgeti(L, -1, Key);
			const bool Matches = lua_rawequal(L, Index, -1) != 0;
			lua_pop(L, 1);
			if (Matches)
			{
				lua_pop(L, 1);
				Check(Op, vs_interop_value_assign(Output, Value));
				return true;
			}
		}
		lua_pop(L, 1);
		return false;
	}

	void SetHostInstance(FOperation& Op, const FHostClass& Class, int SessionIndex, int Index,
		vs_interop_value* Output)
	{
		lua_State* L = Op.Lua;
		Index = lua_absindex(L, Index);
		if (lua_type(L, Index) != LUA_TTABLE && lua_type(L, Index) != LUA_TUSERDATA)
		{
			luaL_argerror(L, Index, "Lua host instance must be a table or userdata");
		}
		if (ReuseBorrowedInstance(Op, Class, SessionIndex, Index, Output))
		{
			return;
		}

		auto& Store = *Class.Owner->Objects;
		if (Store.LastKey == LUA_MAXINTEGER)
		{
			luaL_error(L, "Lua host instance identity limit reached");
		}

		auto& Object = Op.PendingInstance;
		Object = std::make_unique<FHostInstance>();
		Object->Store = Class.Owner->Objects;
		Object->Class = &Class;
		Object->Key = ++Store.LastKey;
		{
			const std::lock_guard<std::mutex> Lock(Store.Mutex);
			Store.Live.insert(Object.get());
		}

		lua_getiuservalue(L, SessionIndex, 2);
		lua_pushvalue(L, Index);
		lua_rawseti(L, -2, Object->Key);
		lua_pop(L, 1);
		Check(Op, vs_interop_value_set_host_object(Output, Class.Id,
			{ Class.Name.data(), Class.Name.size() }, Object.get(), DestroyHostInstance));
		Object.release();
	}

	void PushHostInstance(FOperation& Op, const FHostClass& Class, int SessionIndex, void* Payload)
	{
		lua_State* L = Op.Lua;
		const auto Key = InstanceKey(Class, Payload);
		if (!Key)
		{
			luaL_error(L, "host object belongs to another class, Session, or adapter");
		}
		lua_getiuservalue(L, SessionIndex, 2);
		lua_rawgeti(L, -1, Key);
		lua_remove(L, -2);
		if (lua_isnil(L, -1))
		{
			luaL_error(L, "Lua host instance has expired");
		}
	}

	int RegisterClass(FOperation& Op)
	{
		lua_State* L = Op.Lua;
		auto& Host = Activate(Op);
		const auto Name = String(L, 2);
		if (!Name.size)
		{
			return luaL_argerror(L, 2, "class name is required");
		}
		const std::string_view NameView(Name.data, static_cast<size_t>(Name.size));
		for (const auto& Existing : Host.Classes)
		{
			if (Existing->Name == NameView)
			{
				return luaL_error(L, "Lua host class is already registered");
			}
		}

		Op.PendingClass = std::make_unique<FHostClass>();
		auto& Class = *Op.PendingClass;
		Class.Owner = &Host;
		Class.Name.assign(NameView);
		if (!Host.Objects)
		{
			lua_newtable(L);
			lua_setiuservalue(L, 1, 2);
			Host.Objects = std::make_shared<FHostObjects>();
		}
		if (Host.Classes.size() == Host.Classes.capacity())
		{
			Host.Classes.reserve(Host.Classes.size() + Host.Classes.size() / 2 + 1);
		}
		const auto Documentation = OptionalString(L, 3);
		auto** Output = NewUserdata<FHostClass*>(L, ClassType, 1);
		lua_pushvalue(L, 1);
		lua_setiuservalue(L, -2, 1);

		vs_interop_host_type_desc Desc{};
		Desc.struct_size = sizeof(Desc);
		Desc.kind = VS_INTEROP_HOST_CLASS;
		Desc.name = Name;
		Desc.documentation = Documentation;
		Check(Op, vs_interop_session_register_host_type(Host.Native, &Desc, &Class.Id), &Host);
		*Output = &Class;
		Host.Classes.push_back(std::move(Op.PendingClass));
		return 1;
	}

	namespace
	{
		int Wrap(FOperation& Op)
		{
			lua_State* L = Op.Lua;
			auto& Class = HostClass(L, 1);
			lua_settop(L, 2);
			lua_getiuservalue(L, 1, 1);
			// Allocating the result can run Lua finalizers. Keep the Session
			// active while wrapping, or reuse the surrounding callback's guard.
			if (Class.Owner->Active)
			{
				DrainHostInstances(L, *Class.Owner, 3);
			}
			else
			{
				Activate(Op, 3);
			}
			SetHostInstance(Op, Class, 3, 2, NewValue(Op));
			return 1;
		}

		int Unwrap(FOperation& Op)
		{
			lua_State* L = Op.Lua;
			auto& Class = HostClass(L, 1);
			lua_getiuservalue(L, 1, 1);
			const int SessionIndex = lua_gettop(L);
			DrainHostInstances(L, *Class.Owner, SessionIndex);
			void* Payload = nullptr;
			uint32_t Id = 0;
			vs_interop_string_view Name{};
			Check(Op, vs_interop_value_get_host_object(Pin<vs_interop_value>(Op, 2, ValueType), &Id, &Name, &Payload));
			if (Id != Class.Id)
			{
				return luaL_argerror(L, 2, "wrong Lua host class");
			}
			PushHostInstance(Op, Class, SessionIndex, Payload);
			return 1;
		}

		template<vs_interop_host_member_kind Kind>
		int RegisterMember(FOperation& Op)
		{
			lua_State* L = Op.Lua;
			auto& Class = HostClass(L, 1);
			constexpr bool Constructor = Kind == VS_INTEROP_HOST_CONSTRUCTOR;
			const int CallbackIndex = Constructor ? 3 : 5;
			const bool ConstMethod = Kind == VS_INTEROP_HOST_METHOD &&
				!lua_isnoneornil(L, 6) && Boolean(L, 6);
			// Validate argument presence before appending the implicit Session.
			luaL_checktype(L, CallbackIndex, LUA_TFUNCTION);
			lua_getiuservalue(L, 1, 1);
			const int SessionIndex = lua_gettop(L);
			auto& Host = Activate(Op, SessionIndex);

			vs_interop_host_member_desc Desc{};
			Desc.struct_size = sizeof(Desc);
			Desc.kind = Kind;
			if constexpr (Constructor)
			{
				Desc.return_type.struct_size = sizeof(Desc.return_type);
				Desc.return_type.type = VS_INTEROP_NATIVE_HOST_OBJECT;
				Desc.return_type.name = { Class.Name.data(), Class.Name.size() };
			}
			else
			{
				Desc.name = String(L, 2);
				Desc.return_type = ReadType(Op, 3);
			}
			ReadParameters(Op, Constructor ? 2 : 4);
			if constexpr (Kind == VS_INTEROP_HOST_METHOD)
			{
				Desc.is_const_method = ConstMethod;
				Desc.mutable_this = !ConstMethod;
			}
			if constexpr (Kind == VS_INTEROP_HOST_PROPERTY_GETTER)
			{
				if (!Op.Parameters.empty() || Desc.return_type.type == VS_INTEROP_NATIVE_VOID)
				{
					return luaL_error(L, "property getter requires no arguments and a value return");
				}
				Desc.is_const_method = 1;
			}
			if constexpr (Kind == VS_INTEROP_HOST_PROPERTY_SETTER)
			{
				if (Op.Parameters.size() != 1 || Desc.return_type.type != VS_INTEROP_NATIVE_VOID)
				{
					return luaL_error(L, "property setter requires one argument and a void return");
				}
				Desc.mutable_this = 1;
			}
			PrepareBinding(Op, Host, SessionIndex, CallbackIndex, Desc.return_type.type);
			Op.PendingBinding->Class = &Class;
			Op.PendingBinding->MemberKind = Kind;
			Desc.parameters = Op.Parameters.data();
			Desc.parameter_count = Op.Parameters.size();
			Desc.callback = OnCall;
			Desc.user_data = Op.PendingBinding.get();
			CommitBinding(Op, Host, SessionIndex, vs_interop_session_register_host_member(Host.Native, Class.Id, &Desc));
			return 0;
		}
	}

	const luaL_Reg ClassMethods[] = {
		{ "constructor", Protect<RegisterMember<VS_INTEROP_HOST_CONSTRUCTOR>> },
		{ "method", Protect<RegisterMember<VS_INTEROP_HOST_METHOD>> },
		{ "static_method", Protect<RegisterMember<VS_INTEROP_HOST_STATIC_METHOD>> },
		{ "getter", Protect<RegisterMember<VS_INTEROP_HOST_PROPERTY_GETTER>> },
		{ "setter", Protect<RegisterMember<VS_INTEROP_HOST_PROPERTY_SETTER>> },
		{ "wrap", Protect<Wrap> }, { "instance", Protect<Unwrap> },
		{ nullptr, nullptr },
	};
}
