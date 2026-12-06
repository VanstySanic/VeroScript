-- SPDX-FileCopyrightText: VanstySanic
-- SPDX-License-Identifier: MIT

local Api = {}

---@class Counter
---@field value int
---@field readonly tag string
local Counter = {}
Counter.__index = Counter
Api.Counter = Counter

---@param initial int
---@return Counter
function Counter.new(initial)
	return setmetatable({ value = initial, tag = "lua" }, Counter)
end

---@param delta int
---@return int
function Counter:add(delta)
	self.value = self.value + delta
	return self.value
end

---@param value int
---@return int
function Counter.twice(value)
	return 2 * value
end

---@param lhs int
---@param rhs int
---@return int
function Api.sum(lhs, rhs)
	return lhs + rhs
end

---@param obj Counter
---@return int
function Api.observe(obj)
	return obj.value
end

---@param items array<integer>
---@return array<integer>
function Api.add_array(items)
	return { items[1], items[2], items[1] + items[2] }
end

---@param items map<string,array<int>>
---@return map<string,array<int>>
function Api.add_map(items)
	assert(#items == 1 and items[1][1] == "one")
	return { { "one", { items[1][2][1], 38 } } }
end

---@param items set<int>
---@return set<int>
function Api.add_set(items)
	assert(#items == 2)
	items[#items + 1] = 5
	return items
end

---@return Counter
function Api.no_counter()
	return nil
end

---@return array<Counter>
function Api.counter_aliases()
	local instance = Counter.new(31)
	return { instance, instance }
end

---@param items array<Counter>
---@return array<Counter>
function Api.reorder_counters(items)
	return { items[2], items[1], items[2] }
end

return Api
