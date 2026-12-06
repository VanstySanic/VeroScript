-- SPDX-FileCopyrightText: VanstySanic
-- SPDX-License-Identifier: MIT

local vs = assert(package.loadlib(arg[1], "luaopen_veroscript"))()
local session <close> = vs.new({
	stdlib_search_paths = arg[2] ~= "" and { arg[2] } or {},
})
local saved_context
session:register_function("lua_scale", "int", { "int" }, function(ctx, input)
	saved_context = ctx
	assert(not pcall(session.call, session, "local_add", 1))
	assert(not pcall(session.close, session))
	return ctx:call("local_add", input) * 2
end)
session:register_function("lua_update", "void", { { type = "int", ref = "ref" } }, function(ctx, x)
	ctx:set_ref(1, x + 5)
end)
session:register_function("lua_error", "int", {}, function()
	error("intentional Lua error", 0)
end)
session:register_function("lua_typed", "uint64", {}, function()
	return "18446744073709551615"
end)
session:register_function("lua_seq", { type = "array", arguments = { "int" } }, {}, function()
	return vs.array("int", { 6, 8 })
end)
assert(not pcall(session.register_function, session, "bad", "unknown_type", {}, function() end))

local argument <close> = vs.value(7)
local invoked_close = false
session:register_function("lua_check_in_use", "int", { "int" }, function(_, n)
	invoked_close = true
	assert(not pcall(argument.close, argument))
	assert(not pcall(argument.set, argument, 99))
	return n + 1
end)

local kind = session:register_enum("LuaQuality")
session:register_enum_member(kind, "High", 17)
session:register_function("lua_quality", "int", { { type = "enum", name = "LuaQuality" } }, function(_, value)
	local type_name, number = value:enum_value()
	assert(type_name == "LuaQuality")
	return number
end)
assert(session:load_source([[
	int quality() { return lua_quality(LuaQuality::High); }
	int local_add(int x) { return x + 3; }
	int nested() { return lua_scale(7); }
	int update() { int value = 2; lua_update(ref value); return value; }
	int pin_test(int input) { return lua_check_in_use(input); }
	int fail() { return lua_error(); }
	uint64 wide() { return lua_typed(); }
	int sequence() { return lua_seq()[1]; }
	function(int)->int closure(int y) { return [y](int x) -> int { return x + y; }; }
]]).success)
assert(session:call("nested") == 20)
assert(session:call("quality") == 17)
assert(not pcall(saved_context.call, saved_context, "local_add", 1))
assert(session:call("update") == 7)
assert(session:call("pin_test", argument) == 8 and invoked_close and argument:get() == 7)
local ok, err = pcall(session.call, session, "fail")
assert(not ok and err:find("intentional Lua error", 1, true), err)
assert(session:call("wide"):get() == "18446744073709551615")
assert(session:call("sequence") == 8)
local f <close> = session:call("closure", 8)
local retained <close> = session:retain_callable(f)
assert(retained:valid() and retained:invoke(10) == 18)
local task = coroutine.create(function()
	assert(session:call("nested") == 20)
end)
assert(coroutine.resume(task))

-- Callback closures are traced through their session userdata, so capturing
-- the session does not create an immortal native/Lua reference cycle.
local weak = setmetatable({}, { __mode = "v" })
do
	local owner = vs.new()
	weak[1] = owner
	owner:register_function("self_capture", "bool", {}, function(ctx)
		saved_context = ctx
		return pcall(owner.loaded, owner)
	end)
	owner:load_source("bool check() { return self_capture(); }")
	assert(not owner:call("check"))
end
collectgarbage("collect")
collectgarbage("collect")
assert(weak[1] == nil)

local cancellation <close> = vs.new({ enable_execution_control = true })
cancellation:register_function("lua_cancel", "void", {}, function() cancellation:cancel() end)
assert(cancellation:load_source("int main() { lua_cancel(); while (true) {} return 0; }").success)
assert(not pcall(cancellation.run, cancellation))
cancellation:configure({ enable_execution_control = true })
assert(cancellation:load_source("int main() { return 81; }").success)
assert(cancellation:run().exit_code == 81)

if arg[2] ~= "" then
	local worker <close> = vs.new({ stdlib_search_paths = { arg[2] }, timeout_milliseconds = 3000 })
	local entered = false
	worker:register_function("lua_sync_only", "int", {}, function()
		entered = true
		return 1
	end)
	assert(worker:load_source([[
		import "concurrent.vs";
		int job() { return lua_sync_only(); }
		int main() {
			task<int> work = std::concurrent::spawn_task<int>(job);
			return work.await();
		}
	]]).success)
	local status, message = pcall(worker.run, worker)
	assert(not status and message:find("creator thread", 1, true) and not entered, message)
	assert(worker:call("job") == 1 and entered)
end

local cleanup <close> = vs.new()
local destroyed = 0
cleanup:register_function("lua_destroyed", "void", {}, function() destroyed = destroyed + 1 end)
cleanup:set_hot_reload(true)
assert(cleanup:load_source([[
	class Scoped { public: ~Scoped() { lua_destroyed(); } };
	Scoped kept = Scoped();
]], "lua-cleanup.vs").success)
assert(cleanup:run("eval").success)
local before_close = destroyed
cleanup:close()
assert(destroyed == before_close + 1)
