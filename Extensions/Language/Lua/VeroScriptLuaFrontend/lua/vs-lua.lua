-- SPDX-FileCopyrightText: VanstySanic
-- SPDX-License-Identifier: MIT

local root = arg[0]:match("^(.*[/\\])") or "./"
package.path = root .. "?.lua;" .. package.path
local frontend = require("veroscript_tools.frontend")

local function run()
	local action, path, output = arg[1], arg[2], arg[3]
	if action == "--version" and not path then
		io.write(frontend.version, "\n")
		return
	end
	if not path or arg[4] or (action ~= "check" and action ~= "transpile" and action ~= "bindgen")
		or (action == "check" and output) then
		error("usage: lua vs-lua.lua check <input.lua> | {transpile|bindgen} <input.lua> [output]", 0)
	end
	if output == path then
		error("output would replace the input Lua file", 0)
	end
	local file <close> = assert(io.open(path, "rb"))
	local source = assert(file:read("a"))
	local result, diagnostic
	if action == "check" then
		result, diagnostic = frontend.parse(source, path)
	elseif action == "transpile" then
		result, diagnostic = require("veroscript_tools.transpiler").transpile(source, path)
	else
		result, diagnostic = require("veroscript_tools.bindgen").generate(source, path)
	end
	if not result then
		error(frontend.format(diagnostic), 0)
	end
	if action ~= "check" then
		if not output then
			assert(io.write(result))
		else
			-- Protect an input reached through a different spelling or filesystem link.
			do
				local existing <close> = io.open(output, "rb")
				if existing and (existing:read(#source + 1) or "") == source then
					error("output contains the input Lua source", 0)
				end
			end
			local target <close> = assert(io.open(output, "wb"))
			assert(target:write(result))
			assert(target:close())
		end
	end
end

local ok, failure = pcall(run)
if not ok then
	io.stderr:write(tostring(failure), "\n")
	os.exit(1)
end
