-- SPDX-FileCopyrightText: VanstySanic
-- SPDX-License-Identifier: MIT

local vs = arg[5] == "installed" and require("veroscript")
	or assert(package.loadlib(arg[1], "luaopen_veroscript"))()
package.path = arg[2] .. "/?.lua;" .. package.path
local frontend = require("veroscript_tools.frontend")
local bindgen = require("veroscript_tools.bindgen")
local transpiler = require("veroscript_tools.transpiler")

local function read(path)
	local file <close> = assert(io.open(path, "rb"))
	return assert(file:read("a"))
end

local script = read(arg[3])
local model, reason = frontend.parse(script, arg[3])
assert(model, reason and frontend.format(reason))
assert(model.export_table == "M" and #model.functions == 2 and model.functions[1].local_function)
local code, diagnostic = transpiler.transpile(script, arg[3])
assert(code, diagnostic and frontend.format(diagnostic))
local session <close> = vs.new()
assert(session:load_source(code, "typed-local.vs").success)
local native = assert(load(script, "@" .. arg[3], "t", {}))()
assert(session:run().exit_code == native.main())
assert(session:call("lua_function_fib", vs.value(12, "int64")) == 144)

local values = [[
---@param left integer
---@param right integer
---@return integer
function add(left, right)
	return left + right
end
---@param value integer
---@return integer
function neg(value)
	return -value
end
---@param value string
---@return string
function concat(value)
	return value .. "\0🦊\n" .. [=[x]=]
end
]]
local generated, problem = transpiler.transpile(values, "numbers.lua")
assert(generated, problem and frontend.format(problem))
assert(session:load_source(generated, "numbers-from-lua.vs").success)
assert(session:call("lua_function_add", vs.value(math.maxinteger, "int64"), vs.value(1, "int64")) == math.mininteger)
assert(session:call("lua_function_neg", vs.value(math.mininteger, "int64")) == math.mininteger)
assert(session:call("lua_function_concat", "雪") == "雪\0🦊\nx")

local newlines = "---@return string\r\nfunction lines() return [[a\r\n\rb]] end"
local converted, newline_error = transpiler.transpile(newlines, "newlines.lua")
assert(converted, newline_error and frontend.format(newline_error))
assert(session:load_source(converted, "newlines-from-lua.vs").success)
assert(session:call("lua_function_lines") == "a\n\nb")

local invalid, err = frontend.parse("function bad(", "invalid.lua")
assert(not invalid and err.file == "invalid.lua" and err.line == 1)
assert(frontend.parse("\239\187\191#!/usr/bin/env lua\r\n---@return integer\r\nfunction main() return 1 end"))
assert(frontend.parse("error('analysis must not execute the file')", "import.lua"))
invalid, err = transpiler.transpile("local x = {2}; function main() return x[1] end")
assert(not invalid and err.message:find("top%-level"))
invalid, err = transpiler.transpile("---@return number\nfunction divide() return 1 / 0 end")
assert(not invalid and err.line == 2)
invalid, err = transpiler.transpile([[
---@return integer
function call_later() return hidden() end
---@return integer
local function hidden() return 1 end
]])
assert(not invalid and err.message:find("unknown function"))

invalid, err = transpiler.transpile("---@param n integer\n---@return integer\nfunction long(n) return n"
	.. (" + n"):rep(200) .. " end")
assert(not invalid and err.message:find("too large"))

invalid, err = transpiler.transpile([[
---@return integer
local function early() return M.answer() end
local M = {}
---@return integer
function M.answer() return 42 end
---@return integer
function M.main() return early() end
return M
]], "module-scope.lua")
assert(not invalid and err.line == 2 and err.message:find("module table is not visible"))
invalid, err = transpiler.transpile([[
---@return integer
function answer() return 42 end
---@return integer
function main() local _ENV = 1; return answer() end
]], "environment.lua")
assert(not invalid and err.line == 4 and err.message:find("custom Lua environments"))
assert(#assert(bindgen.catalog([[
---@diagnostic disable: unused-function
function tool_only() return 42 end

---@param x integer
---@return integer
local ---@diagnostic disable-next-line: unused-local
function hidden(---@diagnostic disable-next-line: unused-local
	x) return x end
]])).functions == 0)

local source = read(arg[4])
local generated_binding, bind_error = bindgen.generate(source, arg[4])
assert(generated_binding, bind_error and frontend.format(bind_error))
assert(generated_binding == bindgen.generate(source, arg[4]))
local bind = assert(load(generated_binding, "=generated", "t", { require = require }))()
local bindings <close> = vs.new()
local exports = assert(load(source, "@" .. arg[4]))()
assert(not pcall(bind, bindings, { Counter = exports.Counter }))
local classes = bind(bindings, exports, vs)
assert(bindings:load_source([[
	int test() {
		Counter current(7);
		current.value = 9;
		if (current.tag != "lua") return -1;
		return sum(current.add(3), Counter::twice(observe(current)));
	}
	int inspect(Counter item) { return item.value; }
	int64 array_case() { array<int64> data = {5i64, 7i64}; return add_array(data)[2]; }
	int map_case() { array<int> data = {4}; map<string, array<int>> table = {"one": data}; return add_map(table)["one"][1]; }
	bool set_case() { set<int> data = {1, 2}; return add_set(data).has(5); }
	bool nullable_case() { Counter value = no_counter(); return value == nullptr; }
	bool alias_case() {
		array<Counter> input = counter_aliases();
		array<Counter> output = reorder_counters(input);
		return input[0] == input[1] && input[1] == output[0] && output[0] == output[2];
	}
]], "generated-bindings.vs").success)
assert(bindings:call("test") == 36)
assert(bindings:call("array_case") == 12)
assert(bindings:call("map_case") == 38)
assert(bindings:call("set_case"))
assert(bindings:call("nullable_case"))
assert(bindings:call("alias_case"))
local obj <close> = classes.Counter:wrap(exports.Counter.new(12))
assert(bindings:call("inspect", obj) == 12)
invalid, err = bindgen.generate("---@param bogus Unknown\nfunction run(bogus) end")
assert(not invalid and err.line == 2 and err.message:find("unknown host class"))
