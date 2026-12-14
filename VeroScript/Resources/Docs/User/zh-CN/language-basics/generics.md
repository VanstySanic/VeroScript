# 泛型

泛型允许类型或函数在声明时使用类型和值参数，并在使用时替换为具体实参。VeroScript 支持泛型结构体、类、接口和函数，以及 `where` 接口约束、尾置 `requires (...)` 编译期约束与可复用的 `concept` 声明。

## 泛型类型

在类型名称后的尖括号中声明类型参数：

```VeroScript
class Duo<T, U = int>
{
public:
	T first;
	U second;

	Duo(T first_value, U second_value)
	{
		first = first_value;
		second = second_value;
	}
};

Duo<string> text_pair = Duo<string>("score", 10);
Duo<int, string> number_pair = Duo<int, string>(10, "points");
```

尾部类型参数可以有默认类型，并且默认类型可以引用前面已经声明的类型参数。显式类型参数必须是前缀，后续参数可以由上下文或实参推导。泛型类、泛型结构体与内建 `pair` 还支持**构造时推导泛型类型实参（CTAD）**（例如 `Duo("score", 10)` 推导为 `Duo<string, int>`，`pair(1, "x")` / `pair{1, "x"}` 推导为 `pair<int, string>`）。

## 泛型函数

泛型函数在函数名称后声明类型参数：

```VeroScript
T identity<T>(T value)
{
	return value;
}

string text = identity<string>("VeroScript");
int number = identity(42);
```

如果实参足以确定类型，调用时可以省略类型参数。需要明确选择某种类型时，可以显式提供类型参数。

`template<T>` 是泛型声明的另一种可读写法，与名称后的 `<T>` 遵循相同的泛型规则：

```VeroScript
template<T>
T identity_again(T value)
{
	return value;
}
```

## 类型约束

使用 `where` 限制类型参数必须满足的接口契约：

```VeroScript
interface IReadable
{
	virtual int read() const = 0;
};

T read_once<T>(T value) where T : IReadable
{
	return value;
}
```

一个类型参数可以包含多个接口约束：

```VeroScript
T describe<T>(T value) where T : IReadable, IName
{
	return value;
}
```

约束在编译阶段检查。调用泛型函数或实例化泛型类型时，实际类型必须满足声明中的全部约束。

接口类型别名或别名链也可以作为约束：声明 `using Readable = IReadable;` 后，可写 `where T : Readable`。指向 `IBox<int>` 等具体泛型接口实例的别名同样支持。别名在声明所属模块中解析，实际类型仍须实现解析后的接口。

## 编译期约束（`requires`）、`concept` 与 `if constexpr`

VeroScript 将接口约束、编译期布尔约束、可复用结构化 concept 以及函数体级编译期分支清晰区分：

| 语法构造 | 作用 | 示例 |
| --- | --- | --- |
| `template<...>` 或名称后置 `<...>` | 声明类型与值模板参数 | `template<T, int N>` 或 `readBlock<T, int N>` |
| `template<Concept T>` | 单参数 concept 约束简写 | `template<Addable T>` 或 `combine<Addable T>` |
| `where` | 要求满足接口契约 | `where T : IReader` |
| `requires (...)` | 使用编译期 `bool` 表达式筛选候选 | `requires (N > 0 && N <= 64)` |
| `concept` | 命名可复用的编译期约束或表达式探测 | `concept Readable<T> = requires(T x) { x.read(); };` |
| `if constexpr (...)` | 在已选中的函数体内选择编译期分支 | `if constexpr (std::Hashable<T>) { ... }` |

### 尾置 `requires (...)` 子句

泛型自由函数、方法模板、泛型类、结构体与接口均可在 `where`（以及方法限定符或继承列表）之后附带可选的尾置 `requires` 子句：

```VeroScript
interface IReader
{
	virtual int read(int size) = 0;
};

class Reader : public IReader
{
public:
	int read(int size) override
	{
		return size;
	}
};

template<T, int N>
int readBlock(T input)
	where T : IReader
	requires (N > 0 && N <= 64)
{
	return input.read(N);
}

int main()
{
	print(readBlock<Reader, 16>(Reader())); // 16
	return 0;
}
```

- 条件必须求值为编译期 `bool`（整数不会隐式转换）。支持标准短路求值（`&&`、`||`、`!`），因此当 `N == 0` 时，`requires (N != 0 && 64 / N > 0)` 会安全求值为 `false`。
- 当整个条件仅为单个 concept 引用时，可省略外层括号（`requires Readable<T>`）。
- 约束按顺序检查：先检查 `where`，再从左到右检查参数列表中的 concept 简写，最后检查尾置 `requires`。约束为 `false` 会直接淘汰该候选而不实例化函数体，从而允许选中其他可行重载。
- **v1 范围边界**：当前暂不支持独立前置 `requires` 子句、别名模板约束、非模板声明上的约束，以及仅通过不同 `requires` 子句区分两个签名完全相同的重载。

### `concept` 声明与 `requires(T x) { ... }` 探测

使用 `concept` 对类型或值参数上的可复用约束命名。`requires(params) { ... }` 表达式检查子表达式是否合法，并可通过 `{ expr } -> ExpectedType;` 额外校验其精确结果类型：

```VeroScript
template<T>
concept Addable = requires(T a, T b)
{
	a + b;
};

template<T>
concept ClosedAddable = requires(T a, T b)
{
	{ a + b } -> T;
};

template<Addable T>
T sum_two(T a, T b)
{
	return a + b;
}

int main()
{
	print(sum_two(20, 22)); // 42
	if constexpr (ClosedAddable<int>)
	{
		print("closed");
	}
	return 0;
}
```

- `template<T> concept Name = ...;` 与 `concept Name<T> = ...;` 两种写法均受支持。
- `concept` 与 `requires` 为上下文关键字：在约束位置之外，名为 `concept` 或 `requires` 的普通函数、变量或类型依然有效。
- concept 探测仅检查表达式合法性与访问权限，不会执行构造函数、方法或宿主回调。
- 内置容器键 concept（`std::Equatable<T>` 与 `std::Hashable<K>`）请参阅[容器](containers.md)。编译期类型查询与变换（`std::traits`）请参阅[编译期类型萃取](../standard-library/traits.md)。

## 可变参数包与折叠表达式

模板声明支持尾部**参数包**：类型包（`typename... Ts`、`class... Ts`、`Concept... Ts` 或名称后置 `<Ts...>`）、编译期值包（`int... Ns`）以及函数形参包（`Ts... args`、`Ts&... refs`）：

- **包计数与展开**：`sizeof...(Ts)` 与 `sizeof...(args)` 求值为编译期元素数量；在模式后加 `...` 按元素逐项展开（例如 `forward(args...)`、`array<int>{args...}` 或 `Point{xs, ys}...`）。
- **四种折叠表达式**（必须带外层括号）：
  - 一元左折叠：`(... op pack)` —— 如对 `10, 3, 2` 计算 `(... - xs)` 得 `((10 - 3) - 2) == 5`。
  - 一元右折叠：`(pack op ...)` —— 如对 `10, 3, 2` 计算 `(xs - ...)` 得 `(10 - (3 - 2)) == 9`。
  - 二元左折叠：`(init op ... op pack)` —— 如 `(20 - ... - xs)` 得 `(((20 - 10) - 3) - 2) == 5`。
  - 二元右折叠：`(pack op ... op init)` —— 如 `(xs - ... - 20)` 得 `(10 - (3 - (2 - 20))) == -11`。
- **空包规则**：空包无初值 `&&` 为 `true`、`||` 为 `false`；有初值的二元折叠对初值求值一次；空包无初值算术折叠被拒绝。
- **与同型可变参数的区分**：同型可变参数 `int... xs` 将实参收集为 `array<int>`（不支持 `xs...` 或 `sizeof...(xs)`），而模板参数包 `Ts... xs` 保留各自类型并支持逐项展开。

```VeroScript
template<typename... Ts>
auto left_sub(Ts... xs)
{
	return (... - xs);
}

template<typename... Ts>
auto right_sub(Ts... xs)
{
	return (xs - ...);
}

template<typename... Ts>
int count_args(Ts... xs)
{
	return sizeof...(xs);
}

int main()
{
	assert(left_sub(10, 3, 2) == 5);
	assert(right_sub(10, 3, 2) == 9);
	assert(count_args(1, "a", true) == 3);
	assert(count_args() == 0);
	return 0;
}
```

## 泛型成员和接口

泛型类型可以继承接口或泛型基类，接口本身也可以带类型参数：

```VeroScript
interface IBox<T>
{
	virtual T get() const = 0;
};

class Box<T> : public IBox<T>
{
public:
	T value;

	T get() const override
	{
		return value;
	}
};
```

泛型声明中的成员仍遵循普通类型的访问控制、虚方法、重载和静态成员规则。泛型静态成员在每个具体类型实例之间独立保存，详见[静态成员](static-members.md)。

## 类型参数的使用边界

类型参数只能用于编译器能够根据其声明确定的操作。需要调用接口方法或访问约束成员时，应声明对应的 `where` 约束；不要依赖未声明的隐式成员。

`T::member` 这样的限定静态访问在替换为具体类型后检查，该类型必须提供匹配且可访问的静态字段或方法；访问、重载及 const／引用规则仍适用。自身类型、别名与字段默认值示例见[静态成员](static-members.md)。

嵌套类型、局部声明、访问规则和分段泛型实参请参见[类型作用域](scope.md)。

## 方法模板与值参数

`T`、`typename T`、`class T` 都声明类型参数。普通实例方法、静态方法和有正文的非虚接口辅助方法可以有自己的参数；内层参数不能遮蔽外层参数。方法模板不能声明为 virtual、override 或 final。

```VeroScript
template<typename T>
class Box
{
public:
	template<class U = T>
	U echo(U value)
	{
		return value;
	}
};

template<typename T, int Count = 4>
struct Buffer
{
	T values[Count];
	int capacity() const { return Count; }
};
```

值参数支持 bool、固定宽度整数和脚本／宿主枚举，也可写 `template<typename T, T Value>`。值是不可写的编译期常量。支持纯标量运算、受检转换、枚举成员及可求值的 const 初始化式；允许求值合格的 [constexpr 函数](../language-reference/constexpr.md)，不执行其他函数或宿主回调。溢出、除零、越界及错误枚举身份会报错。固定数组长度在实例化后检查。

一个参数有默认项后，后续自有参数必须都有默认项。默认项在声明位置绑定，可引用外层及本表前面的参数。调用先使用显式前缀，再从实参类型结构推导，最后填补默认项。值不从运行时实参的数值推导。

`box.echo<string>("x")` 显式选择模板；`box.echo("x")` 允许推导。`f<>()` 只考虑模板候选。转换质量先于模板偏好；质量相同时普通候选优先，其余只使用可证明的结构专用性，无法区分则报歧义。类型名按自有参数总数精确匹配优先，再考虑尾部默认项；多份可补全声明报歧义。

`identity<int>`、`box.echo<string>` 和静态方法引用可以形成 callable；明确的 `fn(...) -> ...` 目标签名也可帮助推导。动态字符串名称不会自动实例化开放方法模板。类外定义可使用每层 owner 和方法各一组 `template<...>`，按位置映射参数，不能重复默认项。

参见 [method_templates.vs](../../../../Scripts/examples/method_templates.vs)、[value_template_parameters.vs](../../../../Scripts/examples/value_template_parameters.vs) 和 [template_methods_main.vs](../../../../Scripts/examples/template_methods_main.vs)。这些能力使用 Core VM／Mixed／JIT 或 Core AOT；独立源码导出器在输出前报告不支持的模板能力。编译库保留开放声明，消费者可在没有原始源码时使用新的实参；反射查询开放声明不会自动生成可执行实例。

<!-- docs-navigation -->

---

[用户文档](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/zh-CN/index.md)

语言: [en-US](../../en-US/language-basics/generics.md) · [de-DE](../../de-DE/language-basics/generics.md) · [es-ES](../../es-ES/language-basics/generics.md) · [fr-FR](../../fr-FR/language-basics/generics.md) · [it-IT](../../it-IT/language-basics/generics.md) · [ja-JP](../../ja-JP/language-basics/generics.md) · [ko-KR](../../ko-KR/language-basics/generics.md) · [pt-BR](../../pt-BR/language-basics/generics.md) · [ru-RU](../../ru-RU/language-basics/generics.md) · [zh-CN](generics.md) · [zh-TW](../../zh-TW/language-basics/generics.md)
