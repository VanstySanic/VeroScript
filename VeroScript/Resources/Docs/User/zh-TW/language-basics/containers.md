# 容器

VeroScript 的容器類型使用泛型參數來描述元素類型或鍵值類型。除固定長度原生陣列外，容器通常以共享控制代碼表示；將容器賦給另一個變數時，兩個變數可以指向同一個容器物件。

## 容器的共同規則

容器透過尖括號寫出類型參數，同時支援等號列表（`= {...}`）與直接花括號初始化（`array<int> values{1, 2, 3};`，元素嚴格從左到右求值），並可使用 `len` 取得元素數量：

```VeroScript
array<int> values{1, 2, 3};
map<string, int> counts = map<string, int>();
auto item = pair(1, "x");

print(len(values));
print(len(counts));
print(item.first);
```

內建 `pair<A, B>` 支援雙值建構與 CTAD（`pair(1, "x")` / `pair{1, "x"}`），也可使用區域結構化繫結解構（`auto [k, v] = item;`）。容器元素必須符合宣告的元素型別；錯誤的下標或映射鍵型別（例如用 `string` 或 `int64` 存取 `map<int, int>`）會在編譯期直接拒絕。結構體等值型別在插入時會按值複製，類別和其他控制代碼型別保留其控制代碼語意。

大多數容器支援範圍遍歷。使用值類型循環變數時，循環變數是元素的值副本；使用 `T&` 時，可以透過循環變數修改容器中的元素。映射容器也支援值遍歷、鍵遍歷和鍵值對遍歷。

## `map` 和 `ordered_map`

`map<K, V>` 是鍵值映射，使用下標存取值：

```VeroScript
map<string, int> scores = map<string, int>();
scores["alice"] = 95;
scores["bob"] = 88;

print(scores["alice"]);
print(scores.has("bob"));
```

常用操作包括：

| 操作 | 說明 |
| --- | --- |
| `m[key]` | 讀取或寫入鍵對應的值 |
| `key in m` | 判斷鍵是否存在（成員運算子；亦適用於集合） |
| `m.has(key)` | 判斷鍵是否存在 |
| `m.remove(key)` | 刪除鍵，傳回是否刪除成功 |
| `m.keys()` | 回傳鍵組成的 `array<K>` |
| `m.values()` | 傳回值組成的 `array<V>` |
| `m.entries()` | 傳回鍵值對組成的陣列 |
| `m.clear()` | 清空對映 |
| `len(m)` | 傳回目前鍵的數量 |

`map` 是無序映射，`keys()` 的遍歷順序未定義。 `ordered_map` 按鍵第一次插入的順序儲存鍵；更新已有鍵的值不會改變該鍵的位置。

指令碼 `class` 可以作為映射的鍵或集合的元素，適用於有序容器及允許重複的變體。容器強持有這些物件，並依實例身分判斷是否相同。欄位值相同的兩個實例仍是不同的鍵。空指令碼參考沒有鍵身分。

## 鍵准入規則、標準 concept 與指令碼結構體鍵

全部七種關聯容器（`map`、`ordered_map`、`multimap`、`ordered_multimap`、`set`、`multiset`、`ordered_multiset`）共用同一套統一的鍵准入檢查。使用 `using` 或 `typedef` 宣告的型別別名（例如 `using Index = int;`）在直接宣告（`map<Index, int>`、`set<Index>`）與泛型具現化中皆可透明解析。

### 支援的鍵類別

| 鍵類別 | 相等性與儲存規則 |
| --- | --- |
| 內建純量與字串 | `char`、`int`、`unsigned int`、`int64`、`uint64`、`string`、`wstring`（及其別名）按值比較。 |
| 列舉 | 作用域列舉與合規宿主列舉保留列舉型別身分並按值比較。 |
| 指令碼類別、宿主類別、`shared<T>` / `handle<T>` | 強持有並依**執行個體或包裝身分**比較，忽略欄位及任意使用者自訂的 `operator==` 或 `hash()`。空控制代碼或無效控制代碼會被拒絕。 |
| 宿主結構體 | 當宿主為該型別註冊了複製、相等性與雜湊回呼時按拷貝儲存。 |
| 指令碼結構體 | 滿足下方 v1 值鍵契約時，作為**獨立值快照**儲存並按值比較。 |
| 拒絕的型別 | `bool`、`float`、`double`、`variant`、介面、`weak<T>` 與動態容器不能作為鍵。 |

### `std::Equatable<T>`、`std::Hashable<K>`、`std::hash` 與 `std::key_equal`

`std` 命名空間提供兩個獨立的單參數 concept 與兩個鍵協定函式：

- `std::Equatable<T>`：當 `requires(const T a, const T b) { { a == b } -> bool; }` 成立時滿足。
- `std::Hashable<K>`：當 `K` 具備完整的容器鍵協定時滿足。刪除了 `operator==` 的類別仍滿足 `std::Hashable<K>`（依身分）但不滿足 `std::Equatable<K>`；僅宣告 `operator==` 的結構體滿足 `std::Equatable<T>` 但不滿足 `std::Hashable<T>`。
- `std::hash(k) -> uint64` 與 `std::key_equal(a, b) -> bool`：呼叫與關聯容器完全一致的鍵協定（自動唯讀借用；亦支援明確 `std::hash<K>(k)` / `std::key_equal<K>(a, b)`）。

### 指令碼結構體值鍵（v1 契約）

將指令碼 `struct K` 用作映射鍵或集合元素時須滿足：

1. **必需方法**：`K` 必須宣告公開、未刪除、非範本的 `bool operator==(const K& other) const`（可為 `= default`）與 `uint64 hash() const`。僅靠隱式逐成員相等不足以作為鍵。
2. **可拷貝值欄位**：`K` 必須支援逐成員拷貝（隱式或 `= default` 拷貝建構函式；允許自訂一般建構函式，不要求預設建構函式）。執行個體欄位與基底欄位可為整數、`char`、`bool`、`string`、列舉或巢狀的可拷貝指令碼結構體。v1 結構體鍵拒絕參考欄位、`mutable` 欄位、浮點欄位（`float`/`double`）、類別控制代碼、包裝器、容器以及使用者自訂拷貝建構函式或解構函式。
3. **雜湊一致性義務**：`operator==` 須滿足自反性、對稱性與傳遞性，且 `std::key_equal(a, b)` 必須蘊含 `std::hash(a) == std::hash(b)`。兩個方法都必須穩定且無可見副作用。雜湊值不保證跨處理程序、跨架構或跨版本穩定。
4. **快照、可變性與重入保護**：插入結構體鍵時會保存獨立快照；修改呼叫端變數或 `keys()` / `entries()` 傳回的副本不會改變已儲存的鍵。直接遍歷映射項目（`pair<K, V>&`）時禁止修改 `.first`。在鍵的 `hash()` 或 `operator==` 執行期間重入同一容器會被拒絕，且例外不會破壞容器原有狀態。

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
		return cast<uint64>(id & 1); // 刻意讓 1 與 3 發生雜湊衝突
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
	print(std::hash(a) == std::hash(c)); // true（衝突）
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

`multimap<K, V>` 允許一個鍵對應多個值。使用 `add` 追加值，下標存取傳回該鍵對應的 `array<V>`：

```VeroScript
multimap<string, int> grouped = multimap<string, int>();
grouped.add("alpha", 1).add("alpha", 2);

print(grouped["alpha"][0]);
print(len(grouped["alpha"]));
```

`remove(key)` 會刪除該鍵下的全部值。 `ordered_multimap` 額外保持不同鍵的首次插入順序。

## `set` 和 `multiset`

`set<T>` 儲存唯一元素。重複加入同一個元素不會產生第二個元素：

```VeroScript
set<string> names = set<string>();
names.add("alice");
names.add("alice");
print(names.has("alice"));
```

`remove(value)` 刪除元素，`clear()` 清空集合。 `multiset<T>` 允許同一個值出現多次，並且可以使用 `count(value)` 查詢出現次數：

```VeroScript
multiset<int> numbers = {2, 1, 2, 3, 2};
print(numbers.count(2));
numbers.remove(2);
```

`remove(value)` 對 `multiset` 刪除一個出現項目。 `ordered_multiset` 以不同值第一次出現的順序儲存其值序列。

## 佇列、堆疊、優先佇列和雙端佇列

| 類型 | 語意 | 常用操作 |
| --- | --- | --- |
| `queue<T>` | 先進先出 | `push`、`pop`、`front` |
| `stack<T>` | 後進先出 | `push`、`pop`、`top` |
| `priority_queue<T>` | 依優先權取出；目前實作優先取最大值 | `push`、`pop`、`top` |
| `deque<T>` | 兩端插入與刪除，也支援整數下標 | `push_front`、`push_back`、`pop_front`、`pop_back` |

例如，`queue<T>` 從尾部加入元素，從頭部取出；`stack<T>` 從堆疊頂部加入和取出。所有容器的目前數量都可以使用 `len` 取得。

## 映射遍歷

映射可以按值或按鍵值對遍歷：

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

也可以透過 `scores.keys()` 遍歷鍵，再使用 `scores[key]` 存取值。無序映射的鍵順序不能作為程式邏輯的依據。

### 快照和項目檢視

`m.entries()` 返回值型別的 `array<pair<K, V>>` 快照陣列。直接遍歷 `m` 取得的 `pair<K, V>&` 是映射項目的可寫入檢視。不要把 `m.entries()` 元素的引用當作映射內部項目的引用；應透過直接遍歷映射項目或使用 `m[key]` 修改映射。

## `channel`

`channel<T>` 是用於並發任務之間通訊的共用容器控制代碼。標準函式庫 `concurrent.vs` 提供 `channel_send`、`channel_recv` 和 `channel_close` 函式：

```VeroScript
import "concurrent.vs";

channel<int> values = channel<int>();
std::concurrent::channel_send(values, 42);
int result = std::concurrent::channel_recv(values);
std::concurrent::channel_close(values);
```

通道通常與 `spawn`、`join` 和任務函式一起使用。阻塞行為、可傳輸型別和任務生命週期屬於並發執行階段文件，而不是普通容器操作的一部分。

容器長度及元素數量（包含 `multiset.count(value)`）傳回非負 `int64`。Deque 索引使用 `int64`，map 鍵仍保留其宣告的鍵型別。長度轉換及範圍規則請見[內建函式](../standard-library/builtins.md)，通道數量和容量請見[並行模組](../standard-library/concurrent.md)。

<!-- docs-navigation -->

---

[使用者文件](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/zh-TW/index.md)

語言: [en-US](../../en-US/language-basics/containers.md) · [de-DE](../../de-DE/language-basics/containers.md) · [es-ES](../../es-ES/language-basics/containers.md) · [fr-FR](../../fr-FR/language-basics/containers.md) · [it-IT](../../it-IT/language-basics/containers.md) · [ja-JP](../../ja-JP/language-basics/containers.md) · [ko-KR](../../ko-KR/language-basics/containers.md) · [pt-BR](../../pt-BR/language-basics/containers.md) · [ru-RU](../../ru-RU/language-basics/containers.md) · [zh-CN](../../zh-CN/language-basics/containers.md) · [zh-TW](containers.md)
