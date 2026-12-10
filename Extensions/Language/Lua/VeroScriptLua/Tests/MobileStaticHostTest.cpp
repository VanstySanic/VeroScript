// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptLua.h"
#include <lua.hpp>

#include <cstdlib>
#include <iostream>
#include <string>

namespace
{
	void Require(bool Condition, const char* Message)
	{
		if (!Condition)
		{
			std::cerr << "FAIL: " << Message << "\n";
			std::exit(1);
		}
	}

	void RunLuaChunk(lua_State* L, const char* Chunk, const char* Name)
	{
		const int TopBefore = lua_gettop(L);
		if (luaL_loadbuffer(L, Chunk, std::char_traits<char>::length(Chunk), Name) != LUA_OK ||
			lua_pcall(L, 0, 0, 0) != LUA_OK)
		{
			const char* Err = lua_tostring(L, -1);
			std::cerr << "Lua error in " << Name << ": " << (Err ? Err : "<unknown>") << "\n";
			lua_pop(L, 1);
			std::exit(1);
		}
		Require(lua_gettop(L) == TopBefore, "Lua stack balance violated after chunk");
	}

	void TestMultiStateIsolationAndStackBalance(const char* StdlibDir)
	{
		lua_State* L1 = luaL_newstate();
		lua_State* L2 = luaL_newstate();
		Require(L1 != nullptr && L2 != nullptr, "allocate two Lua states");
		luaL_openlibs(L1);
		luaL_openlibs(L2);

		const int Top1 = lua_gettop(L1);
		Require(veroscript_lua_register_module(L1, StdlibDir, nullptr) == 1, "register L1");
		Require(lua_gettop(L1) == Top1 + 1, "L1 register stack delta");
		lua_pop(L1, 1);
		Require(lua_gettop(L1) == Top1, "L1 stack restored");

		const int Top2 = lua_gettop(L2);
		luaL_requiref(L2, "veroscript", luaopen_veroscript, 0);
		Require(lua_gettop(L2) == Top2 + 1, "L2 luaL_requiref stack delta");
		lua_pop(L2, 1);
		Require(lua_gettop(L2) == Top2, "L2 stack restored");

		RunLuaChunk(L1, R"lua(
			local vs = require("veroscript")
			local s = vs.new({ backend = "vm" })
			local ok = s:load_source([[
				class Counter {
					public:
					int64 value = 9007199254740993i64;
					int64 bump(int64 d) { value += d; return value; }
				};
				int main() { return 0; }
			]], "state1.vs")
			assert(ok.success)
			assert(s:run().success)
			local c = s:construct("Counter")
			assert(s:call_method(c, "bump", 7) == 9007199254741000)
			_G.live_session = s
			_G.live_counter = c
		)lua", "state1_init");

		RunLuaChunk(L2, R"lua(
			local vs = require("veroscript")
			local s = vs.new({ backend = "vm" })
			local ok = s:load_source([[
				int64 counter = 100;
				int64 bump(int64 d) { counter = counter + d; return counter; }
				int main() { return 0; }
			]], "state2.vs")
			assert(ok.success)
			assert(s:run().success)
			assert(s:call("bump", 5) == 105)
			s:close()
		)lua", "state2_isolated");

		// State 1 remains unaffected after State 2 closes.
		RunLuaChunk(L1, R"lua(
			local v = _G.live_session:call_method(_G.live_counter, "bump", 2)
			assert(v == 9007199254741002, "expected 9007199254741002, got " .. tostring(v))
		)lua", "state1_after_state2_close");

		// Close L2 first, then L1 with a live session to verify GC close order.
		lua_close(L2);
		lua_close(L1);
	}

	void TestCallbackErrorAndCloseOrder(const char* StdlibDir)
	{
		lua_State* L = luaL_newstate();
		Require(L != nullptr, "allocate Lua state");
		luaL_openlibs(L);
		veroscript_lua_register_module(L, StdlibDir, nullptr);
		lua_pop(L, 1);

		RunLuaChunk(L, R"lua(
			local vs = require("veroscript")
			local s = vs.new({ backend = "vm" })
			s:register_function("fail_host", "int64", { "int64" }, function(ctx, x)
				error("host_callback_boom", 0)
			end)
			s:register_function("step_ref", "int64", {
				{ type = "int64", ref = "ref" },
				"int64"
			}, function(ctx, cur, delta)
				local updated = cur + delta
				ctx:set_ref(1, updated)
				return ctx:call("double_val", updated)
			end)

			assert(s:load_source([[
				int64 double_val(int64 x) { return x * 2; }
				int64 call_boom(int64 x) { return fail_host(x); }
				int64 run_ref(int64 a, int64 b) {
					int64 v = a;
					int64 d = step_ref(ref v, b);
					return d + v;
				}
				int main() { return 0; }
			]], "callbacks.vs").success)
			assert(s:run().success)

			-- Callback error must propagate cleanly without corrupting session or stack.
			local ok, err = pcall(function() return s:call("call_boom", 42) end)
			assert(not ok and tostring(err):find("host_callback_boom", 1, true), "err=" .. tostring(err))

			-- Session remains usable after callback error.
			local ref_res = s:call("run_ref", 10, 5)
			assert(ref_res == 45, "expected 45, got " .. tostring(ref_res))

			-- Close session while a Value handle is still alive, then close Value.
			local val = vs.value(123456789012345)
			s:close()
			assert(val:get() == 123456789012345)
			val:close()

			-- Recreate session and test exit(0) vs exit(13).
			local s2 = vs.new({ backend = "vm" })
			assert(s2:load_source("int main() { exit(13); return 0; }", "exit13.vs").success)
			local r = s2:run()
			assert(r.exit_requested and r.exit_code == 13)
			s2:close()
		)lua", "callback_error_and_close_order");

		lua_close(L);
	}
}

int main(int argc, char** argv)
{
	const char* StdlibDir = argc > 1 ? argv[1] : "";
	TestMultiStateIsolationAndStackBalance(StdlibDir);
	TestCallbackErrorAndCloseOrder(StdlibDir);
	std::cout << "VeroScript Lua static host tests passed.\n";
	return 0;
}
