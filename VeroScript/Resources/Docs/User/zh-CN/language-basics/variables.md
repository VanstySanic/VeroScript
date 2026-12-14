# 变量

变量是具有名称和类型、可以在运行时保存值的声明。变量可以在模块、函数、代码块、结构体或类中声明。

## 声明

变量声明指定类型、名称和初始化表达式：

```VeroScript
int count = 0;
int limit = 10;
string name = "VeroScript";
```

模块级变量、`const` 变量、`auto` 变量和引用在声明时必须提供显式初始化表达式。显式类型的可变局部变量可以省略初始化表达式（例如 `int count;`），但必须在任意控制流路径首次读取前完成赋值；容器类局部变量省略初始化表达式时会执行默认构造。结构体和类的字段可以省略初始化表达式，此时使用对应类型的字段默认值规则。

## 初始化

VeroScript 支持使用构造调用和花括号初始化：

```VeroScript
array<int> values = array<int>{1, 2, 3};
map<string, int> counts = map<string, int>();
```

用户定义类型可以直接调用构造函数：

```VeroScript
struct Point
{
	int x;
	int y;
};

int main()
{
	Point point = Point();
	point.x = 10;
	point.y = 20;
}
```

## 赋值

变量声明完成后，可以通过赋值表达式修改其值：

```VeroScript
int value = 1;
value = 2;
value += 3;
```

赋值两侧的类型必须满足语言规定的可转换关系。赋值不会改变变量的静态类型。

## 局部变量和全局变量

函数或代码块中的变量是局部变量。模块顶层声明的变量是全局变量，可以被同一模块中的函数访问：

```VeroScript
int global_count = 0;

void increment()
{
	global_count += 1;
}
```

跨模块访问全局变量需要满足模块导入和导出规则。变量的可见范围与其作用域不同：作用域描述名称在哪里有效，可见性规则还会受到模块和访问修饰符影响。

## `auto`、`decltype` 与结构化绑定

`auto` 根据初始化表达式推导类型，支持等号（`=`）、圆括号直接初始化（`auto a(1)`）和单项花括号直接初始化（`auto b{1}`），也支持同型声明组（`auto x(1), y{2}, z = x + y;`）：

```VeroScript
int main()
{
	auto a(1);
	auto b{2};
	auto c = a + b;
	auto first = 1, second = first + 1;
	assert(c == 3 && second == 2);
	return 0;
}
```

`auto` 变量必须初始化。空列表或多项列表（`auto x{}`、`auto x{1, 2}`）、拷贝列表形式（`auto x = {1}`）、无目标类型的裸 `null`/`nullptr` 以及异型 `auto` 声明组（`auto a = 1, b = 2.0;`）都会被拒绝。推导完成后，变量保持其静态类型。

### `decltype(expr)` 与 `decltype(auto)`

- **`decltype(expr)`** 提取表达式 `expr` 的静态类型，且**不会对 `expr` 求值**（`++x` 或函数调用等副作用均不执行）。对普通变量名或字段名 `x`，`decltype(x)` 取其声明类型；对带内层括号的左值表达式 `(x)`，`decltype((x))` 得到引用类型（`T&` 或 `const T&`）。
- **`decltype(auto)`** 按 `decltype` 规则精确保留引用与限定，而普通 `auto` 会剥离引用与顶层 `const`。直接初始化的圆括号分隔符（`decltype(auto) v(a);`）不算表达式内层括号，因此 `v` 推导为值副本，而 `decltype(auto) r = (a);` 推导为 `int&`：

```VeroScript
int main()
{
	int a = 1;
	auto copy = a;
	decltype(auto) exact_val(a);
	decltype(auto) exact_ref = (a);
	exact_ref = 4;
	assert(copy == 1 && exact_val == 1 && a == 4);
	return 0;
}
```

### 局部结构化绑定

单层结构化绑定可将 `pair<A, B>`、定长数组和满足条件的聚合结构体分解为局部变量（`auto [a, b] = ...;` 为按值副本，`auto& [c, d] = ...;` 或 `const auto& [c, d] = ...;` 为引用绑定）：

```VeroScript
int main()
{
	auto p = pair(1, 2);
	auto [x, y] = p;
	x = 10;
	assert(p.first == 1 && x == 10 && y == 2);

	auto& [rx, ry] = p;
	rx = 7;
	assert(p.first == 7 && ry == 2);
	return 0;
}
```

来源表达式仅求值一次。不支持多层嵌套解构（如 `auto [a, [b, c]] = ...;`）或动态长度容器（`array<T>`）。

## 确定赋值、双层 `const` 与保留字 `null`

- **确定赋值**：显式类型的可变局部变量允许先声明、后在首次读取前赋值。编译器基于完整控制流图（CFG）拒绝任意未赋值路径上的读取，覆盖分支、可能零次执行的循环、重载运算符抛异常边、带类型 `catch` 顺序、嵌套 `try`/`finally` 与反向 `goto` 链；结构体局部变量的首次完整赋值视为构造，后续赋值调用赋值运算符。完整示例见 [examples/definite_assignment.vs](../../../../Scripts/examples/definite_assignment.vs)。
- **双层 `const`（裸句柄与包装值类型）**：
  - 对于**裸类或接口句柄**（`class C`、`interface I`）：`const C` 表示目标对象只读（句柄槽位可重绑），`C const` 表示句柄槽位不可重绑（目标对象可变），`const C const` 表示槽位与目标均不可变。
  - 对于**包装值类型**（`shared<T>`、`handle<T>`、`weak<T>`、`optional<T>`）：外层 `const` 限定包装值槽位本身，内层 `const` 限定所包装载荷。例如 `const shared<C>` 禁止重绑包装槽位（目标对象 `C` 仍可变），`shared<const C>` 禁止通过该包装修改目标对象（槽位仍可重绑），`const shared<const C>` 则同时固定槽位与目标。
  - `readonly<T>` 已移除，该名称仅保留用于输出迁移诊断。

```VeroScript
// 裸类句柄：
const Node view = Node();         // 目标只读，槽位可重绑
Node const fixed = Node();        // 槽位固定，目标可变
const Node const locked = Node(); // 槽位与目标均只读

// 包装值类型：
const shared<Node> fixed_wrapper = shared<Node>(Node());          // 包装槽位固定，目标可变
shared<const Node> readonly_payload = shared<const Node>(Node()); // 目标只读，槽位可重绑
```

- **保留字 `null`**：`null` 是与 `nullptr` 等价的空句柄字面量保留字，不再允许作为标识符使用。

<!-- docs-navigation -->

---

[用户文档](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/zh-CN/index.md)

语言: [en-US](../../en-US/language-basics/variables.md) · [de-DE](../../de-DE/language-basics/variables.md) · [es-ES](../../es-ES/language-basics/variables.md) · [fr-FR](../../fr-FR/language-basics/variables.md) · [it-IT](../../it-IT/language-basics/variables.md) · [ja-JP](../../ja-JP/language-basics/variables.md) · [ko-KR](../../ko-KR/language-basics/variables.md) · [pt-BR](../../pt-BR/language-basics/variables.md) · [ru-RU](../../ru-RU/language-basics/variables.md) · [zh-CN](variables.md) · [zh-TW](../../zh-TW/language-basics/variables.md)
