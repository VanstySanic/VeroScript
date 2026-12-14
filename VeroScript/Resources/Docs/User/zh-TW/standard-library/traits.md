# 編譯期型別萃取 — `std::traits`

模組檔案：`traits.vs`

`std::traits`（以及根限定寫法 `::std::traits`）提供 21 項編譯期型別查詢與型別變換。腳本可直接 `import "traits.vs";`，或透過 `import "core.vs";` 取得同一組宣告。可見性遵循一般模組規則：相依方的私有匯入不會自動向呼叫方公開，僅寫命名空間限定也不能替代匯入。

`std::traits` 與 `std::i18n` 完全獨立，可在同一程式中同時匯入並使用，語言目錄、快照與型別萃取結果互不影響。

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

## 21 項查詢與變換入口

所有布林判斷均採用無執行期實參的編譯期呼叫形式（`std::traits::query<...>()`），求值為布林常數，不執行任何建構、轉換或回呼；型別變換採用 `*_t<T>` 後綴。不提供 `_v` 變數範本、`::value` 包裝類別或使用者特化。

| 入口 | 判定與變換語意 |
| --- | --- |
| `is_same<A, B>()` | 正規化別名後按完整型別身分比較，保留參考、雙層 `const` 限定、列舉身分與閉合泛型實參。 |
| `is_reference<T>()` | 僅當 `T` 本身為參考型別時為 `true`。 |
| `is_integral<T>()` | Core 有號與無號整數型別集合（含 `char`）；不將 `bool`、列舉或自訂結構計入。 |
| `is_floating_point<T>()` | 僅對 `float` 與 `double` 為 `true`。 |
| `is_arithmetic<T>()` | `is_integral<T>()` 與 `is_floating_point<T>()` 的聯集。 |
| `is_class<T>()` | 腳本類別及按類別註冊的宿主型別（含裸類別控制代碼）；不含介面。 |
| `is_struct<T>()` | 腳本結構及按結構註冊的宿主型別。 |
| `is_enum<T>()` | 腳本與宿主列舉型別。 |
| `is_interface<T>()` | 腳本與宿主介面型別。 |
| `is_shared<T>()` | 標準 `std::shared<U>` / `std::handle<U>` 包裝型別（兩者同型）。不匹配裸類別控制代碼、`weak<U>` 或使用者同名型別；不設同義 `is_handle`。 |
| `is_weak<T>()` | 標準 `std::weak<U>` 弱參考包裝型別。 |
| `is_const<T>()` | 對非參考型別與槽位限定一致；對參考型別本身始終傳回 `false`。 |
| `is_slot_const<T>()` | 直接儲存槽是否為 `const`（允許穿透一層參考，不穿透包裝載荷）。 |
| `is_object_const<T>()` | 類別或介面控制代碼所指物件是否為 `const`（允許穿透一層參考，不穿透包裝載荷；非類別非介面型別為 `false`）。 |
| `remove_reference_t<T>` | 移除一層參考（`T&` → `T`）。 |
| `remove_const_t<T>` | 移除非參考型別的最外層儲存槽 `const`（`const C const` → `const C`）。對參考以及內層物件/載荷限定保持原樣。 |
| `add_const_t<T>` | 為非參考型別加上最外層儲存槽 `const`（`C` → `C const`）。對參考保持原樣。 |
| `remove_cvref_t<T>` | 先移除一層參考，再移除最外層儲存槽 `const`（`const C const&` → `const C`）。 |
| `is_convertible<From, To>()` | 按一般隱式傳參繫結檢查能否從 `From` 轉換至 `To`。`is_convertible<void, void>()` 為 `true`，單邊 `void` 為 `false`。 |
| `is_constructible<T, Args...>()` | 按完整目標型別的小括號直接初始化 `T(args...)` 檢查（`Args...` 可為空，對應 `T()`）。`void` 不可建構。 |
| `is_copy_constructible<T>()` | 按同型唯讀來源槽的傳值複製檢查（類別按控制代碼複製；`void` 為 `false`）。 |

數值分類、宣告種類與包裝分類均忽略最外層 `const`，不剝離參考，也不穿透包裝載荷。

## `const` 限定查詢矩陣

對於類別 `C`，裸控制代碼區分所指物件唯讀（左側 `const`）與控制代碼槽唯讀（右側 `const`）：

| 查詢型別 | `is_const` | `is_slot_const` | `is_object_const` |
| --- | --- | --- | --- |
| `C` | `false` | `false` | `false` |
| `const C` | `false` | `false` | `true` |
| `C const` | `true` | `true` | `false` |
| `const C const` | `true` | `true` | `true` |
| `C&` | `false` | `false` | `false` |
| `const C&` | `false` | `false` | `true` |
| `C const&` | `false` | `true` | `false` |
| `const C const&` | `false` | `true` | `true` |

對於包裝型別，`const shared<C>` 僅使包裝槽本身唯讀；`shared<const C>` 需明確查詢載荷型別才能觀察其物件唯讀性。對於一般值型別（純量與結構），前置 `const T` 與後置 `T const` 等價。

## 受限參考運算元與使用規則

- **參考運算元**：僅在名稱解析確認屬於 `std::traits` 入口後，其範本型別實參位置才可直接接受 `int&`、`decltype((x))` 等參考型別；一般範本、容器（如 `array<T>`）、欄位與一般型別別名仍維持原有參考限制。
- **巢狀萃取**：保留參考的變換結果（如 `remove_const_t<const int&>`）可直接傳給外層 `std::traits` 查詢（例如 `std::traits::is_reference<std::traits::remove_const_t<const int&>>()` 為 `true`），但不能放進禁止參考的位置（如 `array<std::traits::remove_const_t<const int&>>` 仍會被拒絕）。
- **編譯期求值**：可用於 `if constexpr`、`concept`、`requires`、`constexpr` 常數、明確範本 Lambda 與參數包折疊。查詢 `double` 或 `int&` 僅檢查型別本身，不讀取執行期值，也不放寬 `constexpr` 的值運算邊界。
- **能力查詢語意**：`is_convertible`、`is_constructible` 與 `is_copy_constructible` 按無特權呼叫者判定；遇到刪除、私有存取受限、歧義或約束不滿足時傳回 `false`，且不執行建構、轉換或回呼。`explicit` 單參建構滿足 `is_constructible`，但 `is_convertible` 傳回 `false`。

<!-- docs-navigation -->

---

[使用者文件](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/zh-TW/index.md)

語言: [en-US](../../en-US/standard-library/traits.md) · [de-DE](../../de-DE/standard-library/traits.md) · [es-ES](../../es-ES/standard-library/traits.md) · [fr-FR](../../fr-FR/standard-library/traits.md) · [it-IT](../../it-IT/standard-library/traits.md) · [ja-JP](../../ja-JP/standard-library/traits.md) · [ko-KR](../../ko-KR/standard-library/traits.md) · [pt-BR](../../pt-BR/standard-library/traits.md) · [ru-RU](../../ru-RU/standard-library/traits.md) · [zh-CN](../../zh-CN/standard-library/traits.md) · [zh-TW](traits.md)
