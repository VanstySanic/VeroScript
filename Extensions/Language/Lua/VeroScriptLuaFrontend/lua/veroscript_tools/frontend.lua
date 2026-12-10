-- SPDX-FileCopyrightText: VanstySanic
-- SPDX-License-Identifier: MIT

local M = { version = "0.5.1" }

local function fault(state, token, message)
	error({ file = state.file, line = token.line, column = token.column, message = message }, 0)
end

M.fail = fault

function M.format(diagnostic)
	return ("%s:%d:%d: %s"):format(diagnostic.file, diagnostic.line, diagnostic.column, diagnostic.message)
end

local function lex(state, source)
	local tokens, pos, line, col = {}, 1, 1, 1
	local function advance(end_pos, kind)
		local text = source:sub(pos, end_pos - 1)
		if kind then
			tokens[#tokens + 1] = { text = text, kind = kind, line = line, column = col }
		end
		local last
		for newline in text:gmatch("()\n") do
			line, last = line + 1, newline
		end
		col = last and #text - last + 1 or col + #text
		pos = end_pos
	end
	local function long_bracket(start)
		local eq, first = source:match("^%[(=*)%[()", start)
		if not eq then
			return
		end
		local _, last = source:find("]" .. eq .. "]", first, true)
		return last + 1
	end
	while pos <= #source do
		local ch = source:sub(pos, pos)
		if ch:match("%s") then
			advance(source:match("^%s+()", pos))
		elseif source:sub(pos, pos + 1) == "--" then
			local end_pos = long_bracket(pos + 2) or source:find("\n", pos, true) or #source + 1
			local kind = source:sub(pos, pos + 3) == "---@" and "annotation" or nil
			advance(end_pos, kind)
		elseif ch == "'" or ch == '"' then
			local finish = pos + 1
			while source:sub(finish, finish) ~= ch do
				local c = source:sub(finish, finish)
				if c == "" then
					fault(state, { line = line, column = col }, "unfinished string")
				end
				if c == "\\" then
					finish = finish + 1
					if source:sub(finish, finish) == "z" then
						finish = source:match("^z%s*()", finish) - 1
					end
				end
				finish = finish + 1
			end
			advance(finish + 1, "string")
		elseif ch == "[" and long_bracket(pos) then
			advance(long_bracket(pos), "string")
		elseif ch:match("[%a_]") then
			advance(source:match("^[%w_]+()", pos), "word")
		elseif ch:match("%d") or (ch == "." and source:sub(pos + 1, pos + 1):match("%d")) then
			local finish, hex = pos, source:sub(pos, pos + 1):lower() == "0x"
			if hex then
				finish = pos + 2
			end
			local digit = hex and "[%da-fA-F.]" or "[%d.]"
			while source:sub(finish, finish):match(digit) do
				finish = finish + 1
			end
			if source:sub(finish, finish):match(hex and "[pP]" or "[eE]") then
				finish = finish + 1
				if source:sub(finish, finish):match("[+-]") then
					finish = finish + 1
				end
				while source:sub(finish, finish):match("%d") do
					finish = finish + 1
				end
			end
			advance(finish, "number")
		else
			local pair = source:sub(pos, pos + 1)
			if source:sub(pos, pos + 2) == "..." then
				advance(pos + 3, "symbol")
			elseif pair == "==" or pair == "~=" or pair == "<=" or pair == ">=" or pair == ".."
				or pair == "//" or pair == "::" or pair == "<<" or pair == ">>" then
				advance(pos + 2, "symbol")
			else
				advance(pos + 1, "symbol")
			end
		end
	end
	tokens[#tokens + 1] = { text = "<eof>", kind = "eof", line = line, column = col }
	return tokens
end

local scalars = {
	integer = "int64", number = "double", boolean = "bool",
	int = "int", int32 = "int", int64 = "int64", uint = "uint", uint32 = "uint",
	uint64 = "uint64", int8 = "int8", uint8 = "uint8", int16 = "int16", uint16 = "uint16",
	double = "double", float = "float", bool = "bool", string = "string", void = "void",
}
local containers = { array = 1, map = 2, set = 1 }
local keywords = {}
for word in ("and break do else elseif end false for function goto if in local nil not or repeat return then true until while"):gmatch("%w+") do
	keywords[word] = true
end

function M.identifier(token)
	return token and token.kind == "word" and not keywords[token.text]
end

local function type_spec(state, token, text)
	local pos = 1
	local function type_at(depth)
		if depth > 16 then
			fault(state, token, "type nesting limit exceeded")
		end
		local name, finish = text:match("^%s*([%a_][%w_]*)()", pos)
		if not name then
			fault(state, token, "expected a VeroScript binding type")
		end
		pos = text:match("^%s*()", finish)
		if not containers[name] then
			return { name = scalars[name] or name, class = not scalars[name] or nil }
		end
		if text:sub(pos, pos) ~= "<" then
			fault(state, token, "container type needs arguments")
		end
		pos = pos + 1
		local arguments = {}
		for index = 1, containers[name] do
			arguments[index] = type_at(depth + 1)
			if arguments[index].name == "void" then
				fault(state, token, "void container element")
			end
			local delimiter = index == containers[name] and ">" or ","
			if text:sub(pos, pos) ~= delimiter then
				fault(state, token, "expected '" .. delimiter .. "'")
			end
			pos = text:match("^%s*()", pos + 1)
		end
		return { name = name, arguments = arguments }
	end
	local result = type_at(1)
	if pos <= #text then
		fault(state, token, "unexpected text in binding type")
	end
	return result
end

function M.type_name(spec)
	if not spec.arguments then
		return spec.name
	end
	local arguments = {}
	for i, argument in ipairs(spec.arguments) do
		arguments[i] = M.type_name(argument)
	end
	return spec.name .. "<" .. table.concat(arguments, ",") .. ">"
end

local open_block = { ["function"] = true, ["if"] = true, ["do"] = true, ["repeat"] = true }
local close_block = { ["end"] = true, ["until"] = true }

local function block_end(tokens, start)
	local depth = 1
	for index = start, #tokens do
		local token = tokens[index]
		if token.kind == "word" then
			if open_block[token.text] then
				depth = depth + 1
			end
			if close_block[token.text] then
				depth = depth - 1
			end
			if depth == 0 then
				return index
			end
		end
	end
end

local function next_code(tokens, index)
	repeat
		index = index + 1
	until tokens[index].kind ~= "annotation"
	return index
end

local function declaration(state, tokens, first, annotations, local_start)
	local cursor = next_code(tokens, first)
	local token = tokens[cursor]
	if not M.identifier(token) then
		return
	end
	local name, owner, method = token.text
	cursor = next_code(tokens, cursor)
	if tokens[cursor].text == "." or tokens[cursor].text == ":" then
		method = tokens[cursor].text == ":"
		owner = name
		cursor = next_code(tokens, cursor)
		name = tokens[cursor].text
		cursor = next_code(tokens, cursor)
	end
	-- Deeper qualified declarations can remain implementation details of a module.
	if tokens[cursor].text ~= "(" then
		return
	end
	cursor = next_code(tokens, cursor)
	local params, by_name, result, annotated = {}, {}, nil, false
	for _, annotation in ipairs(annotations) do
		local tag, rest = annotation.text:match("^---@(%w+)%s*(.-)%s*$")
		if tag == "param" then
			annotated = true
			local parameter, spelling = rest:match("^([%a_][%w_]*)%s+(.+)$")
			if not parameter or by_name[parameter] then
				fault(state, annotation, "invalid or duplicate param annotation")
			end
			local spec = type_spec(state, annotation, spelling)
			if spec.name == "void" then
				fault(state, annotation, "parameter cannot be void")
			end
			by_name[parameter] = spec
		elseif tag == "class" or tag == "field" then
			fault(state, annotation, "class and field annotations attach to a class table")
		elseif tag == "return" then
			annotated = true
			if result then
				fault(state, annotation, "duplicate return annotation")
			end
			result = type_spec(state, annotation, rest)
		end
	end
	while tokens[cursor].text ~= ")" do
		local parameter = tokens[cursor]
		if parameter.kind == "eof" then
			fault(state, token, "unfinished parameter list")
		end
		if parameter.text ~= "," then
			if not M.identifier(parameter) then
				if annotated then
					fault(state, parameter, "variadic bindings are unsupported")
				end
			end
			params[#params + 1] = { name = parameter.text, type = by_name[parameter.text], token = parameter }
			by_name[parameter.text] = nil
		end
		cursor = next_code(tokens, cursor)
	end
	if next(by_name) then
		fault(state, token, "param annotation does not match the declaration")
	end
	local last = block_end(tokens, cursor + 1)
	if not last then
		fault(state, token, "unfinished function body")
	end
	return {
		name = name, owner = owner, method = method, local_function = local_start ~= nil,
		params = params, result = result or { name = "void" }, annotated = annotated,
		first = local_start or first, body = cursor + 1, last = last, token = token,
	}
end

local function parse(state, source)
	-- PUC Lua owns the syntax check. Compilation in text mode does not evaluate the chunk.
	local chunk, syntax = load(source, "=" .. state.file, "t", {})
	if not chunk then
		local line, message = syntax:match(":(%d+): (.*)$")
		fault(state, { line = tonumber(line) or 1, column = 1 }, message or syntax)
	end
	local tokens = lex(state, source)
	local module = { file = state.file, tokens = tokens, functions = {}, classes = {} }
	local pending, depth, index = {}, 0, 1
	while index < #tokens do
		local token = tokens[index]
		local value = token.text
		if token.kind == "annotation" and depth == 0 then
			pending[#pending + 1] = token
		elseif token.kind == "word" then
			local local_function = value == "local" and next_code(tokens, index) or nil
			if local_function and tokens[local_function].text ~= "function" then
				local_function = nil
			end
			if depth == 0 and (value == "function" or local_function) then
				local first = local_function or index
				local fn = declaration(state, tokens, first, pending, local_function and index)
				if fn then
					module.functions[#module.functions + 1] = fn
					index = fn.last
				else
					depth = depth + 1
					index = first
				end
			else
				if depth == 0 then
					if value == "return" and M.identifier(tokens[index + 1]) then
						local trailing = index + 2
						if tokens[trailing].text == ";" then
							trailing = trailing + 1
						end
						while tokens[trailing].kind == "annotation" do
							trailing = trailing + 1
						end
						if tokens[trailing].kind == "eof" then
							module.export_table = tokens[index + 1].text
						end
					end
					for _, annotation in ipairs(pending) do
						local class_name = annotation.text:match("^---@class%s+([%a_][%w_]*)%s*$")
						if annotation.text:match("^---@class%f[%W]") and not class_name then
							fault(state, annotation, "expected a class name without inheritance")
						end
						if class_name then
							local name = value == "local" and tokens[index + 1].text or value
							local assignment = index + (value == "local" and 2 or 1)
							if name ~= class_name or tokens[assignment].text ~= "=" or tokens[assignment + 1].text ~= "{" then
								fault(state, annotation, "class annotation must name the table declaration")
							end
							if module.classes[name] then
								fault(state, annotation, "duplicate class declaration")
							end
							local class = { name = name, token = annotation, fields = {}, methods = {} }
							local field_names = {}
							for _, field in ipairs(pending) do
								local spec = field.text:match("^---@field%s+(.+)%s*$")
								if spec then
									local rest = spec:match("^readonly%s+(.+)$")
									local field_name, spelling = (rest or spec):match("^([%a_][%w_]*)%s+(.+)$")
									if not field_name or field_names[field_name] then
										fault(state, field, "invalid or duplicate field annotation")
									end
									local kind = type_spec(state, field, spelling)
									if kind.name == "void" then
										fault(state, field, "field cannot be void")
									end
									field_names[field_name] = true
									class.fields[#class.fields + 1] = { name = field_name, type = kind, readonly = rest ~= nil, token = field }
								end
							end
							module.classes[name] = class
						end
					end
				end
				if open_block[value] then
					depth = depth + 1
				end
				if close_block[value] then
					depth = depth - 1
				end
			end
			pending = {}
		elseif token.kind ~= "annotation" then
			pending = {}
		end
		index = index + 1
	end
	for _, fn in ipairs(module.functions) do
		local class = module.classes[fn.owner]
		if class then
			class.methods[#class.methods + 1] = fn
		end
	end
	return module
end

local function normalize_newlines(run)
	local index, lines = 1, 0
	while index <= #run do
		local first, second = run:byte(index, index + 1)
		index = index + ((second and first ~= second) and 2 or 1)
		lines = lines + 1
	end
	return ("\n"):rep(lines)
end

function M.parse(source, filename)
	assert(type(source) == "string", "Lua source must be a string")
	assert(filename == nil or type(filename) == "string", "Lua source path must be a string")
	source = source:gsub("^\239\187\191", "", 1)
	if source:find("\r", 1, true) then
		source = source:gsub("[\r\n]+", normalize_newlines)
	end
	source = source:gsub("^#[^\n]*", "", 1)
	local state = { file = filename or "input.lua" }
	local ok, result = pcall(parse, state, source)
	if ok then
		return result
	end
	if type(result) == "table" and result.message then
		return nil, result
	end
	error(result, 0)
end

return M
