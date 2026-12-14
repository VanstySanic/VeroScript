# 编译期类型萃取 — `std::traits`

模块文件：`traits.vs`

`std::traits`（以及根限定写法 `::std::traits`）提供 21 项编译期类型查询与类型变换。脚本可直接 `import "traits.vs";`，或通过 `import "core.vs";` 获得同一组声明。可见性遵循普通模块规则：依赖方的私有导入不会自动向调用方公开，仅写命名空间限定也不能替代导入。

`std::traits` 与 `std::i18n` 完全独立，可在同一程序中同时导入并使用，语言目录、快照与类型萃取结果互不影响。

```VeroScript
import "traits.vs";

template<typename T>
int category(T x)
{
	if constexpr (std::traits::is_integral<T>())
	{
		return 1;
	}
	else
	{
		return 0;
	}
}

int main()
{
	int n = 3;
	using V = std::traits::remove_reference_t<decltype((n))>;
	assert(std::traits::is_same<V, int>());
	assert(category(n) == 1 && category(2.5) == 0);
	return 0;
}
```

## 21 项查询与变换入口

所有布尔判断均采用无运行时实参的编译期调用形式（`std::traits::query<...>()`），求值为布尔常量，不执行任何构造、转换或回调；类型变换采用 `*_t<T>` 后缀。不提供 `_v` 变量模板、`::value` 包装类或用户特化。

| 入口 | 判定与变换语义 |
| --- | --- |
| `is_same<A, B>()` | 归一化别名后按完整类型身份比较，保留引用、双层 `const` 限定、枚举身份与闭合泛型实参。 |
| `is_reference<T>()` | 仅当 `T` 自身为引用类型时为 `true`。 |
| `is_integral<T>()` | Core 有符号与无符号整型集合（含 `char`）；不将 `bool`、枚举或自定义结构体计入。 |
| `is_floating_point<T>()` | 仅对 `float` 与 `double` 为 `true`。 |
| `is_arithmetic<T>()` | `is_integral<T>()` 与 `is_floating_point<T>()` 的并集。 |
| `is_class<T>()` | 脚本类及按类注册的宿主类型（含裸类句柄）；不含接口。 |
| `is_struct<T>()` | 脚本结构体及按结构体注册的宿主类型。 |
| `is_enum<T>()` | 脚本与宿主枚举类型。 |
| `is_interface<T>()` | 脚本与宿主接口类型。 |
| `is_shared<T>()` | 标准 `std::shared<U>` / `std::handle<U>` 包装类型（二者同型）。不匹配裸类句柄、`weak<U>` 或用户同名类型；不设同义 `is_handle`。 |
| `is_weak<T>()` | 标准 `std::weak<U>` 弱引用包装类型。 |
| `is_const<T>()` | 对非引用类型与槽限定一致；对引用类型本身始终返回 `false`。 |
| `is_slot_const<T>()` | 直接存储槽是否为 `const`（允许透过一层引用，不穿透包装载荷）。 |
| `is_object_const<T>()` | 类或接口句柄所指对象是否为 `const`（允许透过一层引用，不穿透包装载荷；非类非接口类型为 `false`）。 |
| `remove_reference_t<T>` | 去除一层引用（`T&` → `T`）。 |
| `remove_const_t<T>` | 去除非引用类型的最外层存储槽 `const`（`const C const` → `const C`）。对引用以及内层对象/载荷限定保持原样。 |
| `add_const_t<T>` | 为非引用类型添加最外层存储槽 `const`（`C` → `C const`）。对引用保持原样。 |
| `remove_cvref_t<T>` | 先去一层引用，再去最外层存储槽 `const`（`const C const&` → `const C`）。 |
| `is_convertible<From, To>()` | 按普通隐式传参绑定检查能否从 `From` 转换到 `To`。`is_convertible<void, void>()` 为 `true`，单边 `void` 为 `false`。 |
| `is_constructible<T, Args...>()` | 按完整目标类型的圆括号直接初始化 `T(args...)` 检查（`Args...` 可为空，对应 `T()`）。`void` 不可构造。 |
| `is_copy_constructible<T>()` | 按同型只读源槽的按值复制检查（类按句柄复制；`void` 为 `false`）。 |

数值分类、声明种类和包装分类均忽略最外层 `const`，不剥离引用，也不穿透包装载荷。

## `const` 限定查询矩阵

对于类 `C`，裸句柄区分所指对象只读（左侧 `const`）与句柄槽只读（右侧 `const`）：

| 查询类型 | `is_const` | `is_slot_const` | `is_object_const` |
| --- | --- | --- | --- |
| `C` | `false` | `false` | `false` |
| `const C` | `false` | `false` | `true` |
| `C const` | `true` | `true` | `false` |
| `const C const` | `true` | `true` | `true` |
| `C&` | `false` | `false` | `false` |
| `const C&` | `false` | `false` | `true` |
| `C const&` | `false` | `true` | `false` |
| `const C const&` | `false` | `true` | `true` |

对于包装类型，`const shared<C>` 仅使包装槽本身只读；`shared<const C>` 需显式查询载荷类型才能观察其对象只读性。对于普通值类型（标量与结构体），前置 `const T` 与后置 `T const` 等价。

## 受限引用操作数与使用规则

- **引用操作数**：仅在名称解析确认属于 `std::traits` 入口后，其模板类型实参位置才可直接接受 `int&`、`decltype((x))` 等引用类型；普通模板、容器（如 `array<T>`）、字段和普通类型别名仍维持原有引用限制。
- **嵌套萃取**：保留引用的变换结果（如 `remove_const_t<const int&>`）可直接传给外层 `std::traits` 查询（例如 `std::traits::is_reference<std::traits::remove_const_t<const int&>>()` 为 `true`），但不能放进禁止引用的位置（如 `array<std::traits::remove_const_t<const int&>>` 仍会被拒绝）。
- **编译期求值**：可用于 `if constexpr`、`concept`、`requires`、`constexpr` 常量、显式模板 Lambda 与参数包折叠。查询 `double` 或 `int&` 仅检查类型本身，不读取运行期值，也不放宽 `constexpr` 的值运算边界。
- **能力查询语义**：`is_convertible`、`is_constructible` 与 `is_copy_constructible` 按无特权调用者判定；遇到删除、私有访问受限、歧义或约束不满足时返回 `false`，且不执行构造、转换或回调。`explicit` 单参构造满足 `is_constructible`，但 `is_convertible` 返回 `false`。

<!-- docs-navigation -->

---

[用户文档](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/zh-CN/index.md)

语言: [en-US](../../en-US/standard-library/traits.md) · [de-DE](../../de-DE/standard-library/traits.md) · [es-ES](../../es-ES/standard-library/traits.md) · [fr-FR](../../fr-FR/standard-library/traits.md) · [it-IT](../../it-IT/standard-library/traits.md) · [ja-JP](../../ja-JP/standard-library/traits.md) · [ko-KR](../../ko-KR/standard-library/traits.md) · [pt-BR](../../pt-BR/standard-library/traits.md) · [ru-RU](../../ru-RU/standard-library/traits.md) · [zh-CN](traits.md) · [zh-TW](../../zh-TW/standard-library/traits.md)
