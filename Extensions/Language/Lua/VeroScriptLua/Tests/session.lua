-- SPDX-FileCopyrightText: VanstySanic
-- SPDX-License-Identifier: MIT

local vs = assert(package.loadlib(arg[1], "luaopen_veroscript"))()
local stdlib, backend, jit = arg[2], arg[3], arg[4]
local config = {
	backend = backend,
	jit_backend = backend ~= "vm" and jit or nil,
	stdlib_search_paths = stdlib ~= "" and { stdlib } or {},
}
local session <close> = vs.new(config)
assert(not session:loaded() and session:vm_info().id ~= "")
if backend ~= "vm" then
	assert(session:jit_info().id ~= "")
end

assert(session:load_source([[
	class Counter { public: int value = 5; int add(int delta) { value += delta; return value; } };
	int current = 1;
	int sum(int x, int y) { return x + y; }
	int compute(int n) { int total = 0; for (int i = 0; i < n; ++i) { total += i; } return total; }
	int main() { print("hello {}", 5); return sum(17, 25); }
]], "lua-session.vs").success)
assert(session:loaded())
local run = session:run()
assert(run.success and run.exit_code == 42 and not run.exit_requested)
local output, truncated = session:take_output()
assert(output == "hello 5\n" and not truncated)
assert(session:take_output() == "")
assert(session:call("sum", 9, 3) == 12)
local entered_native = false
for _ = 1, 12 do
	assert(session:call("compute", 100) == 4950)
	local counts = session:jit_stats()
	entered_native = entered_native or (counts.native_leaf_executions +
		counts.native_cfg_executions + counts.native_typed_loop_executions > 0)
end
assert(entered_native == (backend ~= "vm"))
local counter <close> = session:construct("Counter")
assert(session:get_field(counter, "value") == 5)
session:set_field(counter, "value", 12)
assert(session:call_method(counter, "add", 5) == 17)
assert(session:get_field(counter, "value") == 17)
counter:close()

local number <close> = session:variant("int", 9)
local name, data = number:variant_value()
assert((name == "int" or name == "int32") and data == 9)
number:close()

local large <close> = session:bigint("123456789012345678901234567890")
assert(session:numeric_text(large) == "123456789012345678901234567890")
local one_half <close> = session:rational("1/2")
assert(session:numeric_text(one_half) == "1/2")
assert(session:convert_numeric(one_half, "double", true):get() == 0.5)
assert(not pcall(session.convert_numeric, session, large, "int"))
local jit_stats = session:jit_stats()
assert(type(jit_stats.native_cfg_executions) == "number")
session:set_compile_options({ configuration = { lua_host = "yes" }, max_instructions = 20000 })
session:set_compile_options(nil)
session:register_annotation({ name = "LuaNote", ignore_case = true })

session:clear()
assert(not session:loaded())
assert(not pcall(session.load_source, session, "int main( {", "broken.vs"))
local diagnostics = session:diagnostics()
assert(#diagnostics > 0 and diagnostics[1].message ~= "" and diagnostics[1].line > 0)
assert(session:load_source("int main() { return 19; }").success)
assert(session:run().exit_code == 19)
session:clear()

config.max_instructions = 80
session:configure(config)
assert(session:load_source("int main() { while (true) {} return 0; }").success)
assert(not pcall(session.run, session))
config.max_instructions = nil
session:configure(config)
assert(session:load_source("int main() { return 3; }").success)
assert(session:run().exit_code == 3)
session:close()
assert(not pcall(session.run, session))

local function check_exit(code, fn, ...)
	local ok, failure = pcall(fn, ...)
	assert(not ok and failure:find(("VeroScript requested exit (code %d)"):format(code), 1, true), failure)
end

do
	local exits <close> = vs.new(config)
	assert(exits:load_source([[
		class ExitMethod { public: int stop() { exit(0); return 4; } };
		class ExitConstructor { public: ExitConstructor() { exit(25); } };
		int stop(ref int value) { value = 99; exit(23); return value; }
		int update(ref int value) { value += 5; return value; }
		function()->int closure() { return []() -> int { exit(-26); return 0; }; }
		int main() { exit(27); return 1; }
	]], "lua-exit.vs").success)
	local value <close> = vs.value(11)
	local object <close> = exits:construct("ExitMethod")
	local raw <close> = exits:call("closure")
	local retained <close> = exits:retain_callable(raw)
	check_exit(23, exits.call, exits, "stop", value)
	assert(value:get() == 11)
	check_exit(0, exits.call_method, exits, object, "stop")
	check_exit(25, exits.construct, exits, "ExitConstructor")
	check_exit(-26, retained.invoke, retained)
	assert(exits:call("update", value) == 16 and value:get() == 16)
	local result = exits:run()
	assert(result.success and result.exit_requested and result.exit_code == 27)
end

local source_path = "lua-fixture-" .. backend .. ".vs"
local function write_source(code)
	local file <close> = assert(io.open(source_path, "wb"))
	assert(file:write(code))
end
local build <close> = vs.new()
local consume <close> = vs.new()
local ok, err = pcall(function()
	write_source("int main() { return 11; }")
	local bytes = build:build_package(source_path, {
		kind = "application", name = "lua_fixture", version = 7, metadata = { note = "a\0b" },
	})
	local package <close> = vs.read_package(bytes)
	local info = package:info()
	assert(info.name == "lua_fixture" and info.version == 7 and info.metadata.note == "a\0b")
	assert(consume:load_package(package, "lua-fixture.vsapp").success)
	assert(consume:run().exit_code == 11)
	assert(not pcall(vs.read_package, "not a package"))
	local services <close> = vs.application_services("{}")
	assert(not pcall(vs.read_application, "not an application", nil, services))

	local reload <close> = vs.new()
	reload:set_hot_reload(true)
	write_source("int count = 6; int main() { return count; }")
	assert(reload:load_file(source_path).success)
	assert(reload:run().exit_code == 6)
	reload:set_global("count", 13)
	write_source("int count = 0; int main() { return count + 2; }")
	assert(reload:reload().success)
	assert(reload:run().exit_code == 15)
	assert(reload:reload_status().committed_generation > 0)
end)
os.remove(source_path)
assert(ok, err)

do
	local nested <close> = vs.new(config)
	local by_callable, target, expected_exit, expect_failure, checked
	nested:register_function("host_nested", "int", { { type = "function", name = "fn(ref int)->int" } }, function(ctx, fn)
		local input <close> = vs.value(7, "int32")
		local ok, result
		if by_callable then
			ok, result = pcall(ctx.invoke, ctx, fn, input)
		else
			ok, result = pcall(ctx.call, ctx, target, input)
		end
		if expected_exit ~= nil then
			assert(not ok and type(result) == "table" and result.exit_requested and result.exit_code == expected_exit)
			assert(input:get() == 7)
			local pending_ok, pending = pcall(ctx.call, ctx, "MustNotRun")
			assert(not pending_ok and pending.exit_requested and pending.exit_code == expected_exit)
			checked = true
			if by_callable then error(result, 0) end
			return 0
		elseif expect_failure then
			assert(not ok and type(result) == "string" and input:get() == 7)
			checked = true
			error(result, 0)
		end
		assert(ok and result == 0 and input:get() == 91)
		checked = true
		return result
	end)
	assert(nested:load_source([[
		int ReturnZero(ref int value) { value = 91; return 0; }
		int ExitZero(ref int value) { value = 91; exit(0); return 0; }
		int ExitThirteen(ref int value) { value = 91; exit(13); return 0; }
		int FailNested(ref int value) { value = 91; assert(value == 0); return 0; }
		int MustNotRun() { exit(99); return 0; }
		int HostReturn() { function(ref int)->int f = ReturnZero; return host_nested(f); }
		int HostExitZero() { function(ref int)->int f = ExitZero; return host_nested(f); }
		int HostExitThirteen() { function(ref int)->int f = ExitThirteen; return host_nested(f); }
		int HostFail() { function(ref int)->int f = FailNested; return host_nested(f); }
		int main() { return HostExitThirteen(); }
	]], "lua-nested-exit.vs").success)
	for _, mode in ipairs({ false, true }) do
		by_callable = mode
		target, expected_exit, expect_failure, checked = "ReturnZero", nil, false, false
		assert(nested:call("HostReturn") == 0 and checked)
		target, expected_exit, checked = "ExitZero", 0, false
		check_exit(0, nested.call, nested, "HostExitZero")
		assert(checked)
		target, expected_exit, checked = "ExitThirteen", 13, false
		local result = nested:run()
		assert(result.success and result.exit_requested and result.exit_code == 13 and checked)
		target, expected_exit, expect_failure, checked = "FailNested", nil, true, false
		assert(not pcall(nested.call, nested, "HostFail") and checked)
		target, expect_failure, checked = "ReturnZero", false, false
		assert(nested:call("HostReturn") == 0 and checked)
	end
end
