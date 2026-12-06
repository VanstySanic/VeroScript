-- SPDX-FileCopyrightText: VanstySanic
-- SPDX-License-Identifier: MIT

local path = assert(package.searchpath("veroscript", package.cpath))
local directory = path:match("^(.*[/\\])") or "./"

local function exists(name)
	local file = io.open(name, "rb")
	if not file then
		return false
	end
	file:close()
	return true
end

if package.config:sub(1, 1) == "\\" then
	-- Load packaged dependencies by their full paths, without modifying PATH.
	for _, name in ipairs({
		"vcruntime140.dll", "vcruntime140_1.dll",
		"msvcp140.dll", "msvcp140_1.dll", "msvcp140_2.dll",
		"msvcp140_atomic_wait.dll", "msvcp140_codecvt_ids.dll", "concrt140.dll",
		"VeroScriptInterop.dll",
	}) do
		local file = directory .. name
		if exists(file) then
			assert(package.loadlib(file, "*"))
		end
	end
end

local module = assert(package.loadlib(path, "luaopen_veroscript"))()
local localization = directory .. "localization"
if exists(localization .. "/en-US/runtime.json") then
	module._merge_catalogs(localization)
end
module._merge_catalogs = nil
local stdlib = directory .. "stdlib"
if exists(stdlib .. "/concurrent.vs") then
	local new = module.new
	module.new = function(options)
		return new(options, stdlib)
	end
end

return module
