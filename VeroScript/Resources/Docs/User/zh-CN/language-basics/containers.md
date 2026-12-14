# 容器

VeroScript 的容器类型使用泛型参数描述元素类型或键值类型。除固定长度原生数组外，容器通常以共享句柄表示；将容器赋给另一个变量时，两个变量可以指向同一个容器对象。

## 容器的共同规则

容器通过尖括号写出类型参数，同时支持等号列表（`= {...}`）与直接花括号初始化（`array<int> values{1, 2, 3};`，元素严格从左到右求值），并可以使用 `len` 获取元素数量：

```VeroScript
array<int> values{1, 2, 3};
map<string, int> counts = map<string, int>();
auto item = pair(1, "x");

print(len(values));
print(len(counts));
print(item.first);
```

内建 `pair<A, B>` 支持双值构造与 CTAD（`pair(1, "x")` / `pair{1, "x"}`），也可使用局部结构化绑定解构（`auto [k, v] = item;`）。容器元素必须符合声明的元素类型；错误的下标或映射键类型（例如用 `string` 或 `int64` 访问 `map<int, int>`）会在编译期直接拒绝。结构体等值类型在插入时按值复制，类和其他句柄类型保留其句柄语义。

大多数容器支持范围遍历。使用值类型循环变量时，循环变量是元素的值副本；使用 `T&` 时，可以通过循环变量修改容器中的元素。映射容器还支持值遍历、键遍历和键值对遍历。

## `map` 和 `ordered_map`

`map<K, V>` 是键值映射，使用下标访问值：

```VeroScript
map<string, int> scores = map<string, int>();
scores["alice"] = 95;
scores["bob"] = 88;

print(scores["alice"]);
print(scores.has("bob"));
```

常用操作包括：

| 操作 | 说明 |
| --- | --- |
| `m[key]` | 读取或写入键对应的值 |
| `key in m` | 判断键是否存在（成员运算符；同样适用于集合） |
| `m.has(key)` | 判断键是否存在 |
| `m.remove(key)` | 删除键，返回是否删除成功 |
| `m.keys()` | 返回键组成的 `array<K>` |
| `m.values()` | 返回值组成的 `array<V>` |
| `m.entries()` | 返回键值对组成的数组 |
| `m.clear()` | 清空映射 |
| `len(m)` | 返回当前键的数量 |

`map` 是无序映射，`keys()` 的遍历顺序未定义。`ordered_map` 按键第一次插入的顺序保存键；更新已有键的值不会改变该键的位置。

脚本 `class` 可以作为映射的键或集合的元素，适用于有序容器及允许重复的变体。容器强持有这些对象，并按实例身份判断是否相同。字段值相同的两个实例仍是不同的键。空脚本引用没有键身份。

## 键准入规则、标准 concept 与脚本结构体键

全部七种关联容器（`map`、`ordered_map`、`multimap`、`ordered_multimap`、`set`、`multiset`、`ordered_multiset`）共享同一套统一的键准入检查。使用 `using` 或 `typedef` 声明的类型别名（例如 `using Index = int;`）在直接声明（`map<Index, int>`、`set<Index>`）与泛型实例化中均可透明解析。

### 支持的键类别

| 键类别 | 相等性与存储规则 |
| --- | --- |
| 内置标量与字符串 | `char`、`int`、`unsigned int`、`int64`、`uint64`、`string`、`wstring`（及其别名）按值比较。 |
| 枚举 | 作用域枚举与合规宿主枚举保留枚举类型身份并按值比较。 |
| 脚本类、宿主类、`shared<T>` / `handle<T>` | 强持有并按**实例或包装身份**比较，忽略字段及任意用户自定义的 `operator==` 或 `hash()`。空句柄或无效句柄会被拒绝。 |
| 宿主结构体 | 当宿主为该类型注册了克隆、相等性与哈希回调时按拷贝存储。 |
| 脚本结构体 | 满足下方 v1 值键契约时，作为**独立值快照**存储并按值比较。 |
| 拒绝的类型 | `bool`、`float`、`double`、`variant`、接口、`weak<T>` 与动态容器不能作为键。 |

### `std::Equatable<T>`、`std::Hashable<K>`、`std::hash` 与 `std::key_equal`

`std` 命名空间提供两个独立的单参数 concept 与两个键协议函数：

- `std::Equatable<T>`：当 `requires(const T a, const T b) { { a == b } -> bool; }` 成立时满足。
- `std::Hashable<K>`：当 `K` 具备完整的容器键协议时满足。删除了 `operator==` 的类仍满足 `std::Hashable<K>`（按身份）但不满足 `std::Equatable<K>`；仅声明 `operator==` 的结构体满足 `std::Equatable<T>` 但不满足 `std::Hashable<T>`。
- `std::hash(k) -> uint64` 与 `std::key_equal(a, b) -> bool`：调用与关联容器完全一致的键协议（自动只读借用；也支持显式 `std::hash<K>(k)` / `std::key_equal<K>(a, b)`）。

### 脚本结构体值键（v1 契约）

将脚本 `struct K` 用作映射键或集合元素时需满足：

1. **必需方法**：`K` 必须声明公开、未删除、非模板的 `bool operator==(const K& other) const`（可为 `= default`）和 `uint64 hash() const`。仅靠隐式逐成员相等不足以作为键。
2. **可拷贝值字段**：`K` 必须支持逐成员拷贝（隐式或 `= default` 拷贝构造函数；允许自定义普通构造函数，不要求默认构造函数）。实例字段与基类字段可为整数、`char`、`bool`、`string`、枚举或嵌套的可拷贝脚本结构体。v1 结构体键拒绝引用字段、`mutable` 字段、浮点字段（`float`/`double`）、类句柄、包装器、容器以及用户自定义拷贝构造函数或析构函数。
3. **哈希一致性义务**：`operator==` 须满足自反性、对称性与传递性，且 `std::key_equal(a, b)` 必须蕴含 `std::hash(a) == std::hash(b)`。两个方法都必须稳定且无可见副作用。哈希值不保证跨进程、跨架构或跨版本稳定。
4. **快照、可变性与重入保护**：插入结构体键时会保存独立快照；修改调用方变量或 `keys()` / `entries()` 返回的副本不会改变已存储的键。直接遍历映射条目（`pair<K, V>&`）时禁止修改 `.first`。在键的 `hash()` 或 `operator==` 执行期间重入同一容器会被拒绝，且异常不会破坏容器原有状态。

```VeroScript
struct Key
{
	int id = 0;

	Key(int n)
	{
		id = n;
	}

	bool operator==(const Key& other) const = default;

	uint64 hash() const
	{
		return cast<uint64>(id & 1); // 故意让 1 与 3 发生哈希冲突
	}
};

template<std::Hashable K>
bool containsKey(std::map<K, int> m, K k)
{
	return k in m;
}

int main()
{
	Key a = Key(1);
	Key b = Key(1);
	Key c = Key(3);
	print(std::hash(a) == std::hash(c)); // true（冲突）
	print(std::key_equal(a, c));         // false

	std::map<Key, int> m = std::map<Key, int>();
	m[a] = 10;
	m[c] = 30;
	m[b] = 11;
	a.id = 9;
	print(len(m));              // 2
	print(m[b]);                // 11
	print(m[c]);                // 30
	print(containsKey(m, a));   // false
	return 0;
}
```

## `multimap` 和 `ordered_multimap`

`multimap<K, V>` 允许一个键对应多个值。使用 `add` 追加值，下标访问返回该键对应的 `array<V>`：

```VeroScript
multimap<string, int> grouped = multimap<string, int>();
grouped.add("alpha", 1).add("alpha", 2);

print(grouped["alpha"][0]);
print(len(grouped["alpha"]));
```

`remove(key)` 会删除该键下的全部值。`ordered_multimap` 额外保持不同键的首次插入顺序。

## `set` 和 `multiset`

`set<T>` 保存唯一元素。重复添加同一个元素不会产生第二个元素：

```VeroScript
set<string> names = set<string>();
names.add("alice");
names.add("alice");
print(names.has("alice"));
```

`remove(value)` 删除元素，`clear()` 清空集合。`multiset<T>` 允许同一个值出现多次，并可以使用 `count(value)` 查询出现次数：

```VeroScript
multiset<int> numbers = {2, 1, 2, 3, 2};
print(numbers.count(2));
numbers.remove(2);
```

`remove(value)` 对 `multiset` 删除一个出现项。`ordered_multiset` 按不同值第一次出现的顺序保存其值序列。

## 队列、栈、优先队列和双端队列

| 类型 | 语义 | 常用操作 |
| --- | --- | --- |
| `queue<T>` | 先进先出 | `push`、`pop`、`front` |
| `stack<T>` | 后进先出 | `push`、`pop`、`top` |
| `priority_queue<T>` | 按优先级取出；当前实现优先取最大值 | `push`、`pop`、`top` |
| `deque<T>` | 两端插入和删除，也支持整数下标 | `push_front`、`push_back`、`pop_front`、`pop_back` |

例如，`queue<T>` 从尾部加入元素，从头部取出；`stack<T>` 从栈顶加入和取出。所有容器的当前数量都可以使用 `len` 获取。

## 映射遍历

映射可以按值或按键值对遍历：

```VeroScript
map<string, int> scores = map<string, int>();
scores["alice"] = 95;

for (int value : scores)
{
	print(value);
}

for (pair<string, int>& entry : scores)
{
	entry.second += 1;
}
```

也可以通过 `scores.keys()` 遍历键，再使用 `scores[key]` 访问值。无序映射的键顺序不能作为程序逻辑的依据。

### 快照和条目视图

`m.entries()` 返回值类型的 `array<pair<K, V>>` 快照数组。直接遍历 `m` 得到的 `pair<K, V>&` 是映射条目的可写视图。不要把 `m.entries()` 元素的引用当成映射内部条目的引用；应通过直接遍历映射条目或使用 `m[key]` 修改映射。

## `channel`

`channel<T>` 是用于并发任务之间通信的共享容器句柄。标准库 `concurrent.vs` 提供 `channel_send`、`channel_recv` 和 `channel_close` 函数：

```VeroScript
import "concurrent.vs";

channel<int> values = channel<int>();
std::concurrent::channel_send(values, 42);
int result = std::concurrent::channel_recv(values);
std::concurrent::channel_close(values);
```

通道通常与 `spawn`、`join` 和任务函数一起使用。阻塞行为、可传输类型和任务生命周期属于并发运行时文档，而不是普通容器操作的一部分。

容器长度及元素数量（包括 `multiset.count(value)`）返回非负 `int64`。Deque 索引使用 `int64`，map 键仍保留其声明的键类型。长度转换及范围规则见[内置函数](../standard-library/builtins.md)，通道数量和容量见[并发模块](../standard-library/concurrent.md)。

<!-- docs-navigation -->

---

[用户文档](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/zh-CN/index.md)

语言: [en-US](../../en-US/language-basics/containers.md) · [de-DE](../../de-DE/language-basics/containers.md) · [es-ES](../../es-ES/language-basics/containers.md) · [fr-FR](../../fr-FR/language-basics/containers.md) · [it-IT](../../it-IT/language-basics/containers.md) · [ja-JP](../../ja-JP/language-basics/containers.md) · [ko-KR](../../ko-KR/language-basics/containers.md) · [pt-BR](../../pt-BR/language-basics/containers.md) · [ru-RU](../../ru-RU/language-basics/containers.md) · [zh-CN](containers.md) · [zh-TW](../../zh-TW/language-basics/containers.md)
