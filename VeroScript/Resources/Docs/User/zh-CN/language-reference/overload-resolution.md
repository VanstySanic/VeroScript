# 重载解析

当同一作用域中存在多个同名函数、方法或运算符时，编译器会根据调用上下文选择唯一的可调用候选。

## 候选函数

重载解析首先根据名称和调用形式收集候选，然后检查：

- 参数数量是否匹配；
- 实参类型是否满足参数类型的转换规则；
- 引用绑定规则（`T&`、`const T&` 以及可选的显式 `&x` 标记）是否满足；
- 泛型类型/值参数是否能够推导，且所有 `where`、concept 简写与尾置 `requires` 约束是否满足；
- 默认参数是否能够补齐省略的位置。

返回类型通常不单独用于区分同名重载：

```VeroScript
int parse(int value)
{
	return value;
}

string parse(string value)
{
	return value;
}
```

提供实参时，编译器根据实参类型和可用转换选择更匹配的候选；如果没有候选或多个候选同样匹配，编译会报告诊断。

候选匹配会考虑隐式转换，包括兼容的数值转换和未标记为 `explicit` 的单值转换构造函数。`explicit` 构造函数不会参与普通赋值或参数转换；需要通过直接构造或 `cast<T>` 显式请求。编译器不会串联多个用户自定义转换。

## 引用参数

普通调用会自动绑定引用参数；显式 `&x` 实参要求目标为引用参数，并拒绝按值参数或临时值：

```VeroScript
void update(int& value)
{
	value = value + 1;
}

void update(const int& value)
{
	print(value);
}

int number = 1;
update(number); // 选择 int&（可写左值优先匹配 T& 而非 const T&）
```

多个可行重载采用 Pareto 支配规则两两比较：若某候选在所有参数上均不差于对方，且至少在一个参数上严格更优，则该候选胜出：

- **同型单参按值优先**：当单参位置存在同型精确匹配的 `f(T)` 与 `f(T&)`（或 `f(const T&)`）时，`f(x)` 优先选择按值 `f(T)`（临时值在 `f(T)` 与 `f(const T&)` 之间也选择 `f(T)`）；需选择引用重载时写作 `f(&x)`。仅存在 `f(T&)` 与 `f(const T&)` 时，可写左值优先 `f(T&)`，只读左值优先 `f(const T&)`。二者均优于隐式数值转换（例如对 `int` 变量 `a`，`f(int&)` 优于 `f(double)`；若需选择 `f(double)`，请写作 `f(cast<double>(a))`）。
- **多参真歧义**：当不同参数位置各有优劣时（例如 `f(int, int&)` 与 `f(int&, int)` 在 `f(a, b)` 处），两候选互不支配，构成真歧义；需使用 `f(a, &b)` 或 `f(&a, b)` 消歧。
- **调用点 `&x` 不套用于运算符**：显式 `&x` 仅用于函数、方法和构造函数实参，不适用于运算符表达式（`a + b`、`a[i]`）。

## 泛型重载

泛型候选只有在类型参数能够确定、约束满足并且参数可转换时才有效：

```VeroScript
T identity<T>(T value)
{
	return value;
}

int number = identity(42);
string text = identity<string>("text");
```

需要消除推导歧义时，可以提供显式类型参数，或调整函数参数使目标类型能够确定。

## 运算符重载

运算符重载遵循相同的 Pareto 候选匹配规则（包括同型单操作数按值优先与多操作数各有优劣的真歧义），但不适用函数实参的 `&x` 标记。成员运算符包含隐含的当前对象，非成员运算符函数使用显式操作数；参数和返回类型必须满足该运算符的实现规则。运算符重载的声明方式见[运算符](../language-basics/operators.md)。

<!-- docs-navigation -->

---

[用户文档](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/zh-CN/index.md)

语言: [en-US](../../en-US/language-reference/overload-resolution.md) · [de-DE](../../de-DE/language-reference/overload-resolution.md) · [es-ES](../../es-ES/language-reference/overload-resolution.md) · [fr-FR](../../fr-FR/language-reference/overload-resolution.md) · [it-IT](../../it-IT/language-reference/overload-resolution.md) · [ja-JP](../../ja-JP/language-reference/overload-resolution.md) · [ko-KR](../../ko-KR/language-reference/overload-resolution.md) · [pt-BR](../../pt-BR/language-reference/overload-resolution.md) · [ru-RU](../../ru-RU/language-reference/overload-resolution.md) · [zh-CN](overload-resolution.md) · [zh-TW](../../zh-TW/language-reference/overload-resolution.md)
