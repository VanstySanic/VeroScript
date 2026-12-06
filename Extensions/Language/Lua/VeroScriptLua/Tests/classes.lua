-- SPDX-FileCopyrightText: VanstySanic
-- SPDX-License-Identifier: MIT

local vs = assert(package.loadlib(arg[1], "luaopen_veroscript"))()
local session <close> = vs.new({
	backend = arg[3],
	jit_backend = arg[3] ~= "vm" and arg[4] or nil,
})
local counter = session:register_class("LuaCounter")
local ctor_calls = 0
local created = setmetatable({}, { __mode = "v" })
counter:constructor({ "int" }, function(_, value)
	ctor_calls = ctor_calls + 1
	if value < 0 then
		error("negative constructor value")
	end
	if ctor_calls % 32 == 0 then
		collectgarbage("collect")
		local oldest = next(created)
		-- Core can retain the immediately preceding native argument during dispatch.
		assert(not oldest or (oldest == ctor_calls - 1 and not next(created, oldest)),
			"retired Lua host instances accumulated during a script call")
	end
	local instance = { value = value }
	created[ctor_calls] = instance
	return instance
end)
counter:getter("value", "int", {}, function(_, self) return self.value end)
counter:setter("value", "void", { "int" }, function(_, self, value) self.value = value end)
counter:method("add", "int", { "int" }, function(_, self, value)
	self.value = self.value + value
	return self.value
end)
counter:method("add", "string", { "string" }, function(_, self, value)
	return value .. self.value
end)
counter:method("write_ref", "void", { { type = "int", ref = "ref" } }, function(ctx, self, prior)
	ctx:set_ref(1, self.value + prior)
end)
counter:method("identity", { type = "object", name = "LuaCounter" }, {}, function(_, self)
	return counter:wrap(self)
end, true)
counter:static_method("twice", "int", { "int" }, function(_, value) return value * 2 end)
assert(not pcall(counter.method, counter, "add", "int", { "int" }, function() end))

local refs = setmetatable({}, { __mode = "v" })
local value
do
	local instance = { value = 7 }
	refs[1] = instance
	value = counter:wrap(instance)
	assert(rawequal(counter:instance(value), instance))
end
collectgarbage("collect")
assert(refs[1] ~= nil)
assert(session:load_source([[
	int update(LuaCounter counter) { counter.value = 12; return counter.add(4); }
	LuaCounter echo(LuaCounter counter) { return counter; }
	int calls() { LuaCounter item(3); return item.value + LuaCounter::twice(10); }
	string overloaded(LuaCounter counter) { return counter.add("value="); }
	int ref_write(LuaCounter input) { int x = 5; input.write_ref(ref x); return x; }
	bool alias(LuaCounter input) { return input == input.identity(); }
	void churn() { for (int i = 0; i < 256; i++) { LuaCounter item(i); } }
	int failure() { LuaCounter bad(-1); return bad.value; }
]], "lua-classes.vs").success)
assert(session:call("update", value) == 16)
assert(session:call("calls") == 23 and ctor_calls == 1)
assert(session:call("overloaded", value) == "value=16")
local ok, failure = pcall(session.call, session, "failure")
assert(not ok and failure:find("negative constructor value", 1, true), failure)

assert(session:call("ref_write", value) == 21)
assert(session:call("alias", value))
session:call("churn")
local echo = session:call("echo", value)
assert(rawequal(counter:instance(echo), refs[1]))
value:close()
assert(refs[1] ~= nil)
local other <close> = vs.new()
local another_counter = other:register_class("LuaCounter")
assert(not pcall(another_counter.instance, another_counter, echo))
echo:close()
collectgarbage("collect")
assert(session:loaded())
collectgarbage("collect")
assert(refs[1] == nil)

local retained <close> = counter:wrap({ value = 41 })
session:close()
assert(not pcall(counter.instance, counter, retained))
retained:close()

-- A Lua finalizer can run while Wrap allocates its result userdata.
local guarded <close> = vs.new()
local guarded_class = guarded:register_class("Guarded")
local entered, guard_error
local finalizer = { __gc = function()
	entered = true
	local ok, reason = pcall(guarded.loaded, guarded)
	if not ok then
		guard_error = reason
	end
end }
local instance = {}
local wrap = guarded_class.wrap
collectgarbage("incremental", 0, 1000, 0)
collectgarbage("collect")
collectgarbage("stop")
setmetatable({}, finalizer)
collectgarbage("restart")
local guarded_value <close> = wrap(guarded_class, instance)
assert(entered and guard_error and guard_error:find("Session is active", 1, true))
assert(guarded_class:instance(guarded_value) == instance and not guarded:loaded())
