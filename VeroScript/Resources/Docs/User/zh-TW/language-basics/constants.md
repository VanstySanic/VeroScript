# 常數

常數是不能透過指定名稱修改的變數或成員。 VeroScript 使用 `const` 宣告常數。

`const` 表示唯讀，不要求編譯期初始化。需要支援範圍內的純量值在編譯時確定時，使用 [constexpr](../language-reference/constexpr.md)。

## 常數變數

`const` 可以用於局部變數和模組級變數。常數必須在宣告時初始化：

```VeroScript
const int max_count = 100;

int main()
{
	const string product_name = "VeroScript";
	print(product_name);
}
```

常數初始化完成後，就不能再透過該名稱賦值：

```VeroScript
const int limit = 10;
// limit = 20; // Compile error.
```

常量的類型仍然是宣告中指定的類型。 `const` 不會把值轉換成另一種類型，也不會改變其作用域。

## 常數成員

結構體或類別可以宣告常數欄位：

```VeroScript
class Settings
{
public:
	const int version = 1;
};
```

非靜態欄位（無論是否帶有宣告預設值）都可以在建構初始化列表中初始化或覆寫：

```VeroScript
struct Settings
{
	const int version = 1;

	Settings()
	{
	}

	Settings(int initial_version)
		: version(initial_version)
	{
	}
};

int main()
{
	Settings a = Settings();
	Settings b = Settings(7);
	assert(a.version == 1 && b.version == 7);
	return 0;
}
```

初始化列表只能命名目前型別直接宣告的執行個體欄位。建構初始化列表中的直接基底類別項目會先執行；接著，該列表中的欄位項目依欄位宣告順序執行，最後才執行建構函式主體。當建構初始化列表明確初始化一個已有宣告預設值的欄位（`x(expr)`、`x{expr}`、`x()` 或 `x{}`）時，宣告預設值不會求值（執行 0 次）；列表中省略的欄位繼續使用宣告預設值。同一欄位不能在同一列表中重複出現。建構函式主體內的寫入仍屬於一般指派，因此不能修改 `const` 欄位。

## 雙層 `const` 與包裝器權限表

對於純量與結構體等值型別，前置 `const T` 與後置 `T const` 等價。對於類別控制代碼（`class C`）和共用包裝器（`shared<T>` / `handle<T>`），外層 `const` 與內層 `const` 分別約束不同權限：

| 宣告型別 | 可否改綁槽位／包裝器？ | 可否修改目標物件／載荷？ | 說明 |
| --- | --- | --- | --- |
| `C` | 可以 | 可以 | 控制代碼槽可變，所指物件可變。 |
| `const C` | 可以 | 不可以 | 控制代碼槽可重新繫結，所指物件唯讀。 |
| `C const` | 不可以 | 可以 | 控制代碼槽不可改綁，所指物件仍可寫。 |
| `const C const` | 不可以 | 不可以 | 控制代碼槽與所指物件皆唯讀。 |
| `const shared<int>` | 不可以 | 不可以 | 包裝槽唯讀，不能經此路徑修改整數載荷。 |
| `const shared<C>`（或 `const handle<C>`） | 不可以 | 可以 | 包裝槽不可更換載荷，但內部可變 `C` 物件仍可寫。 |
| `shared<const C>`（或 `handle<const C>`） | 可以 | 不可以 | 包裝槽可換綁，但所指 `C` 物件唯讀。 |
| `const shared<const C>` | 不可以 | 不可以 | 包裝槽與所指 `C` 物件皆唯讀。 |

包裝器不開放隱式欄位轉送；存取載荷欄位請明確使用 `.value.field` 或 `.get().field`（合法方法呼叫照常轉送）。

## `const` 成員函式

成員函式可以在參數列表後使用 `const`，表示函式不能修改目前物件的可變狀態：

```VeroScript
class Counter
{
public:
	int value = 0;

	int get() const
	{
		return value;
	}
};
```

`const` 成員函式適合用於查詢物件狀態。是否能夠呼叫某個成員函式，由目前物件的常數屬性和函式的 `const` 修飾共同決定。

### `mutable` 例外

```VeroScript
struct Label
{
	string source;
	mutable string cached;

	string text() const
	{
		if (cached == "")
		{
			cached = source;
		}
		return cached;
	}
};
```

此例外只適用於標記的欄位。它不會讓 const 物件整體可寫，也不會保證並行存取安全。`mutable` 欄位不能同時是 `const`、`static` 或參考欄位。

<!-- docs-navigation -->

---

[使用者文件](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/zh-TW/index.md)

語言: [en-US](../../en-US/language-basics/constants.md) · [de-DE](../../de-DE/language-basics/constants.md) · [es-ES](../../es-ES/language-basics/constants.md) · [fr-FR](../../fr-FR/language-basics/constants.md) · [it-IT](../../it-IT/language-basics/constants.md) · [ja-JP](../../ja-JP/language-basics/constants.md) · [ko-KR](../../ko-KR/language-basics/constants.md) · [pt-BR](../../pt-BR/language-basics/constants.md) · [ru-RU](../../ru-RU/language-basics/constants.md) · [zh-CN](../../zh-CN/language-basics/constants.md) · [zh-TW](constants.md)
