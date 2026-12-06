-- SPDX-FileCopyrightText: VanstySanic
-- SPDX-License-Identifier: MIT

local frontend = require("veroscript_tools.frontend")
local M = {}
local scalar = { int64 = true, double = true, bool = true, string = true, void = true }
local binary = {
	["or"] = { 1, "||" }, ["and"] = { 2, "&&" },
	["=="] = { 3, "==" }, ["~="] = { 3, "!=" },
	["<"] = { 3, "<" }, ["<="] = { 3, "<=" }, [">"] = { 3, ">" }, [">="] = { 3, ">=" },
	[".."] = { 4, "+" }, ["+"] = { 5, "+" }, ["-"] = { 5, "-" }, ["*"] = { 6, "*" },
}

local function fail(state, token, message)
	frontend.fail(state, token, message)
end

local function peek(state)
	while state.tokens[state.i].kind == "annotation" do
		state.i = state.i + 1
	end
	return state.tokens[state.i]
end

local function consume(state, word)
	local token = peek(state)
	if token.text ~= word then
		return nil
	end
	state.i = state.i + 1
	return token
end

local function expect(state, word)
	return consume(state, word) or fail(state, peek(state), "expected '" .. word .. "' in typed Lua")
end

local function reject_environment(state, token)
	if token.text == "_ENV" then
		fail(state, token, "custom Lua environments are outside typed Lua lowering")
	end
end

local function identifier(state)
	local token = peek(state)
	if not frontend.identifier(token) then
		fail(state, token, "expected an identifier")
	end
	reject_environment(state, token)
	state.i = state.i + 1
	return token
end

local function target_type(state, spec, token)
	local name = spec and spec.name
	if not scalar[name] or spec.class or spec.arguments then
		fail(state, token, "expected a typed Lua scalar (integer, number, string, boolean or void)")
	end
	return name
end

local function lookup(state, name)
	for index = #state.scopes, 1, -1 do
		local variable = state.scopes[index][name]
		if variable then
			return variable
		end
	end
end

local function declare(state, name, kind)
	state.variable = state.variable + 1
	local variable = { code = "lua_local_" .. state.variable, kind = kind }
	state.scopes[#state.scopes][name] = variable
	return variable
end

local function enforce(state, node, expected, token)
	if node.kind ~= expected or expected == "void" then
		fail(state, token, "expected " .. expected .. ", got " .. node.kind)
	end
end

local function quote(value)
	return '"' .. value:gsub('[%z\1-\31\127"\\]', function(ch)
		return ({ ['"'] = '\\"', ['\\'] = '\\\\', ['\n'] = '\\n', ['\r'] = '\\r', ['\t'] = '\\t' })[ch]
			or ("\\x%02X"):format(ch:byte())
	end) .. '"'
end

local function literal(state, token)
	if token.kind == "number" then
		local value = tonumber(token.text)
		if not value then
			fail(state, token, "unsupported numeric literal")
		end
		if math.type(value) == "integer" then
			local source = value == math.mininteger and "(-9223372036854775807i64 - 1i64)"
				or tostring(value) .. "i64"
			return { code = source, kind = "int64" }
		end
		if value == math.huge or value == -math.huge then
			fail(state, token, "non-finite Lua literal")
		end
		local source = ("%.17g"):format(value):gsub(",", ".")
		if not source:find("[.eE]") then
			source = source .. ".0"
		end
		return { code = source, kind = "double" }
	end
	if token.kind == "string" then
		-- Only a single string token reaches this point, so decoding cannot run user code.
		local decode = assert(load("return " .. token.text, nil, "t", {}))
		local value = decode()
		if not utf8.len(value) then
			fail(state, token, "VeroScript input text must be valid UTF-8")
		end
		return { code = quote(value), kind = "string" }
	end
	return { code = token.text, kind = "bool" }
end

local expression

local function named(state, name)
	reject_environment(state, name)
	local variable = lookup(state, name.text)
	local key = name.text
	if consume(state, ".") then
		if variable or key ~= state.module.export_table then
			fail(state, name, "only qualified calls on the module table can be lowered")
		end
		if not state.module_declaration or state.fn.first < state.module_declaration then
			fail(state, name, "the local module table is not visible in this function")
		end
		key = key .. "." .. identifier(state).text
	end
	if not consume(state, "(") then
		if variable then
			return variable
		end
		fail(state, name, "unknown local or call '" .. key .. "'")
	end
	if variable then
		fail(state, name, "indirect Lua calls are unsupported")
	end
	local fn = state.functions[key]
	if not fn or (fn.local_function and fn.first > state.fn.first) then
		fail(state, name, "unknown function '" .. key .. "' in this scope")
	end
	local args = {}
	if not consume(state, ")") then
		repeat
			local token = peek(state)
			local argument = expression(state, 1)
			local parameter = fn.params[#args + 1]
			if not parameter then
				fail(state, token, "too many Lua call arguments")
			end
			enforce(state, argument, parameter.kind, token)
			args[#args + 1] = argument.code
		until not consume(state, ",")
		expect(state, ")")
	end
	if #args ~= #fn.params then
		fail(state, name, "wrong number of Lua call arguments")
	end
	return { code = fn.target .. "(" .. table.concat(args, ", ") .. ")", kind = fn.kind, call = true }
end

local function primary(state)
	local token = peek(state)
	if consume(state, "(") then
		local node = expression(state, 1)
		expect(state, ")")
		return node
	end
	if consume(state, "-") or consume(state, "not") then
		local node = expression(state, 7)
		if token.text == "not" then
			enforce(state, node, "bool", token)
		elseif node.kind ~= "int64" and node.kind ~= "double" then
			fail(state, token, "unary minus requires a number")
		end
		if token.text == "-" and node.kind == "int64" then
			return { code = "lua_signed(0u64 - lua_unsigned(" .. node.code .. "))", kind = "int64" }
		end
		return { code = "(" .. (token.text == "not" and "!" or "-") .. "(" .. node.code .. "))", kind = node.kind }
	end
	if token.kind == "number" or token.kind == "string" or token.text == "true" or token.text == "false" then
		state.i = state.i + 1
		return literal(state, token)
	end
	if frontend.identifier(token) then
		state.i = state.i + 1
		return named(state, token)
	end
	fail(state, token, "unsupported Lua expression near '" .. token.text .. "'")
end

local function spend_expression(state, token)
	state.expression_size = state.expression_size + 1
	if state.expression_size > 128 then
		fail(state, token, "expression is too large for typed Lua lowering")
	end
end

expression = function(state, min)
	state.depth = state.depth + 1
	if state.depth == 1 then
		state.expression_size = 0
	end
	spend_expression(state, peek(state))
	local left = primary(state)
	while true do
		local token = peek(state)
		local op = binary[token.text]
		if not op or op[1] < min then
			break
		end
		spend_expression(state, token)
		state.i = state.i + 1
		local right = expression(state, op[1] + (token.text == ".." and 0 or 1))
		local kind = left.kind
		enforce(state, right, kind, token)
		if op[1] < 3 then
			enforce(state, left, "bool", token)
		elseif op[1] == 3 then
			if kind == "string" and token.text ~= "==" and token.text ~= "~=" then
				fail(state, token, "Lua string ordering depends on locale")
			elseif kind == "bool" and token.text ~= "==" and token.text ~= "~=" then
				fail(state, token, "boolean ordering is unsupported")
			end
			kind = "bool"
		elseif token.text == ".." then
			enforce(state, left, "string", token)
		elseif kind ~= "int64" and kind ~= "double" then
			fail(state, token, "arithmetic needs matching numeric types")
		end
		if op[1] >= 5 and kind == "int64" then
			-- Lua integer operations wrap at 64 bits. Reuse defined unsigned arithmetic.
			local lhs = "lua_unsigned(" .. left.code .. ")"
			local rhs = "lua_unsigned(" .. right.code .. ")"
			left = { code = "lua_signed(" .. lhs .. " " .. op[2] .. " " .. rhs .. ")", kind = kind }
		else
			left = { code = "(" .. left.code .. " " .. op[2] .. " " .. right.code .. ")", kind = kind }
		end
	end
	state.depth = state.depth - 1
	return left
end

local function emit(state, text)
	state.lines[#state.lines + 1] = string.rep("\t", #state.scopes) .. text
end

local block
local function nested(state)
	if #state.scopes >= 96 then
		fail(state, peek(state), "nested statement limit exceeded")
	end
	state.scopes[#state.scopes + 1] = {}
	local exits = block(state)
	state.scopes[#state.scopes] = nil
	return exits
end

local function condition(state)
	local token = peek(state)
	local node = expression(state, 1)
	enforce(state, node, "bool", token)
	return node.code
end

local function statement(state)
	local token = peek(state)
	if consume(state, "local") then
		local name = identifier(state)
		expect(state, "=")
		local node = expression(state, 1)
		if node.kind == "void" then
			fail(state, name, "local initializer must produce a value")
		end
		local variable = declare(state, name.text, node.kind)
		emit(state, node.kind .. " " .. variable.code .. " = " .. node.code .. ";")
	elseif consume(state, "return") then
		local next_token = peek(state)
		if next_token.kind == "eof" or next_token.text == "end" or next_token.text == "else"
			or next_token.text == "elseif" or next_token.text == ";" then
			if state.fn.kind ~= "void" then
				fail(state, token, "expected a return value")
			end
			emit(state, "return;")
		else
			local node = expression(state, 1)
			enforce(state, node, state.fn.kind, token)
			emit(state, "return " .. node.code .. ";")
		end
		return true
	elseif consume(state, "if") then
		local test = condition(state)
		expect(state, "then")
		emit(state, "if (" .. test .. ") {")
		local exits = nested(state)
		emit(state, "}")
		while consume(state, "elseif") do
			test = condition(state)
			expect(state, "then")
			emit(state, "else if (" .. test .. ") {")
			local branch = nested(state)
			exits = exits and branch
			emit(state, "}")
		end
		if consume(state, "else") then
			emit(state, "else {")
			local branch = nested(state)
			expect(state, "end")
			emit(state, "}")
			return exits and branch
		end
		expect(state, "end")
	elseif consume(state, "while") then
		local test = condition(state)
		expect(state, "do")
		emit(state, "while (" .. test .. ") {")
		state.loops = state.loops + 1
		nested(state)
		state.loops = state.loops - 1
		expect(state, "end")
		emit(state, "}")
	elseif consume(state, "break") then
		if state.loops == 0 then
			fail(state, token, "break is outside a lowered loop")
		end
		emit(state, "break;")
	elseif consume(state, "do") then
		emit(state, "{")
		local exits = nested(state)
		expect(state, "end")
		emit(state, "}")
		return exits
	elseif consume(state, ";") then
		return false
	elseif frontend.identifier(token) then
		state.i = state.i + 1
		if consume(state, "=") then
			local variable = lookup(state, token.text)
			if not variable then
				fail(state, token, "assignment needs an existing typed local")
			end
			local node = expression(state, 1)
			enforce(state, node, variable.kind, token)
			emit(state, variable.code .. " = " .. node.code .. ";")
		else
			local call = named(state, token)
			if not call.call then
				fail(state, token, "statement must call a declared function")
			end
			emit(state, call.code .. ";")
		end
	else
		fail(state, token, "unsupported Lua statement near '" .. token.text .. "'")
	end
	return false
end

block = function(state)
	local exits = false
	while true do
		local token = peek(state)
		if token.kind == "eof" or token.text == "end" or token.text == "else" or token.text == "elseif" then
			return exits
		end
		local last = statement(state)
		exits = exits or last
	end
end

local function translate(module)
	local state = {
		module = module, file = module.file, tokens = module.tokens, i = 1,
		scopes = {}, functions = {}, lines = {}, variable = 0, depth = 0, loops = 0,
	}
	state.lines[1] = [[
uint64 lua_unsigned(int64 value) {
	if (value < 0i64)
		return 0x8000000000000000u64 + cast<uint64>(value + 9223372036854775807i64 + 1i64);
	return cast<uint64>(value);
}
int64 lua_signed(uint64 value) {
	if (value >= 0x8000000000000000u64)
		return cast<int64>(value - 0x8000000000000000u64) - 9223372036854775807i64 - 1i64;
	return cast<int64>(value);
}
]]
	for _, fn in ipairs(module.functions) do
		local token = peek(state)
		while state.i < fn.first and consume(state, ";") do
			token = peek(state)
		end
		if module.export_table and not state.module_declaration and state.i < fn.first
			and state.tokens[state.i].text == "local" then
			expect(state, "local")
			reject_environment(state, expect(state, module.export_table))
			expect(state, "=")
			expect(state, "{")
			expect(state, "}")
			consume(state, ";")
			peek(state)
			state.module_declaration = fn.first
		end
		if state.i ~= fn.first then
			fail(state, token, "unsupported top-level Lua statement")
		end
		if fn.method or (fn.owner and (not state.module_declaration or fn.owner ~= module.export_table)) then
			fail(state, fn.token, "typed lowering supports free functions and module table functions")
		end
		reject_environment(state, fn.token)
		local key = fn.owner and fn.owner .. "." .. fn.name or fn.name
		if state.functions[key] then
			fail(state, fn.token, "duplicate lowered function '" .. key .. "'")
		end
		fn.kind = target_type(state, fn.result, fn.token)
		fn.target = (fn.owner and "lua_module_" or "lua_function_") .. fn.name
		local seen = {}
		for _, parameter in ipairs(fn.params) do
			reject_environment(state, parameter.token)
			if seen[parameter.name] or parameter.name == module.export_table then
				fail(state, parameter.token, "duplicate parameter or shadowed module table")
			end
			seen[parameter.name] = true
			parameter.kind = target_type(state, parameter.type, parameter.token)
		end
		if not fn.owner and fn.name == module.export_table then
			fail(state, fn.token, "module table name is already used")
		end
		state.functions[key] = fn
		state.i = fn.last + 1
	end
	while consume(state, ";") do
	end
	if module.export_table then
		expect(state, "return")
		expect(state, module.export_table)
		consume(state, ";")
	end
	if peek(state).kind ~= "eof" then
		fail(state, peek(state), "unsupported top-level Lua statement")
	end
	if #module.functions == 0 then
		fail(state, peek(state), "no lowerable Lua functions")
	end

	for _, fn in ipairs(module.functions) do
		state.fn, state.i, state.scopes = fn, fn.body, { {} }
		local args = {}
		for i, parameter in ipairs(fn.params) do
			local local_var = declare(state, parameter.name, parameter.kind)
			args[i] = parameter.kind .. " " .. local_var.code
		end
		state.lines[#state.lines + 1] = fn.kind .. " " .. fn.target .. "(" .. table.concat(args, ", ") .. ") {"
		local exits = block(state)
		if state.i ~= fn.last then
			fail(state, peek(state), "unsupported function body")
		end
		if fn.kind ~= "void" and not exits then
			fail(state, fn.token, "function may exit without returning a value")
		end
		state.lines[#state.lines + 1] = "}"
	end

	local main = state.functions[module.export_table and module.export_table .. ".main" or "main"]
	if main then
		if #main.params ~= 0 or (main.kind ~= "void" and main.kind ~= "int64") then
			fail(state, main.token, "main must take no arguments and return integer or void")
		end
		local call = main.target .. "()"
		local tail = main.kind == "void" and call .. ";" or "return cast<int>(" .. call .. ");"
		state.lines[#state.lines + 1] = (main.kind == "void" and "void" or "int") .. " main() { " .. tail .. " }"
	end
	return table.concat(state.lines, "\n") .. "\n"
end

function M.transpile(text, path)
	if _VERSION ~= "Lua 5.4" or string.packsize("j") ~= 8 or string.packsize("n") ~= 8 then
		return nil, {
			file = path or "input.lua", line = 1, column = 1,
			message = "typed Lua lowering requires Lua 5.4 with 64-bit integers and double-precision numbers",
		}
	end
	local module, diagnostic = frontend.parse(text, path)
	if not module then
		return nil, diagnostic
	end
	local ok, source = pcall(translate, module)
	if ok then
		return source
	end
	if type(source) == "table" and source.message then
		return nil, source
	end
	error(source, 0)
end

return M
