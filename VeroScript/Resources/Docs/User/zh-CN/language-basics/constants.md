# 常量

常量是不能通过指定名称修改的变量或成员。VeroScript 使用 `const` 声明常量。

`const` 表示只读，不要求编译期初始化。需要支持域中的标量值在编译时确定时，使用 [constexpr](../language-reference/constexpr.md)。

## 常量变量

`const` 可以用于局部变量和模块级变量。常量必须在声明时初始化：

```VeroScript
const int max_count = 100;

int main()
{
	const string product_name = "VeroScript";
	print(product_name);
}
```

常量初始化完成后，不能再通过该名称赋值：

```VeroScript
const int limit = 10;
// limit = 20; // Compile error.
```

常量的类型仍然是声明中指定的类型。`const` 不会把值转换成另一种类型，也不会改变其作用域。

## 常量成员

结构体或类可以声明常量字段：

```VeroScript
class Settings
{
public:
	const int version = 1;
};
```

非静态字段（无论是否带有声明默认值）都可以在构造初始化列表中初始化或覆盖：

```VeroScript
struct Settings
{
	const int version = 1;

	Settings()
	{
	}

	Settings(int initial_version)
		: version(initial_version)
	{
	}
};

int main()
{
	Settings a = Settings();
	Settings b = Settings(7);
	assert(a.version == 1 && b.version == 7);
	return 0;
}
```

初始化列表只能命名当前类型直接声明的实例字段。构造初始化列表中的直接基类项先执行；随后，该列表中的字段项按照字段声明顺序执行，最后才执行构造函数体。当构造初始化列表显式初始化一个已有声明默认值的字段（`x(expr)`、`x{expr}`、`x()` 或 `x{}`）时，声明默认值不会求值（执行 0 次）；列表中省略的字段继续使用声明默认值。同一个字段不能在同一列表中重复出现。构造函数体内的写入仍属于普通赋值，因此不能修改 `const` 字段。

## 双层 `const` 与包装器权限表

对于标量与结构体等值类型，前置 `const T` 与后置 `T const` 等价。对于类句柄（`class C`）和共享包装器（`shared<T>` / `handle<T>`），外层 `const` 与内层 `const` 分别约束不同权限：

| 声明类型 | 可否改绑槽位/包装器？ | 可否修改目标对象/载荷？ | 说明 |
| --- | --- | --- | --- |
| `C` | 可以 | 可以 | 句柄槽可变，所指对象可变。 |
| `const C` | 可以 | 不可以 | 句柄槽可重新绑定，所指对象只读。 |
| `C const` | 不可以 | 可以 | 句柄槽不可改绑，所指对象仍可写。 |
| `const C const` | 不可以 | 不可以 | 句柄槽与所指对象均只读。 |
| `const shared<int>` | 不可以 | 不可以 | 包装槽只读，不能经此路径修改整数载荷。 |
| `const shared<C>`（或 `const handle<C>`） | 不可以 | 可以 | 包装槽不可更换载荷，但内部可变 `C` 对象仍可写。 |
| `shared<const C>`（或 `handle<const C>`） | 可以 | 不可以 | 包装槽可换绑，但所指 `C` 对象只读。 |
| `const shared<const C>` | 不可以 | 不可以 | 包装槽与所指 `C` 对象均只读。 |

包装器不开放隐式字段转发；访问载荷字段请显式使用 `.value.field` 或 `.get().field`（合法方法调用照常转发）。

## `const` 成员函数

成员函数可以在参数列表后使用 `const`，表示该函数不能修改当前对象的可变状态：

```VeroScript
class Counter
{
public:
	int value = 0;

	int get() const
	{
		return value;
	}
};
```

`const` 成员函数适合用于查询对象状态。是否能够调用某个成员函数，由当前对象的常量属性和函数的 `const` 修饰共同决定。

### `mutable` 例外

```VeroScript
struct Label
{
	string source;
	mutable string cached;

	string text() const
	{
		if (cached == "")
		{
			cached = source;
		}
		return cached;
	}
};
```

此例外只适用于被标记的字段。它不会让 const 对象整体可写，也不会保证并发访问安全。`mutable` 字段不能同时是 `const`、`static` 或引用字段。

<!-- docs-navigation -->

---

[用户文档](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/zh-CN/index.md)

语言: [en-US](../../en-US/language-basics/constants.md) · [de-DE](../../de-DE/language-basics/constants.md) · [es-ES](../../es-ES/language-basics/constants.md) · [fr-FR](../../fr-FR/language-basics/constants.md) · [it-IT](../../it-IT/language-basics/constants.md) · [ja-JP](../../ja-JP/language-basics/constants.md) · [ko-KR](../../ko-KR/language-basics/constants.md) · [pt-BR](../../pt-BR/language-basics/constants.md) · [ru-RU](../../ru-RU/language-basics/constants.md) · [zh-CN](constants.md) · [zh-TW](../../zh-TW/language-basics/constants.md)
