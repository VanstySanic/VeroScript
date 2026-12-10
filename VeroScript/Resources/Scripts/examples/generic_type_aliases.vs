// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

// generic_type_aliases.vs - generic 'using' and 'typedef Type Alias;' declarations with defaults and deduction.

template<T, U>
struct Duo
{
	Duo(T a, U b)
	{
		first = a;
		second = b;
	}

	T first;
	U second;
};

template<T>
using IntPair = Duo<T, int>;

template<T>
typedef std::array<T> ItemList;

template<T = int, U = string>
using DefaultPair = Duo<T, U>;

typedef Duo<int, int> IntDuo;

template<T>
T read_first(IntPair<T> pair)
{
	return pair.first;
}

void main()
{
	IntPair<string> tagged = IntPair<string>("score", 95);
	print("deduced={} second={}", read_first(tagged), tagged.second);

	ItemList<int> items = {1, 2, 3};
	print("items={}", len(items));

	DefaultPair<> defaults = DefaultPair<>(7, "ok");
	print("defaults={} {}", defaults.first, defaults.second);

	IntDuo coords = IntDuo(4, 8);
	print("coords={},{}", coords.first, coords.second);
}
