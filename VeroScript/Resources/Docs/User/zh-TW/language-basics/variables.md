# 變數

變數是具有名稱和類型、可以在執行階段儲存值的宣告。變數可以在模組、函式、程式碼區塊、結構體或類別中宣告。

## 宣告

變數宣告指定型別、名稱和初始化運算式：

```VeroScript
int count = 0;
int limit = 10;
string name = "VeroScript";
```

模組級變數、`const` 變數、`auto` 變數和參考在宣告時必須提供明確初始化運算式。明確型別的可變區域變數可以省略初始化運算式（例如 `int count;`），只要在所有控制流程路徑首次讀取前完成賦值即可；容器類區域變數省略初始化運算式時會執行預設建構。結構體和類別的欄位可以省略初始化運算式，此時使用對應型別的欄位預設值規則。

## 初始化

VeroScript 支援使用構造呼叫和花括號初始化：

```VeroScript
array<int> values = array<int>{1, 2, 3};
map<string, int> counts = map<string, int>();
```

使用者定義類型可以直接呼叫建構函式：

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

## 賦值

變數宣告完成後，可以透過賦值運算式修改其值：

```VeroScript
int value = 1;
value = 2;
value += 3;
```

賦值兩側的類型必須滿足語言規定的可轉換關係。賦值不會改變變數的靜態型別。

## 局部變數和全域變數

函式或程式碼區塊中的變數是局部變數。模組頂層宣告的變數是全域變數，可以被同一模組中的函式存取：

```VeroScript
int global_count = 0;

void increment()
{
	global_count += 1;
}
```

跨模組存取全域變數需要滿足模組匯入和匯出規則。變數的可見範圍與其作用域不同：作用域描述名稱在哪裡有效，可見性規則也會受到模組和存取修飾符影響。

## `auto`、`decltype` 與結構化繫結

`auto` 根據初始化運算式推導型別，支援等號（`=`）、圓括號直接初始化（`auto a(1)`）與單項花括號直接初始化（`auto b{1}`），也支援同型宣告群組（`auto x(1), y{2}, z = x + y;`）：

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

`auto` 變數必須初始化。空列表或多個元素的列表（`auto x{}`、`auto x{1, 2}`）、複製列表形式（`auto x = {1}`）、無目標型別的裸 `null`/`nullptr` 以及異型 `auto` 宣告群組（`auto a = 1, b = 2.0;`）都會被拒絕。推導完成後，變數維持其靜態型別。

### `decltype(expr)` 與 `decltype(auto)`

- **`decltype(expr)`** 擷取運算式 `expr` 的靜態型別，且**不會對 `expr` 求值**（`++x` 或函式呼叫等副作用皆不執行）。對一般變數名稱或欄位名稱 `x`，`decltype(x)` 取得其宣告型別；對帶內層括號的左值運算式 `(x)`，`decltype((x))` 得到參考型別（`T&` 或 `const T&`）。
- **`decltype(auto)`** 依 `decltype` 規則精確保留參考與限定，而一般 `auto` 會剝離參考與頂層 `const`。直接初始化的圓括號分隔符（`decltype(auto) v(a);`）不算運算式內層括號，因此 `v` 推導為值副本，而 `decltype(auto) r = (a);` 推導為 `int&`：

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

### 區域結構化繫結

單層結構化繫結可將 `pair<A, B>`、定長陣列與滿足條件的聚合結構體分解為區域變數（`auto [a, b] = ...;` 為傳值副本，`auto& [c, d] = ...;` 或 `const auto& [c, d] = ...;` 為參考繫結）：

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

來源運算式僅求值一次。不支援多層巢狀解構（如 `auto [a, [b, c]] = ...;`）或動態長度容器（`array<T>`）。

## 確定賦值、雙層 `const` 與保留字 `null`

- **確定賦值**：明確型別的可變區域變數允許先宣告、於首次讀取前賦值。編譯器依完整控制流程圖（CFG）拒絕任意未賦值路徑上的讀取，涵蓋分支、可能零次執行的迴圈、多載運算子擲出例外邊、具型別 `catch` 順序、巢狀 `try`/`finally` 與反向 `goto` 鏈；結構體區域變數的首次完整賦值視為建構，後續賦值呼叫賦值運算子。完整範例見 [examples/definite_assignment.vs](../../../../Scripts/examples/definite_assignment.vs)。
- **雙層 `const`（裸控制碼與包裝值型別）**：
  - 對於**裸類別或介面控制碼**（`class C`、`interface I`）：`const C` 表示目標物件唯讀（控制碼槽位可重繫結），`C const` 表示控制碼槽位不可重繫結（目標物件可變），`const C const` 表示槽位與目標皆不可變。
  - 對於**包裝值型別**（`shared<T>`、`handle<T>`、`weak<T>`、`optional<T>`）：外層 `const` 限定包裝值槽位本身，內層 `const` 限定所包裝載荷。例如 `const shared<C>` 禁止重繫結包裝槽位（目標物件 `C` 仍可變），`shared<const C>` 禁止透過該包裝修改目標物件（槽位仍可重繫結），`const shared<const C>` 則同時固定槽位與目標。
  - `readonly<T>` 已移除，該名稱僅保留用於輸出遷移診斷。

```VeroScript
// 裸類別控制碼：
const Node view = Node();         // 目標唯讀，槽位可重繫結
Node const fixed = Node();        // 槽位固定，目標可變
const Node const locked = Node(); // 槽位與目標皆唯讀

// 包裝值型別：
const shared<Node> fixed_wrapper = shared<Node>(Node());          // 包裝槽位固定，目標可變
shared<const Node> readonly_payload = shared<const Node>(Node()); // 目標唯讀，槽位可重繫結
```

- **保留字 `null`**：`null` 是與 `nullptr` 等價的空控制碼字面量保留字，不再允許作為識別字使用。

<!-- docs-navigation -->

---

[使用者文件](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/zh-TW/index.md)

語言: [en-US](../../en-US/language-basics/variables.md) · [de-DE](../../de-DE/language-basics/variables.md) · [es-ES](../../es-ES/language-basics/variables.md) · [fr-FR](../../fr-FR/language-basics/variables.md) · [it-IT](../../it-IT/language-basics/variables.md) · [ja-JP](../../ja-JP/language-basics/variables.md) · [ko-KR](../../ko-KR/language-basics/variables.md) · [pt-BR](../../pt-BR/language-basics/variables.md) · [ru-RU](../../ru-RU/language-basics/variables.md) · [zh-CN](../../zh-CN/language-basics/variables.md) · [zh-TW](variables.md)
