// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT
int sum(int n)
{
	int total = 0;
	for (int i = 0; i < n; ++i) total += i;
	return total;
}
int main()
{
	org::veroscript::tests::AotHost instance = org::veroscript::tests::AotHost(sum(10));
	org::veroscript::tests::AotHost alias = instance.advance(2);
	if (instance != alias) return 1;
	print(alias.value);
	return 0;
}
