# 函数

函数是带有名称、参数列表和返回类型的可调用声明。函数可以定义在模块作用域，也可以作为结构体、类或接口的成员。

## 函数声明

函数声明包含返回类型、名称、参数列表和函数体：

```VeroScript
int add(int left, int right)
{
	return left + right;
}
```

`void` 表示函数不返回值：

```VeroScript
void print_message(string message)
{
	print(message);
}
```

## `main` 入口

应用脚本的入口函数可以返回 `int` 或 `void`，最多接收一个 `string[]` 参数。返回 `int` 时，返回值成为脚本的进程退出码；返回 `void` 时按 `0` 处理。入口参数不能是引用、可变参数或带默认值的参数：

```VeroScript
int main(string[] args)
{
	if (len(args) == 0)
	{
		return 2;
	}
	print(args[0]);
	return 0;
}
```

入口 `main` 只能来自入口模块；库模块不能提供应用入口。

`int main` 正常返回或执行到函数末尾时，未显式调用 `exit` 的结果码分别来自 `return` 表达式或 `0`。`exit(n)` 的结果优先于 `main` 的返回值，并且 `exit(0)` 仍然表示脚本明确请求退出。对引擎 API 而言，非零的 `ExitCode` 不一定表示引擎失败；宿主应同时检查 `bSuccess`、`ExitCode` 和 `bExitRequested`。

函数体中的参数和局部变量遵循函数和代码块的作用域规则。

## 参数和返回值

参数按声明顺序接收调用方传入的实参，调用时实参类型必须满足参数类型的转换规则：

```VeroScript
double average(double total, int count)
{
	return total / count;
}
```

`return` 表达式的类型必须与函数返回类型兼容。`void` 函数可以使用不带表达式的 `return` 提前结束执行。

## 默认参数

参数可以声明默认值。调用方省略该参数时，使用声明中的默认表达式：

```VeroScript
int clamp(int value, int minimum = 0, int maximum = 100)
{
	if (value < minimum)
	{
		return minimum;
	}
	if (value > maximum)
	{
		return maximum;
	}
	return value;
}

int main()
{
	print(clamp(120));
	print(clamp(-1, -10, 10));
}
```

默认参数应从参数列表的末尾开始连续声明，不能在必选参数之后再出现省略位置不明确的默认参数。

## 函数重载

同一作用域中可以声明多个同名函数，只要参数列表能够区分：

```VeroScript
int abs_value(int value)
{
	return value < 0 ? -value : value;
}

double abs_value(double value)
{
	return value < 0.0 ? -value : value;
}
```

调用函数时，编译器根据函数名、参数数量、参数类型和可用的类型转换选择重载。存在多个同样匹配的候选时，编译器会报告重载歧义。

## 引用参数

引用参数允许函数通过尾置 `&`（`T&`、`const T&`）修改调用方的对象。调用方通常直接传入实参，编译器会自动绑定引用；需要消除重载歧义时可显式写作 `&value`：

```VeroScript
void increment(int& value)
{
	value += 1;
}

int main()
{
	int value = 1;
	increment(value);
}
```

VeroScript 没有通用的脚本指针类型，引用不支持指针运算。关于两层 `const`、显式 `&x` 消歧与重载排序，请参阅[引用](references.md)。

## 返回类型推导与显式尾置返回类型

自由函数、静态方法、非虚实例方法和泛型函数可使用 `auto`、`auto&`、`const auto&` 或 `decltype(auto)` 推导返回类型，也可使用 `auto name(...) -> ReturnType` 指定显式尾置返回类型：

```VeroScript
auto scale(int x) -> double
{
	return x * 1.5;
}

auto double_it(int x)
{
	return x * 2;
}

int GlobalCounter = 1;
decltype(auto) counter_ref()
{
	return (GlobalCounter);
}

int main()
{
	assert(double_it(3) == 6);
	assert(scale(2) == 3.0);
	counter_ref() = 9;
	assert(GlobalCounter == 9);
	return 0;
}
```

- 普通 `auto` 会剥离引用与顶层 `const`；`decltype(auto)` 会精确保留返回表达式的类型与引用属性，同时继续执行引用返回生命周期检查。
- 所有可达的 `return` 语句必须推导为完全一致的类型；空函数体或仅含裸 `return` 的函数体推导为 `void`。
- 裸列表（`return {3, 4};`）、裸 `null`/`nullptr`、`-> auto`、`auto main(...)`、虚方法/接口方法及原生声明不支持返回类型推导。

## 简写泛型形参

普通自由函数与非虚方法可将形参写作 `auto`、`auto&` 或 `const auto&`，作为模板形参的简写：

```VeroScript
auto add_any(auto a, auto b)
{
	return a + b;
}

void bump_any(auto& value)
{
	value += 1;
}

int main()
{
	int n = 2;
	bump_any(n);
	assert(add_any(n, 4) == 7);
	assert(add_any(1, 2.5) == 3.5);
	return 0;
}
```

每个 `auto` 形参引入一个独立的模板类型参数。`auto...`、嵌套占位（如 `array<auto>`）以及虚方法、`main` 入口和构造函数上的 `auto` 简写形参仍不受支持。

## 同型可变参数与参数包的区别

函数可以使用 `T... name` 声明一组同类型的可变参数：

```VeroScript
void print_all(string... values)
{
	for (string value : values)
	{
		print(value);
	}
}
```

在函数体内，同型可变参数（`T... name`）表现为 `array<T>`（因此不能对其使用 `values...` 或 `sizeof...(values)`）。它必须位于参数列表末尾，不能有默认值，也不能直接写成引用变参（`Ts&...` 仅属于模板参数包）。需要逐项展开的异型模板参数包（`template<typename... Ts> void f(Ts... args)`）与折叠表达式见[泛型](generics.md)。

## 函数值和 Lambda

函数可以作为值传递，也可以通过 Lambda 创建匿名函数。函数类型使用参数列表和返回类型描述：

```VeroScript
int apply(function(int) -> int operation, int value)
{
	return operation(value);
}

int main()
{
	function(int) -> int increment = function(int value) -> int => value + 1;
	print(apply(increment, 41));
}
```

`fn` 是 `function` 的简写形式。函数值和 Lambda 的捕获规则、泛型函数和成员函数将在专门文档中说明。

<!-- docs-navigation -->

---

[用户文档](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/zh-CN/index.md)

语言: [en-US](../../en-US/language-basics/functions.md) · [de-DE](../../de-DE/language-basics/functions.md) · [es-ES](../../es-ES/language-basics/functions.md) · [fr-FR](../../fr-FR/language-basics/functions.md) · [it-IT](../../it-IT/language-basics/functions.md) · [ja-JP](../../ja-JP/language-basics/functions.md) · [ko-KR](../../ko-KR/language-basics/functions.md) · [pt-BR](../../pt-BR/language-basics/functions.md) · [ru-RU](../../ru-RU/language-basics/functions.md) · [zh-CN](functions.md) · [zh-TW](../../zh-TW/language-basics/functions.md)
