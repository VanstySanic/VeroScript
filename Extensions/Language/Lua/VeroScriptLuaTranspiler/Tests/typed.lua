-- SPDX-FileCopyrightText: VanstySanic
-- SPDX-License-Identifier: MIT

local M = {}

---@param n integer
---@return integer
local function fib(n)
	if n < 2 then
		return n
	end
	return fib(n - 1) + fib(n - 2)
end

---@return integer
function M.main()
	local n = 0
	while n < 10 do
		n = n + 1
	end
	do
		local n = n + 1
		if n ~= 11 then
			return 1
		end
	end
	if 0x7fffffffffffffff + 1 ~= 0x8000000000000000 then
		return 3
	end
	if fib(n) ~= 55 then
		return 2
	end
	return 0
end

return M
