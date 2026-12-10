// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

// two_level_const.vs - two-level const handles, null literal, shared/handle forwarding, weak<const C>, and const_cast.

class Counter
{
public:
	Counter(int initial)
	{
		value = initial;
	}

	void set(int next)
	{
		value = next;
	}

	int read() const
	{
		return value;
	}

	int value = 0;
};

int read_ref(const Counter const& item)
{
	return item.read();
}

void main()
{
	Counter owner = Counter(10);
	Counter const fixedSlot = owner;
	fixedSlot.set(11);
	Counter writableCopy = const_cast<Counter>(fixedSlot);
	writableCopy.set(12);

	const Counter view = writableCopy;
	const Counter const fixedView = view;
	print("refs={} {}", read_ref(ref view), fixedView.read());

	array<const Counter> views = {owner};
	print("array={}", views[0].read());

	shared<const Counter> box = shared<const Counter>(owner);
	const Counter& payloadSlot = box.get();
	payloadSlot = view;
	print("shared={} same={}", box.read(), box.read() == box.value.read());

	handle<const Counter> sameBox = cast<handle<const Counter>>(box);
	shared<const Counter> separateBox = shared<const Counter>(box.value);
	print("identity={} {}", sameBox == box, separateBox != box);

	weak<Counter> weakMutable = owner;
	weak<const Counter> weakConst = weakMutable;
	const Counter locked = weakConst.lock();
	if (locked != null)
	{
		print("locked={}", locked.read());
	}
}
