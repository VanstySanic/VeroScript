// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptLua.h"
#include <lua.hpp>

#include <cstdint>

extern "C" int64_t veroscript_lua_mobile_smoke(const char* stdlib_directory)
{
	lua_State* L = luaL_newstate();
	if (!L)
	{
		return -1;
	}
	luaL_openlibs(L);
	veroscript_lua_register_module(L, stdlib_directory, nullptr);
	lua_pop(L, 1);

	const char* Chunk = R"lua(
		local vs = require("veroscript")
		local s = vs.new({ backend = "vm" })
		assert(s:load_source([[
			int64 add64(int64 a, int64 b) { return a + b; }
			int main() { return 0; }
		]], "mobile-lua.vs").success)
		assert(s:run().success)
		local result = s:call("add64", 9007199254740993, 5)
		s:close()
		return result
	)lua";

	int64_t Out = -2;
	if (luaL_loadstring(L, Chunk) == LUA_OK && lua_pcall(L, 0, 1, 0) == LUA_OK)
	{
		if (lua_isinteger(L, -1))
		{
			Out = static_cast<int64_t>(lua_tointeger(L, -1));
		}
		lua_pop(L, 1);
	}
	else
	{
		lua_pop(L, 1);
	}
	lua_close(L);
	return Out;
}
