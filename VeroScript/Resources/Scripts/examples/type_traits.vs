// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

// type_traits.vs - std::traits queries/transforms, variadic packs & folds, designated initializers, decltype, generic lambdas, if-initializers, and structured bindings.

import "traits.vs";

struct Point
{
	int x = 0;
	int y = 0;
};

struct ExplicitBox
{
	int value;

	explicit ExplicitBox(int initial)
	{
		value = initial;
	}
};

template<typename... Ts>
int sum_pack(Ts... values)
{
	assert(sizeof...(Ts) == 3);
	return (0 + ... + values);
}

int main()
{
	const int base = 4;
	using BaseRef = decltype((base));
	using CleanBase = std::traits::remove_cvref_t<BaseRef>;

	assert(std::traits::is_const<const int>());
	assert(!std::traits::is_const<int>());
	assert(std::traits::is_reference<BaseRef>());
	assert(!std::traits::is_reference<CleanBase>());
	assert(std::traits::is_same<CleanBase, int>());
	assert(std::traits::is_constructible<ExplicitBox, int>());
	assert(!std::traits::is_constructible<ExplicitBox>());

	Point origin = {.x = 4, .y = 5};
	auto [x, y] = origin;
	decltype(origin.x) offset = 0;

	auto scale = [](auto value, auto factor)
	{
		return value * factor;
	};

	if (auto total = sum_pack(x, y, scale(3, base)); total == 21)
	{
		offset = total;
	}

	assert(offset == 21);
	print("type traits: ok");
	return 0;
}
