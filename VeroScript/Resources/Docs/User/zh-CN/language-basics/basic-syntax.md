# 基本语法

本文说明 VeroScript 源文件的基本结构，以及语句、代码块、标识符和关键字的写法。

## 源文件

VeroScript 源文件使用 `.vs` 扩展名。一个源文件可以包含全局变量、函数、结构体、类、接口、枚举、命名空间和模块声明。

应用脚本通常提供 `main` 入口；库模块可以只导出类型和函数，不提供入口函数。`main` 可以返回 `int` 或 `void`，推荐返回 `int`，以便明确表达进程退出码。

```VeroScript
int global_value = 1;

int add(int left, int right)
{
	return left + right;
}

int main()
{
	print(add(global_value, 2));
	return 0;
}
```

## 推荐书写规范

文档中的 VeroScript 代码片段遵循以下格式：每级使用一个 Tab 字符缩进；左花括号独占一行；普通语句一行一条；`class`、`struct`、`interface` 和 `enum` 类型声明使用结尾分号。语言也接受部分省略分号的简写形式，但文档代码建议保持完整写法。独立示例文件遵循 examples README 中说明的格式化器风格。

## 语句和分号

普通语句以分号结束：

```VeroScript
int value = 1;
value = value + 1;
print(value);
```

函数声明、类型声明和控制流语句的代码块使用花括号。代码块中的语句可以跨越多行，空格和换行通常不改变语义。

```VeroScript
if (value > 0)
{
	print("positive");
}
```

## 标识符

标识符用于命名变量、函数、类型、字段、命名空间和模块成员。标识符只能由 ASCII 字母、数字和下划线组成，且不能以数字开头：

```VeroScript
int item_count = 3;
string display_name = "VeroScript";
```

标识符区分大小写。`item_count`、`ItemCount` 和 `itemCount` 是三个不同的名称。

## 关键字

关键字具有语言规定的含义，不能作为普通标识符使用。关键字包括：

```text
void bool char short int long float double string wstring
int8 uint8 int16 uint16 int32 uint32 int64 uint64
unsigned auto channel array map multimap set multiset
queue priority_queue stack ordered_map ordered_multimap deque ordered_multiset
fn function
if else while do for switch case default return break continue fallthrough goto
try catch finally throw struct class interface enum
import export using typedef namespace friend
new delete this const constexpr static explicit
public protected private virtual override final
where operator template in
true false null nullptr
```

`null` 和 `nullptr` 是具有相同空句柄语义的保留字面量。`concept`、`requires` 和 `mutable` 是上下文关键字：它们分别在 concept 声明、模板约束和字段声明中具有语言定义的含义，而在其他位置仍可用作普通标识符。原 `ref` 关键字已在 0.7.1 中移除，改为统一使用 `T&` 和 `&x`。

关键字列表属于语言语法的一部分。新增关键字可能使原本合法的标识符失效，因此库代码不应使用关键字作为公共名称。

`do` 现已保留给 `do ... while`；旧源码若曾将 `do` 用作标识符，需要改名。

## 同类型声明组与原始字符串

顶层、命名空间和局部声明中，当多个变量拥有同一个完整前置类型以及在该声明位置有效的相同 `const` / `&` 限定符时，一条声明可以引入它们。初始化器从左到右求值，名称也按相同顺序变得可见：

```VeroScript
const int first = 1, second = first + 1;
for (int index = 0, end = 3; index < end; index++)
{
	print(index);
}
```

每一项都保有自己的初始化器并接受通常的声明检查。当各项推导为同一规范类型时，支持同型 `auto` 声明组（例如 `auto a = 1, b = a + 1;` 或 `auto x(1), y{2}, z = x + y;`）；异型 `auto` 组（如 `auto a = 1, b = 2.0;`）、缺少初始化式、混合引用限定或在声明组中混写解构仍会被拒绝。也不能用每个名称之后的数组后缀声明不同形状，应将共享的数组长度写在类型前缀中。

UTF-8 原始字符串使用固定形式 `r"..."`。其中的反斜杠和换行会原样保留，不进行转义处理：

```VeroScript
string path = r"C:\tools\new";
string text = r"first line
second line";
```

后续遇到的第一个 `"` 即结束该字面量，因此原始文本中不能包含引号字符。目前没有宽原始字符串、自定义定界符或字符串插值。

## 保留的等价语法形式

VeroScript 有意保留了一小批语义和运行时类型完全相同的等价源码写法：

| 等价写法 | 说明 |
| --- | --- |
| `typedef` 与 `using` | 均可声明普通、泛型和导出的类型别名，且不会创建第二套运行时类型。 |
| `function` 与 `fn` | 等价的函数类型拼写，可在函数值、闭包、委托和重载间互换使用。 |
| `handle<T>` 与 `shared<T>` | 绑定到标准包装类型时的等价标准共享句柄写法。 |
| `null` 与 `nullptr` | 等价的空句柄字面量。 |
| `int main()` 与 `void main()` | 均为有效入口点；当 `int main()` 执行到结尾且未写显式 `return` 时，隐式返回 `0`。 |
| `template<T>` 与名称后置 `<T>` | 函数、方法、类、结构体、接口和 concept 的等价模板参数头。 |
| `where` | 与尾置 `requires (...)` 和 `concept` 约束并行保留，用于接口符合约束（`where T : IReader`）。 |

## 有意保留的语法边界

VeroScript 拒绝单独的空语句 `;`，有意使用空语句体时请写 `{}`。语言不支持通用逗号表达式、`f(value: 1)` 形式的命名实参、`sizeof`/`alignof` 等 C++ 布局运算符、多层嵌套解构、`-> auto`、`auto...` 参数包、`array<auto>`，以及虚槽、`main` 入口或构造函数上的 `auto` 简写形参。在这些位置请使用显式类型、单层结构化绑定以及语言或容器 API。

## 解析器安全限制

表达式、单目表达式和预处理器 `#if` 表达式的嵌套深度最多为 256 层；语句嵌套
最多为 32 层，表达式链也最多包含 256 个链接。超过限制时，编译会报告
`expression nested too deeply`、`statement nested too deeply`、`#if expression
nested too deeply` 或 `expression chain is too long` 等诊断。对于自动生成的
深层代码，请拆分表达式和控制流块。

<!-- docs-navigation -->

---

[用户文档](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/zh-CN/index.md)

语言: [en-US](../../en-US/language-basics/basic-syntax.md) · [de-DE](../../de-DE/language-basics/basic-syntax.md) · [es-ES](../../es-ES/language-basics/basic-syntax.md) · [fr-FR](../../fr-FR/language-basics/basic-syntax.md) · [it-IT](../../it-IT/language-basics/basic-syntax.md) · [ja-JP](../../ja-JP/language-basics/basic-syntax.md) · [ko-KR](../../ko-KR/language-basics/basic-syntax.md) · [pt-BR](../../pt-BR/language-basics/basic-syntax.md) · [ru-RU](../../ru-RU/language-basics/basic-syntax.md) · [zh-CN](basic-syntax.md) · [zh-TW](../../zh-TW/language-basics/basic-syntax.md)
