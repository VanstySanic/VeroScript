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
	print(sum(10));
	return 0;
}
