// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

int main()
{
	HostCounter item = HostCounter::Existing();
	item.Current = 9;
	int delta = 4;
	int value = item.Bump(ref delta);
	HostCounter result = HostCounter(value);
	if (!Scalar::HasHostEncoding()) return 6;
	return Scalar::Triple(result.Current);
}
