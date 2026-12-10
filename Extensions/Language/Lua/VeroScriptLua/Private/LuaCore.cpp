// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "LuaInternal.h"
#include "VeroScriptLua.h"

#include <charconv>
#include <cstring>
#include <limits>

namespace VeroScript::Lua::Detail
{
	FOperation::~FOperation()
	{
		DestroyHostInstance(PendingInstance.release());
		for (auto* Count : Pins)
		{
			--*Count;
		}
		for (auto* Value : Temporaries)
		{
			vs_interop_value_destroy(Value);
		}
		vs_interop_buffer_destroy(Buffer);
		if (SessionRef != LUA_NOREF)
		{
			Session->Active = nullptr;
			luaL_unref(Lua, LUA_REGISTRYINDEX, SessionRef);
		}
	}

	vs_interop_string_view String(lua_State* L, int Index)
	{
		luaL_checktype(L, Index, LUA_TSTRING);
		size_t Size = 0;
		const char* Data = lua_tolstring(L, Index, &Size);
		return { Data, Size };
	}

	vs_interop_string_view OptionalString(lua_State* L, int Index)
	{
		return lua_isnoneornil(L, Index) ? vs_interop_string_view{} : String(L, Index);
	}

	vs_interop_string_view Persist(FOperation& Op, vs_interop_string_view Input)
	{
		if (!Input.data)
		{
			return {};
		}
		const auto Size = static_cast<size_t>(Input.size);
		std::unique_ptr<char[]> Copy(new char[Size + 1]);
		std::memcpy(Copy.get(), Input.data, Size);
		Copy[Size] = '\0';
		return { Op.Strings.emplace_back(std::move(Copy)).get(), Size };
	}

	void PushString(lua_State* L, vs_interop_string_view Text)
	{
		lua_pushlstring(L, Text.data ? Text.data : "", static_cast<size_t>(Text.size));
	}

	void PushBytes(lua_State* L, vs_interop_byte_view Bytes)
	{
		PushString(L, { reinterpret_cast<const char*>(Bytes.data), Bytes.size });
	}

	void PushInteger(lua_State* L, uint64_t Value)
	{
		if (Value <= static_cast<uint64_t>(LUA_MAXINTEGER))
		{
			lua_pushinteger(L, static_cast<lua_Integer>(Value));
			return;
		}
		char Text[20];
		const auto Result = std::to_chars(Text, Text + sizeof(Text), Value);
		lua_pushlstring(L, Text, static_cast<size_t>(Result.ptr - Text));
	}

	uint64_t Unsigned(lua_State* L, int Index)
	{
		if (lua_isinteger(L, Index) && lua_tointeger(L, Index) >= 0)
		{
			return static_cast<uint64_t>(lua_tointeger(L, Index));
		}
		if (lua_type(L, Index) == LUA_TSTRING)
		{
			const auto Text = String(L, Index);
			uint64_t Value = 0;
			const auto Result = std::from_chars(Text.data, Text.data + Text.size, Value);
			if (Result.ec == std::errc{} && Result.ptr == Text.data + Text.size)
			{
				return Value;
			}
		}
		luaL_argerror(L, Index, "expected an unsigned integer or its decimal string");
		return 0;
	}

	bool Boolean(lua_State* L, int Index)
	{
		luaL_checktype(L, Index, LUA_TBOOLEAN);
		return lua_toboolean(L, Index) != 0;
	}

	int Field(lua_State* L, int Table, const char* Name)
	{
		Table = lua_absindex(L, Table);
		lua_pushstring(L, Name);
		return lua_rawget(L, Table);
	}

	size_t ListLength(lua_State* L, int Index)
	{
		luaL_checktype(L, Index, LUA_TTABLE);
		Index = lua_absindex(L, Index);
		const size_t Length = lua_rawlen(L, Index);
		size_t Entries = 0;
		lua_pushnil(L);
		while (lua_next(L, Index) != 0)
		{
			if (!lua_isinteger(L, -2) || lua_tointeger(L, -2) < 1 ||
				static_cast<uint64_t>(lua_tointeger(L, -2)) > Length)
			{
				luaL_argerror(L, Index, "expected a contiguous Lua sequence");
			}
			++Entries;
			lua_pop(L, 1);
		}
		if (Entries != Length)
		{
			luaL_argerror(L, Index, "expected a contiguous Lua sequence");
		}
		return Length;
	}

	const char* StatusName(vs_interop_status Status)
	{
		switch (Status)
		{
		case VS_INTEROP_STATUS_INVALID_ARGUMENT: return "invalid argument";
		case VS_INTEROP_STATUS_OUT_OF_MEMORY: return "out of memory";
		case VS_INTEROP_STATUS_WRONG_THREAD: return "wrong thread";
		case VS_INTEROP_STATUS_ENGINE_ERROR: return "engine error";
		case VS_INTEROP_STATUS_TYPE_MISMATCH: return "type mismatch";
		case VS_INTEROP_STATUS_BUFFER_TOO_SMALL: return "buffer too small";
		case VS_INTEROP_STATUS_CALLBACK_ERROR: return "callback error";
		case VS_INTEROP_STATUS_UNSUPPORTED: return "unsupported";
		case VS_INTEROP_STATUS_PERMISSION_DENIED: return "permission denied";
		case VS_INTEROP_STATUS_EXPIRED: return "expired";
		case VS_INTEROP_STATUS_READ_ONLY: return "read only";
		case VS_INTEROP_STATUS_BUSY: return "busy";
		case VS_INTEROP_STATUS_LIMIT_EXCEEDED: return "limit exceeded";
		default: return "internal error";
		}
	}

	void Check(FOperation& Op, vs_interop_status Status, FSession* Session)
	{
		if (Status == VS_INTEROP_STATUS_OK)
		{
			return;
		}
		lua_State* L = Op.Lua;
		uint64_t Required = 0;
		if (Status == VS_INTEROP_STATUS_ENGINE_ERROR && Session &&
			vs_interop_session_copy_last_error(Session->Native, nullptr, 0, &Required) == VS_INTEROP_STATUS_BUFFER_TOO_SMALL &&
			Required > 1 && Required <= std::numeric_limits<size_t>::max())
		{
			Op.Text.resize(static_cast<size_t>(Required));
			if (vs_interop_session_copy_last_error(Session->Native, Op.Text.data(), Required, &Required) == VS_INTEROP_STATUS_OK)
			{
				lua_pushlstring(L, Op.Text.data(), static_cast<size_t>(Required - 1));
				lua_error(L);
			}
		}
		luaL_error(L, "VeroScript: %s (%d)", StatusName(Status), static_cast<int>(Status));
	}

	void CheckCallResult(FOperation& Op, FSession& Session, vs_interop_status Status,
		const vs_interop_run_result& Result)
	{
		Check(Op, Status, &Session);
		if (Result.exit_requested)
		{
			luaL_error(Op.Lua, "VeroScript requested exit (code %d)", static_cast<int>(Result.exit_code));
		}
	}

	namespace
	{
		int RuntimeInfo(lua_State* L)
		{
			lua_createtable(L, 0, 5);
			PushString(L, vs_interop_get_runtime_version());
			lua_setfield(L, -2, "version");
			PushString(L, vs_interop_get_host_platform());
			lua_setfield(L, -2, "platform");
			PushInteger(L, vs_interop_get_abi_version());
			lua_setfield(L, -2, "abi_version");
			PushInteger(L, vs_interop_get_capabilities());
			lua_setfield(L, -2, "capabilities");
			PushInteger(L, vs_interop_get_compile_capabilities());
			lua_setfield(L, -2, "compile_capabilities");
			return 1;
		}

		int SetLanguage(FOperation& Op)
		{
			Check(Op, vs_interop_locale_set_language(String(Op.Lua, 1)));
			return 0;
		}

		int GetLanguage(lua_State* L)
		{
			PushString(L, vs_interop_locale_get_language());
			return 1;
		}

		int MergeCatalogs(FOperation& Op)
		{
			const auto Status = vs_interop_locale_merge_catalog_directory(String(Op.Lua, 1), 0, &Op.Buffer);
			if (Status != VS_INTEROP_STATUS_OK && Op.Buffer)
			{
				PushBytes(Op.Lua, vs_interop_buffer_view(Op.Buffer));
				return lua_error(Op.Lua);
			}
			Check(Op, Status);
			return 0;
		}

		void RegisterType(lua_State* L, const char* Name, const luaL_Reg* Methods,
			lua_CFunction Close = nullptr, lua_CFunction Collect = nullptr)
		{
			luaL_newmetatable(L, Name);
			lua_pushstring(L, Name);
			lua_setfield(L, -2, "__metatable");
			lua_newtable(L);
			luaL_setfuncs(L, Methods, 0);
			if (Methods == SessionMethods)
			{
				luaL_setfuncs(L, ServiceMethods, 0);
			}
			lua_setfield(L, -2, "__index");
			if (Close)
			{
				lua_pushcfunction(L, Collect ? Collect : Close);
				lua_setfield(L, -2, "__gc");
				lua_pushcfunction(L, Close);
				lua_setfield(L, -2, "__close");
			}
			lua_pop(L, 1);
		}
	}
}

#if defined(_WIN32)
#define VS_LUA_EXPORT
#else
#define VS_LUA_EXPORT __attribute__((visibility("default")))
#endif

extern "C" VS_LUA_EXPORT int luaopen_veroscript(lua_State* L)
{
	using namespace VeroScript::Lua::Detail;
	luaL_checkversion(L);
	if (vs_interop_get_abi_version() != VS_INTEROP_ABI_VERSION)
	{
		return luaL_error(L, "VeroScript Interop ABI mismatch");
	}

	RegisterType(L, SessionType, SessionMethods, SessionClose, SessionCollect);
	RegisterType(L, ValueType, ValueMethods, ValueClose);
	RegisterType(L, CallableType, CallableMethods, CallableClose);
	RegisterType(L, PackageType, PackageMethods, PackageClose);
	static const luaL_Reg ApplicationServicesMethods[] = { { "close", CloseApplicationServices }, { nullptr, nullptr } };
	RegisterType(L, ApplicationServicesType, ApplicationServicesMethods, CloseApplicationServices);
	RegisterType(L, ContextType, ContextMethods);
	RegisterType(L, ClassType, ClassMethods);
	static const luaL_Reg Functions[] = {
		{ "runtime_info", RuntimeInfo },
		{ "get_language", GetLanguage },
		{ "set_language", Protect<SetLanguage> },
		{ "_merge_catalogs", Protect<MergeCatalogs> },
		{ nullptr, nullptr },
	};
	luaL_newlib(L, Functions);
	luaL_setfuncs(L, SessionFunctions, 0);
	luaL_setfuncs(L, ValueFunctions, 0);
	lua_pushliteral(L, VEROSCRIPT_LUA_VERSION);
	lua_setfield(L, -2, "_VERSION");
	lua_createtable(L, 0, 11);
	PushField(L, "file_read", VS_INTEROP_SCRIPT_CAP_FILE_READ);
	PushField(L, "file_write", VS_INTEROP_SCRIPT_CAP_FILE_WRITE);
	PushField(L, "file_delete", VS_INTEROP_SCRIPT_CAP_FILE_DELETE);
	PushField(L, "environment_read", VS_INTEROP_SCRIPT_CAP_ENVIRONMENT_READ);
	PushField(L, "environment_write", VS_INTEROP_SCRIPT_CAP_ENVIRONMENT_WRITE);
	PushField(L, "console_input", VS_INTEROP_SCRIPT_CAP_CONSOLE_INPUT);
	PushField(L, "console_output", VS_INTEROP_SCRIPT_CAP_CONSOLE_OUTPUT);
	PushField(L, "task_spawn", VS_INTEROP_SCRIPT_CAP_TASK_SPAWN);
	PushField(L, "process_directory_change", VS_INTEROP_SCRIPT_CAP_PROCESS_DIRECTORY_CHANGE);
	PushField(L, "memory_address", VS_INTEROP_SCRIPT_CAP_MEMORY_ADDRESS);
	PushField(L, "all", VS_INTEROP_SCRIPT_CAP_ALL);
	lua_setfield(L, -2, "script_capabilities");
	return 1;
}

namespace
{
	int NewWithDefaultStdlib(lua_State* L)
	{
		lua_pushvalue(L, lua_upvalueindex(1));
		if (lua_gettop(L) == 1)
		{
			lua_pushnil(L);
		}
		else
		{
			lua_pushvalue(L, 1);
		}
		lua_pushvalue(L, lua_upvalueindex(2));
		lua_call(L, 2, 1);
		return 1;
	}
}

extern "C" VS_LUA_EXPORT int veroscript_lua_register_module(
	lua_State* L,
	const char* stdlib_directory,
	const char* localization_directory)
{
	luaL_checkversion(L);
	luaL_requiref(L, "veroscript", luaopen_veroscript, 0);

	if (localization_directory && localization_directory[0] != '\0')
	{
		lua_getfield(L, -1, "_merge_catalogs");
		if (lua_isfunction(L, -1))
		{
			lua_pushstring(L, localization_directory);
			lua_call(L, 1, 0);
		}
		else
		{
			lua_pop(L, 1);
		}
	}
	lua_pushnil(L);
	lua_setfield(L, -2, "_merge_catalogs");

	if (stdlib_directory && stdlib_directory[0] != '\0')
	{
		lua_getfield(L, -1, "new");
		if (lua_isfunction(L, -1))
		{
			lua_pushstring(L, stdlib_directory);
			lua_pushcclosure(L, NewWithDefaultStdlib, 2);
			lua_setfield(L, -2, "new");
		}
		else
		{
			lua_pop(L, 1);
		}
	}

	return 1;
}
