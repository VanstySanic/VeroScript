-- SPDX-FileCopyrightText: VanstySanic
-- SPDX-License-Identifier: MIT

local frontend = require("veroscript_tools.frontend")
local M = {}

local function resolve(module, spec, token)
	if not spec then
		frontend.fail(module, token, "exported Lua parameters require a param annotation")
	end
	if spec.class and not module.classes[spec.name] then
		frontend.fail(module, token, "unknown host class '" .. spec.name .. "'")
	end
	for _, argument in ipairs(spec.arguments or {}) do
		resolve(module, argument, token)
	end
	return spec
end

local function signature(module, decl, kind)
	local args = {}
	for _, arg in ipairs(decl.params) do
		args[#args + 1] = resolve(module, arg.type, arg.token)
	end
	return { name = decl.name, kind = kind, args = args, result = resolve(module, decl.result, decl.token) }
end

local function plan(module)
	local result = { version = frontend.version, classes = {}, functions = {} }
	local names = {}
	for name in pairs(module.classes) do
		names[#names + 1] = name
	end
	table.sort(names)
	for _, name in ipairs(names) do
		local source = module.classes[name]
		local class = { name = name, fields = {}, methods = {} }
		local members = {}
		for _, field in ipairs(source.fields) do
			class.fields[#class.fields + 1] = {
				name = field.name, type = resolve(module, field.type, field.token), readonly = field.readonly,
			}
			members[field.name] = true
		end
		for _, decl in ipairs(source.methods) do
			if decl.annotated then
				local kind = decl.method and "method" or (decl.name == "new" and "constructor" or "static_method")
				if members[decl.name] then
					frontend.fail(module, decl.token, "duplicate Lua class member")
				end
				members[decl.name] = true
				local member = signature(module, decl, kind)
				if kind == "constructor" and (not member.result.class or member.result.name ~= name) then
					frontend.fail(module, decl.token, "constructor return annotation must name its class")
				end
				class.methods[#class.methods + 1] = member
			end
		end
		result.classes[#result.classes + 1] = class
	end
	local funcs = {}
	for _, decl in ipairs(module.functions) do
		local exported = decl.owner == module.export_table and not decl.local_function
		if exported and decl.annotated then
			if decl.method then
				frontend.fail(module, decl.token, "module functions must use dot syntax")
			end
			if funcs[decl.name] then
				frontend.fail(module, decl.token, "duplicate exported Lua function")
			end
			funcs[decl.name] = true
			result.functions[#result.functions + 1] = signature(module, decl, "function")
		end
	end
	return result
end

function M.catalog(source, path)
	local module, diagnostic = frontend.parse(source, path)
	if not module then
		return nil, diagnostic
	end
	local ok, result = pcall(plan, module)
	if ok then
		return result
	end
	if type(result) == "table" and result.message then
		return nil, result
	end
	error(result, 0)
end

local function serialize(value)
	if type(value) ~= "table" then
		return ("%q"):format(value)
	end
	local names, entries = {}, {}
	for key in pairs(value) do
		names[#names + 1] = key
	end
	table.sort(names)
	for _, key in ipairs(names) do
		entries[#entries + 1] = ("[%s]=%s"):format(serialize(key), serialize(value[key]))
	end
	return "{" .. table.concat(entries, ",") .. "}"
end

function M.generate(source, path)
	local catalog, diagnostic = M.catalog(source, path)
	if not catalog then
		return nil, diagnostic
	end
	return "return function(session, exports, runtime)\n\treturn require('veroscript_tools.bindgen').bind(session, exports, "
		.. serialize(catalog) .. ", runtime)\nend\n"
end

local function native_type(spec)
	if spec.class then
		return { type = "object", name = spec.name }
	end
	if not spec.arguments then
		return spec.name
	end
	local args = {}
	for index, argument in ipairs(spec.arguments) do
		args[index] = native_type(argument)
	end
	return { type = spec.name, arguments = args }
end

local function runtime(context)
	if not context.runtime then
		context.runtime = require("veroscript")
	end
	return context.runtime
end

local function is_value(value)
	return type(value) == "userdata" and getmetatable(value) == "veroscript.Value"
end

local function dense_length(value)
	assert(type(value) == "table", "Lua container result must be a dense table or VeroScript value")
	local count, length = 0, rawlen(value)
	for key in next, value do
		assert(math.type(key) == "integer" and key >= 1 and key <= length, "expected a dense Lua sequence")
		count = count + 1
	end
	assert(count == length, "expected a dense Lua sequence")
	return length
end

local function class_aliases(aliases, spec)
	local entries = aliases[spec.name]
	if not entries then
		entries = {}
		aliases[spec.name] = entries
	end
	return entries
end

local incoming
local function incoming_element(context, spec, value, aliases)
	if value == nil then
		-- A Lua sequence cannot contain nil. Keep null elements as explicit values.
		return runtime(context).value(nil)
	end
	return incoming(context, spec, value, aliases)
end

incoming = function(context, spec, value, aliases)
	if spec.class and value ~= nil then
		local instance = context.classes[spec.name]:instance(value)
		if aliases then
			local entries = class_aliases(aliases, spec)
			entries[instance] = entries[instance] or value
		end
		return instance
	end
	if not spec.arguments then
		return value
	end

	local result = {}
	if spec.name == "map" then
		for i, pair in ipairs(value:entries()) do
			result[i] = {
				incoming_element(context, spec.arguments[1], pair[1], aliases),
				incoming_element(context, spec.arguments[2], pair[2], aliases),
			}
		end
	elseif spec.name == "set" then
		for i, item in ipairs(value:elements()) do
			result[i] = incoming_element(context, spec.arguments[1], item, aliases)
		end
	else
		for i = 1, value:count() do
			result[i] = incoming_element(context, spec.arguments[1], value:at(i), aliases)
		end
	end
	return result
end

local function outgoing(context, spec, value, aliases)
	if is_value(value) then
		return value
	end
	if spec.class then
		if value == nil then
			return nil
		end
		local entries = class_aliases(aliases, spec)
		local wrapped = entries[value]
		if not wrapped then
			wrapped = context.classes[spec.name]:wrap(value)
			entries[value] = wrapped
		end
		return wrapped
	end
	if not spec.arguments then
		return value
	end

	local length = dense_length(value)
	local types, packed = spec.arguments, {}
	if spec.name == "map" then
		for i = 1, length do
			local pair = rawget(value, i)
			assert(dense_length(pair) == 2, "Lua map results are a sequence of { key, value } pairs")
			packed[i] = {
				outgoing(context, types[1], rawget(pair, 1), aliases),
				outgoing(context, types[2], rawget(pair, 2), aliases),
			}
		end
		return runtime(context).map(frontend.type_name(types[1]), frontend.type_name(types[2]), packed)
	end
	for i = 1, length do
		packed[i] = outgoing(context, types[1], rawget(value, i), aliases)
	end
	return runtime(context)[spec.name](frontend.type_name(types[1]), packed)
end

local function contains_class(spec)
	if spec.class then
		return true
	end
	for _, argument in ipairs(spec.arguments or {}) do
		if contains_class(argument) then
			return true
		end
	end
	return false
end

local function callback(context, fn, invoke)
	local preserve_identity = fn.kind ~= "constructor" and contains_class(fn.result)
	local function read_args(aliases, ...)
		local args = table.pack(...)
		for i, spec in ipairs(fn.args) do
			args[i] = incoming(context, spec, args[i], aliases)
		end
		return table.unpack(args, 1, args.n)
	end
	if fn.kind == "method" then
		return function(_, self, ...)
			local aliases = preserve_identity and {} or nil
			local returned = invoke(self, read_args(aliases, ...))
			return outgoing(context, fn.result, returned, aliases)
		end
	end
	return function(_, ...)
		local aliases = preserve_identity and {} or nil
		local returned = invoke(read_args(aliases, ...))
		if fn.kind == "constructor" then
			return returned
		end
		return outgoing(context, fn.result, returned, aliases)
	end
end

local function arguments(fn)
	local args = {}
	for i, spec in ipairs(fn.args) do
		args[i] = native_type(spec)
	end
	return args
end

function M.bind(session, exports, catalog, lua_runtime)
	assert(type(exports) == "table", "Lua binding exports must be a table")
	assert(catalog.version == frontend.version, "Lua binding catalog version mismatch")
	local classes, members = {}, {}
	local context = { classes = classes, runtime = lua_runtime }
	local functions = {}
	-- Resolve every generated entry before changing the session's registry.
	for i, spec in ipairs(catalog.classes) do
		local class_table = exports[spec.name]
		assert(type(class_table) == "table", "missing Lua class " .. spec.name)
		members[i] = {}
		for j, method in ipairs(spec.methods) do
			local fn = class_table[method.name]
			assert(type(fn) == "function", "missing Lua member " .. spec.name .. "." .. method.name)
			members[i][j] = fn
		end
	end
	for i, fn in ipairs(catalog.functions) do
		functions[i] = exports[fn.name]
		assert(type(functions[i]) == "function", "missing Lua function " .. fn.name)
	end
	for _, spec in ipairs(catalog.classes) do
		classes[spec.name] = session:register_class(spec.name)
	end
	for i, spec in ipairs(catalog.classes) do
		local class = classes[spec.name]
		for j, method in ipairs(spec.methods) do
			local fn = callback(context, method, members[i][j])
			if method.kind == "constructor" then
				class:constructor(arguments(method), fn)
			else
				class[method.kind](class, method.name, native_type(method.result), arguments(method), fn)
			end
		end
		for _, field in ipairs(spec.fields) do
			class:getter(field.name, native_type(field.type), {}, function(_, self)
				return outgoing(context, field.type, self[field.name], {})
			end)
			if not field.readonly then
				class:setter(field.name, "void", { native_type(field.type) }, function(_, self, value)
					self[field.name] = incoming(context, field.type, value)
				end)
			end
		end
	end
	for i, fn in ipairs(catalog.functions) do
		session:register_function(fn.name, native_type(fn.result), arguments(fn), callback(context, fn, functions[i]))
	end
	return classes
end

return M
