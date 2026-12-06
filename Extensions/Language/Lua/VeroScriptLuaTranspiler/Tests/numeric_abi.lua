-- SPDX-FileCopyrightText: VanstySanic
-- SPDX-License-Identifier: MIT

package.path = assert(arg[1]) .. "/?.lua;" .. package.path
local transpiler = require("veroscript_tools.transpiler")
local input = "---@return integer\nfunction sum() return 2147483647 + 1 end"
local source, diagnostic = transpiler.transpile(input, "numeric-abi.lua")
local compatible = _VERSION == "Lua 5.4" and string.packsize("j") == 8 and string.packsize("n") == 8
if compatible then
	assert(source, diagnostic and diagnostic.message)
else
	assert(not source and diagnostic.file == "numeric-abi.lua" and diagnostic.line == 1)
	assert(diagnostic.message:find("64-bit integers and double-precision numbers", 1, true))
end
