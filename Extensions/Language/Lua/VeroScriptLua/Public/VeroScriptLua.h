// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#ifdef __cplusplus
extern "C" {
#endif

#include <lua.h>

#if defined(_WIN32)
#define VS_LUA_PUBLIC_API
#else
#define VS_LUA_PUBLIC_API __attribute__((visibility("default")))
#endif

/**
 * Standard PUC Lua 5.4 module entry point.
 * Use directly with luaL_requiref(L, "veroscript", luaopen_veroscript, 0) in
 * statically linked mobile and embedded Lua hosts.
 */
VS_LUA_PUBLIC_API int luaopen_veroscript(lua_State* L);

/**
 * Register the statically linked VeroScript module into package.loaded["veroscript"]
 * via luaL_requiref, optionally configuring default stdlib and localization directories.
 * Leaves the module table on top of the Lua stack (net stack delta +1).
 */
VS_LUA_PUBLIC_API int veroscript_lua_register_module(
	lua_State* L,
	const char* stdlib_directory,
	const char* localization_directory);

#ifdef __cplusplus
}
#endif
