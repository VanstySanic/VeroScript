# 引用和引用语义

引用是对已有存储位置或句柄槽位的别名，不会创建新的独立对象，也不拥有被引用对象。VeroScript 的引用用于参数、局部别名、范围遍历、元素访问、引用返回和 Lambda 引用捕获；它不是通用脚本指针，不支持指针运算。

## 引用参数

使用尾随 `&` 声明引用参数。调用方通常直接传入实参而无需前缀；当所选形参为引用时，编译器会自动绑定引用：

```VeroScript
void increment(int& value)
{
	value += 1;
}

int main()
{
	int value = 1;
	increment(value);
	print(value);
	return 0;
}
```

### 显式 `&x` 消歧

可以在调用点写出 `&expression` 以明确要求该实参必须绑定到引用形参：

- `&x` 拒绝按值形参以及没有底层存储的临时值（且仅适用于函数/方法/构造调用实参，不适用于运算符表达式）。
- 当同一精确类型同时存在按值重载 `f(T)` 与引用重载 `f(T&)` 时，`f(x)` 优先选择按值重载 `f(T)`（不修改 `x`），而 `f(&x)` 无歧义地选择引用重载 `f(T&)`。
- 当 `f(x)` 与 `f(&x)` 解析到同一声明时，二者绑定到同一个底层槽位并选择相同的模板实例化。

由于普通调用（例如 `increment(value)`）会自动绑定 `int&`，调用方应注意接收 `T&` 的函数可能会写回调用方变量。当重载集同时包含 `f(int&)` 与 `f(double)` 时，传入 `int` 变量 `f(a)` 会优先选择精确匹配的 `int&`，而不是向 `double` 的数值转换；若需强制调用按值重载且不修改 `a`，请写作 `f(cast<double>(a))`。

## 只读引用与两层 `const`

对于标量、结构体等值类型，`const T&`（以及 `T const&`）表示只读引用。它可以绑定到 `const` 变量、可变变量或临时值/转换后的值（此时会创建一个调用作用域的临时槽位）：

```VeroScript
int read_value(const int& value)
{
	return value;
}

int main()
{
	const int value = 42;
	print(read_value(value));
	print(read_value(10 + 5));
	return 0;
}
```

对于类句柄（`class C`），`const` 独立作用于目标对象和句柄槽位：

| 形参类型 | 可修改对象字段？ | 可重新绑定调用方句柄槽位？ |
| --- | --- | --- |
| `C&` | 可以 | 可以 |
| `C const&` | 可以 | 不可以 |
| `const C&` | 不可以 | 可以 |
| `const C const&` | 不可以 | 不可以 |

将可变句柄 `C` 传入 `const C const&` 时，编译器会先将该句柄一次性转换为调用作用域的只读临时槽位，而不是直接借用调用方的可变句柄槽位（与局部 `const C const&` 初始化语义一致）。通过其他可变句柄对原对象的修改依然可见，但在调用期间重新绑定调用方的原 `C` 变量不会重定向该形参。传入 `const C` 变量时则直接借用原槽位。

可变引用不能绑定到只读对象或只读引用返回值。如果函数只需要读取对象，应优先使用 `const T&`（或 `const C const&`）。

### 从 0.6.1 `ref` 语法迁移

0.7.1 已移除 `ref` 关键字与 `ref x` 调用标记，请按如下方式更新声明和调用：

| 0.6.1 语法 | 0.7.1 替换写法 | 说明 |
| --- | --- | --- |
| `ref T`（值类型或类） | `T&` | 可变槽位引用。 |
| `const ref T`（标量 / 结构体） | `const T&` | 只读值引用。 |
| `const ref C`（类句柄） | `C const&` | **注意**：在 0.6.1 中 `const ref C` 固定句柄槽位但保持 `C` 对象可变；仅当希望对象和槽位同时只读时才使用 `const C const&`。 |
| `f(ref x)` | `f(x)` 或 `f(&x)` | 默认使用自动绑定 `f(x)`；需要显式消歧时使用 `f(&x)`。 |
| `catch (ref E e)` | `catch (E& e)` | 引用异常绑定。 |

## 局部引用别名

局部变量可以声明为已有对象的引用别名：

```VeroScript
int main()
{
	int value = 1;
	int& alias = value;
	const int& view = value;

	alias = 2;
	print(view);
	return 0;
}
```

`alias` 和 `view` 都指向 `value` 的存储位置。引用变量不能脱离目标独立存在，也不会因为声明引用而复制目标对象。

## 范围遍历中的引用

普通范围遍历变量按元素值接收数据。对于结构体等值类型，循环体内的修改不会写回原容器：

```VeroScript
for (Point point : points)
{
	point.x = 0;
}
```

使用 `T&` 可以让循环变量直接别名到原元素：

```VeroScript
for (Point& point : points)
{
	point.x = 0;
}
```

数组、固定长度原生数组、双端队列和映射值都支持引用范围遍历。对只读集合，应使用 `const T&`。

当映射遍历需要同时访问键和值时，可以使用 `pair<K, V>&`；只需要值时可以遍历 `V&`：

```VeroScript
for (pair<string, int>& entry : counts)
{
	entry.second += 1;
}
```

## 元素引用

数组或映射元素可以直接作为引用实参：

```VeroScript
void bump(int& value)
{
	value += 1;
}

bump(values[0]);
bump(counts["total"]);
```

元素引用不会复制元素，函数返回后通过引用产生的修改仍然保留在原容器中。嵌套字段和容器元素也可以形成引用路径，但路径中的每一级对象都必须仍然有效。

## 引用返回

函数可以返回可写引用或只读引用。引用返回值是一个可继续参与赋值、递增或绑定的左值：

```VeroScript
int Counter = 1;
array<int> Values = array<int>();

int& counter_ref()
{
	return Counter;
}

int& first_value()
{
	return Values[0];
}

const int& read_counter()
{
	return Counter;
}

int main()
{
	Values.push(40);
	counter_ref() += 4;
	first_value() += 2;
	print(read_counter());
	return 0;
}
```

引用返回必须指向仍然存在的存储位置。可以返回全局变量、容器元素、对象字段或已有引用；不能返回普通函数局部变量，因为函数退出后该栈存储已经失效。可写引用不能绑定到 `const` 引用返回值。

类句柄变量也可以通过引用返回进行重新绑定：引用指向的是句柄槽位，而不是复制一个新对象。这个行为与类自身的共享身份语义不同，应在 API 中明确说明。

## 引用与函数类型

引用方向是函数类型的一部分。函数值和 Lambda 的参数类型可以使用 `int&` 或 `const int&`；调用会自动绑定引用实参（也可使用显式 `&value` 进行消歧）：

```VeroScript
void add_one(int& value)
{
	value += 1;
}

int main()
{
	function(int&) -> void mutate = add_one;
	int value = 3;
	mutate(value);
	print(value);
	return 0;
}
```

## 带引用的重载排序

存在多个可行重载时，编译器使用 Pareto 支配规则逐参数比较：若某候选在所有参数上均不差于对方，且至少在一个参数上严格更优，则该候选胜出。

- **同型单参按值优先**：当单参位置存在同型精确匹配的 `f(T)` 与 `f(T&)`（或 `f(const T&)`）时，`f(x)` 优先选择按值重载 `f(T)`（临时值在 `f(T)` 与 `f(const T&)` 之间同样选择 `f(T)`）；需绑定引用并写回时，在调用点显式写作 `f(&x)`。仅存在 `f(T&)` 与 `f(const T&)` 时，可写左值优先 `f(T&)`，只读左值优先 `f(const T&)`。精确匹配的 `T&` 仍优于隐式数值转换（如对 `int` 变量，`f(int&)` 优于 `f(double)`）。
- **多参真歧义**：当不同参数位置各自偏向不同候选时（例如 `f(int, int&)` 与 `f(int&, int)` 在 `f(a, b)` 处），两个候选互不支配，构成真歧义；应使用 `f(a, &b)` 或 `f(&a, b)` 明确选择目标重载。
- **运算符表达式**：显式 `&x` 仅作为调用实参标记，不套用于运算符表达式（`a + b`、`a[i]`）。

```VeroScript
int pick(int value) { return 1; }
int pick(int& value) { value = 8; return 2; }

int main()
{
	int x = 3;
	assert(pick(x) == 1 && x == 3);
	assert(pick(&x) == 2 && x == 8);
	return 0;
}
```

## 限制和生命周期

- 可写引用参数不能声明默认值；只读引用参数可以使用受支持的字面量默认值，并绑定由调用方保存的临时值。引用参数不能声明为可变参数。
- 引用不拥有对象，不进行指针运算，也不会自动延长普通对象的生命周期。
- `T&`、`T const&`、`const T&` 和 `const T const&` 会影响函数类型、重载和绑定检查。
- 绑定到只读引用的临时值存活至整个外层调用结束；返回或捕获对临时值的引用会被拒绝。
- 普通引用必须在目标存储位置有效期间使用。
- Lambda 的引用捕获使用受管理的共享引用单元，可以安全地让闭包离开定义它的函数；具体规则见[Lambda 和函数值](lambdas.md)。

完整的可运行示例见[示例索引](../examples.md)中的引用示例。

容器元素引用借用原容器和原条目；重新绑定容器变量不会改变引用目标。原地赋值、尾部追加及插入无关键会保留目标；条目已失效或当前位置已被其他元素占用时，后续访问报告无效引用。受管理的引用返回和 Lambda 捕获继续遵循现有生命周期规则。

<!-- docs-navigation -->

---

[用户文档](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/zh-CN/index.md)

语言: [en-US](../../en-US/language-basics/references.md) · [de-DE](../../de-DE/language-basics/references.md) · [es-ES](../../es-ES/language-basics/references.md) · [fr-FR](../../fr-FR/language-basics/references.md) · [it-IT](../../it-IT/language-basics/references.md) · [ja-JP](../../ja-JP/language-basics/references.md) · [ko-KR](../../ko-KR/language-basics/references.md) · [pt-BR](../../pt-BR/language-basics/references.md) · [ru-RU](../../ru-RU/language-basics/references.md) · [zh-CN](references.md) · [zh-TW](../../zh-TW/language-basics/references.md)
