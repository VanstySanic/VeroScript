# 引用和引用語意

引用是對已有儲存位置或控制代碼槽位的別名，不會建立新的獨立對象，也不擁有被引用對象。 VeroScript 的引用用於參數、局部別名、範圍遍歷、元素存取、引用傳回和 Lambda 引用擷取；它不是通用腳本指針，不支援指針運算。

## 引用參數

使用尾隨 `&` 宣告引用參數。呼叫端通常直接傳入實參而無須前綴；當所選形參為參考時，編譯器會自動繫結參考：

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

### 明確 `&x` 消歧

可以在呼叫點寫出 `&expression`，明確要求該實參必須繫結至參考形參：

- `&x` 會拒絕傳值形參以及沒有底層儲存位置的暫時值（且僅適用於函式／方法／建構函式呼叫實參，不適用於運算子運算式）。
- 當同一精確型別同時存在傳值多載 `f(T)` 與參考多載 `f(T&)` 時，`f(x)` 優先選擇傳值多載 `f(T)`（不修改 `x`），而 `f(&x)` 會無歧義地選擇參考多載 `f(T&)`。
- 當 `f(x)` 與 `f(&x)` 解析至同一宣告時，兩者繫結至同一個底層槽位並選擇相同的範本具現化。

由於一般呼叫（例如 `increment(value)`）會自動繫結 `int&`，呼叫端應注意接收 `T&` 的函式可能會寫回呼叫端變數。當多載集同時包含 `f(int&)` 與 `f(double)` 時，傳入 `int` 變數 `f(a)` 會優先選擇精確匹配的 `int&`，而非向 `double` 的數值轉換；若需強制呼叫傳值多載且不修改 `a`，請寫作 `f(cast<double>(a))`。

## 唯讀引用與兩層 `const`

對於純量、結構體等值型別，`const T&`（以及 `T const&`）表示唯讀參考。它可以繫結至 `const` 變數、可變變數或暫時值／轉換後的值（此時會建立一個呼叫作用域的暫時槽位）：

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

對於類別控制代碼（`class C`），`const` 獨立作用於目標物件與控制代碼槽位：

| 形參型別 | 可修改物件欄位？ | 可重新繫結呼叫端控制代碼槽位？ |
| --- | --- | --- |
| `C&` | 可以 | 可以 |
| `C const&` | 可以 | 不可以 |
| `const C&` | 不可以 | 可以 |
| `const C const&` | 不可以 | 不可以 |

將可變控制代碼 `C` 傳入 `const C const&` 時，編譯器會先將該控制代碼一次性轉換為呼叫作用域的唯讀暫時槽位，而非直接借用呼叫端的可變控制代碼槽位（與區域 `const C const&` 初始化語意一致）。透過其他可變控制代碼對原物件的修改依然可見，但在呼叫期間重新繫結呼叫端的原 `C` 變數不會重定向該形參。傳入 `const C` 變數時則直接借用原槽位。

可變引用不能綁定到唯讀物件或唯讀引用回傳值。如果函式只需要讀取對象，應優先使用 `const T&`（或 `const C const&`）。

### 自 0.6.1 `ref` 語法移轉

0.7.1 已移除 `ref` 關鍵字與 `ref x` 呼叫標記，請依下表更新宣告與呼叫：

| 0.6.1 語法 | 0.7.1 替代寫法 | 說明 |
| --- | --- | --- |
| `ref T`（值型別或類別） | `T&` | 可變槽位參考。 |
| `const ref T`（純量 / 結構體） | `const T&` | 唯讀值參考。 |
| `const ref C`（類別控制代碼） | `C const&` | **注意**：在 0.6.1 中 `const ref C` 固定控制代碼槽位但保持 `C` 物件可變；僅當希望物件與槽位皆唯讀時才使用 `const C const&`。 |
| `f(ref x)` | `f(x)` 或 `f(&x)` | 預設使用自動繫結 `f(x)`；需要明確消歧時使用 `f(&x)`。 |
| `catch (ref E e)` | `catch (E& e)` | 參考例外繫結。 |

## 局部引用別名

局部變數可以宣告為已有物件的引用別名：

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

`alias` 和 `view` 都指向 `value` 的儲存位置。引用變數不能脫離目標獨立存在，也不會因為宣告引用而複製目標物件。

## 範圍遍歷中的引用

普通範圍遍歷變數會以元素值接收資料。對於結構體等值類型，循環體內的修改不會寫回原容器：

```VeroScript
for (Point point : points)
{
	point.x = 0;
}
```

使用 `T&` 可以讓循環變數直接別名到原元素：

```VeroScript
for (Point& point : points)
{
	point.x = 0;
}
```

陣列、固定長度原生陣列、雙端佇列和映射值都支援引用範圍遍歷。對唯讀集合，應使用 `const T&`。

當映射遍歷需要同時存取鍵和值時，可以使用 `pair<K, V>&`；只需要值時可以遍歷 `V&`：

```VeroScript
for (pair<string, int>& entry : counts)
{
	entry.second += 1;
}
```

## 元素引用

陣列或映射元素可以直接作為引用實參：

```VeroScript
void bump(int& value)
{
	value += 1;
}

bump(values[0]);
bump(counts["total"]);
```

元素引用不會複製元素，函式傳回後透過引用產生的修改仍然保留在原始容器中。嵌套欄位和容器元素也可以形成引用路徑，但路徑中的每一層物件都必須仍然有效。

## 引用傳回

函式可以傳回可寫引用或只讀引用。引用回傳值是一個可繼續參與賦值、遞增或綁定的左值：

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

引用傳回必須指向仍然存在的儲存位置。可以傳回全域變數、容器元素、物件欄位或已有參考；不能傳回普通函式局部變數，因為函式退出後該堆疊儲存已經失效。可寫引用不能綁定到 `const` 引用回傳值。

類別控制代碼變數也可以透過引用回傳進行重新綁定：引用指向的是控制代碼槽位，而不是複製一個新物件。這個行為與類別本身的共享身分語意不同，應在 API 中明確說明。

## 引用與函式類型

引用方向是函式類型的一部分。函式值和 Lambda 的參數類型可以使用 `int&` 或 `const int&`；呼叫會自動繫結參考實參（也可使用明確 `&value` 進行消歧）：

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

## 帶參考的重載排序

存在多個可行重載時，編譯器使用 Pareto 支配規則逐參數比較：若某候選在所有參數上均不差於對方，且至少在一個參數上嚴格更優，則該候選勝出。

- **同型單參傳值優先**：當單參位置存在同型精確匹配的 `f(T)` 與 `f(T&)`（或 `f(const T&)`）時，`f(x)` 優先選擇傳值多載 `f(T)`（暫時值在 `f(T)` 與 `f(const T&)` 之間同樣選擇 `f(T)`）；需繫結參考並寫回時，於呼叫點明確寫作 `f(&x)`。僅存在 `f(T&)` 與 `f(const T&)` 時，可寫左值優先 `f(T&)`，唯讀左值優先 `f(const T&)`。精確匹配的 `T&` 仍優於隱式數值轉換（如對 `int` 變數，`f(int&)` 優於 `f(double)`）。
- **多參真歧義**：當不同參數位置各自偏向不同候選時（例如 `f(int, int&)` 與 `f(int&, int)` 在 `f(a, b)` 處），兩個候選互不支配，構成真歧義；應使用 `f(a, &b)` 或 `f(&a, b)` 明確選擇目標多載。
- **運算子運算式**：明確 `&x` 僅作為呼叫實參標記，不套用於運算子運算式（`a + b`、`a[i]`）。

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

## 限制和生命週期

- 可寫入參考參數不能宣告預設值；唯讀參考參數可使用支援的常值預設值，綁定呼叫端保存的暫存值。參考參數不能是可變參數。
- 引用不擁有對象，不進行指針運算，也不會自動延長一般對象的生命週期。
- `T&`、`T const&`、`const T&` 和 `const T const&` 會影響函式類型、重載和綁定檢查。
- 繫結至唯讀參考的暫時值存活至整個外層呼叫結束；傳回或擷取對暫時值的參考會被拒絕。
- 普通引用必須在目標儲存位置有效期間使用。
- Lambda 的引用擷取使用受管理的共享引用單元，可以安全地讓閉包離開定義它的函式；具體規則見[Lambda 和函式值](lambdas.md)。

完整的可執行範例請參閱[範例索引](../examples.md)中的參考範例。

容器元素參考借用原容器和原項目；重新綁定容器變數不會改變參考目標。原地賦值、尾端新增及插入其他鍵會保留目標；項目已失效或原位置已被其他元素佔用時，後續存取會回報無效參考。受管理的參考回傳與 Lambda 擷取繼續遵循既有生命週期規則。

<!-- docs-navigation -->

---

[使用者文件](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/zh-TW/index.md)

語言: [en-US](../../en-US/language-basics/references.md) · [de-DE](../../de-DE/language-basics/references.md) · [es-ES](../../es-ES/language-basics/references.md) · [fr-FR](../../fr-FR/language-basics/references.md) · [it-IT](../../it-IT/language-basics/references.md) · [ja-JP](../../ja-JP/language-basics/references.md) · [ko-KR](../../ko-KR/language-basics/references.md) · [pt-BR](../../pt-BR/language-basics/references.md) · [ru-RU](../../ru-RU/language-basics/references.md) · [zh-CN](../../zh-CN/language-basics/references.md) · [zh-TW](references.md)
