// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

// definite_assignment.vs - deferred local initialization, constant branches, and struct first-init.

struct Record
{
	Record(int v)
	{
		value = v;
	}

	Record(const Record& other)
	{
		value = other.value;
		copyCount++;
	}

	Record& operator=(const Record& other)
	{
		value = other.value;
		assignCount++;
		return this;
	}

	int value = 0;
};

int copyCount = 0;
int assignCount = 0;

constexpr bool AlwaysTrue = true;

int select_branch(bool flag)
{
	int result;
	if (flag)
	{
		result = 10;
	}
	else
	{
		result = 20;
	}
	return result;
}

int constant_branch()
{
	int value;
	if (AlwaysTrue && (1 == 1))
	{
		value = 42;
	}
	return value;
}

int conditional_struct_init(bool preinit)
{
	Record first = Record(3);
	Record second = Record(9);
	Record slot;
	if (preinit)
	{
		slot = first;
	}
	slot = second;
	return slot.value;
}

void main()
{
	print("branch={}", select_branch(true));
	print("const={}", constant_branch());

	copyCount = 0;
	assignCount = 0;
	int fresh = conditional_struct_init(false);
	print("fresh={} copy={} assign={}", fresh, copyCount, assignCount);

	copyCount = 0;
	assignCount = 0;
	int overwritten = conditional_struct_init(true);
	print("overwritten={} copy={} assign={}", overwritten, copyCount, assignCount);
}
