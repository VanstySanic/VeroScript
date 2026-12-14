# 重載解析

當同一作用域中存在多個同名函式、方法或運算子時，編譯器會根據呼叫上下文選擇唯一的可呼叫候選。

## 候選函式

重載解析首先根據名稱和呼叫形式收集候選，然後檢查：

- 參數數量是否匹配；
- 實參型別是否符合參數型別的轉換規則；
- 參考繫結規則（`T&`、`const T&` 以及選用的明確 `&x` 標記）是否滿足；
- 泛型類型／值參數是否能夠推導，且所有 `where`、concept 簡寫與尾置 `requires` 約束是否滿足；
- 預設參數是否能夠補齊省略的位置。

傳回類型通常不單獨用於區分同名重載：

```VeroScript
int parse(int value)
{
	return value;
}

string parse(string value)
{
	return value;
}
```

提供實參時，編譯器根據實參型別和可用轉換選擇更匹配的候選；如果沒有候選或多個候選同樣匹配，編譯會報告診斷。

候選匹配會考慮隱式轉換，包括相容的數值轉換和未標記為 `explicit` 的單值轉換建構函式。`explicit` 建構函式不會參與普通指派或引數轉換；需要透過直接建構或 `cast<T>` 明確要求。編譯器不會串聯多個使用者自訂轉換。

## 引用參數

一般呼叫會自動繫結參考參數；明確 `&x` 實參要求目標為參考參數，並拒絕傳值參數或暫時值：

```VeroScript
void update(int& value)
{
	value = value + 1;
}

void update(const int& value)
{
	print(value);
}

int number = 1;
update(number); // 選擇 int&（可寫左值優先匹配 T& 而非 const T&）
```

多個可行重載採用 Pareto 支配規則兩兩比較：若某候選在所有參數上均不差於對方，且至少在一個參數上嚴格更優，則該候選勝出：

- **同型單參傳值優先**：當單參位置存在同型精確匹配的 `f(T)` 與 `f(T&)`（或 `f(const T&)`）時，`f(x)` 優先選擇傳值 `f(T)`（暫時值在 `f(T)` 與 `f(const T&)` 之間亦選擇 `f(T)`）；需選擇參考多載時寫作 `f(&x)`。僅存在 `f(T&)` 與 `f(const T&)` 時，可寫左值優先 `f(T&)`，唯讀左值優先 `f(const T&)`。兩者皆優於隱式數值轉換（例如對 `int` 變數 `a`，`f(int&)` 優於 `f(double)`；若需選擇 `f(double)`，請寫成 `f(cast<double>(a))`）。
- **多參真歧義**：當不同參數位置各有優劣時（例如 `f(int, int&)` 與 `f(int&, int)` 在 `f(a, b)` 處），兩候選互不支配，構成真歧義；需使用 `f(a, &b)` 或 `f(&a, b)` 消歧。
- **呼叫點 `&x` 不套用於運算子**：明確 `&x` 僅用於函式、方法與建構函式實參，不適用於運算子運算式（`a + b`、`a[i]`）。

## 泛型重載

泛型候選只有在類型參數能夠確定、約束滿足且參數可轉換時才有效：

```VeroScript
T identity<T>(T value)
{
	return value;
}

int number = identity(42);
string text = identity<string>("text");
```

需要消除推導歧義時，可以提供明確類型參數，或調整函式參數使目標類型能夠確定。

## 運算子重載

運算子重載遵循相同的 Pareto 候選匹配規則（包含同型單運算元傳值優先與多運算元各有優劣的真歧義），但不適用函式實參的 `&x` 標記。成員運算子包含隱含的目前對象，非成員運算子函式使用明確運算元；參數和傳回類型必須滿足該運算子的實作規則。運算子重載的宣告方式請參閱[運算子](../language-basics/operators.md)。

<!-- docs-navigation -->

---

[使用者文件](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/zh-TW/index.md)

語言: [en-US](../../en-US/language-reference/overload-resolution.md) · [de-DE](../../de-DE/language-reference/overload-resolution.md) · [es-ES](../../es-ES/language-reference/overload-resolution.md) · [fr-FR](../../fr-FR/language-reference/overload-resolution.md) · [it-IT](../../it-IT/language-reference/overload-resolution.md) · [ja-JP](../../ja-JP/language-reference/overload-resolution.md) · [ko-KR](../../ko-KR/language-reference/overload-resolution.md) · [pt-BR](../../pt-BR/language-reference/overload-resolution.md) · [ru-RU](../../ru-RU/language-reference/overload-resolution.md) · [zh-CN](../../zh-CN/language-reference/overload-resolution.md) · [zh-TW](overload-resolution.md)
