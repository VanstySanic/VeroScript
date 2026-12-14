# 定数

定数は、宣言された名前によって変更できない変数またはメンバーです。 VeroScript は定数に `const` を使用します。

`const` は読み取り専用を指定し、コンパイル時初期化は要求しません。対応するスカラー値をコンパイル時に確定するには [constexpr](../language-reference/constexpr.md) を使用します。

## 定数変数

`const` は、ローカル変数およびモジュールレベル変数に使用できます。定数は宣言時に初期化する必要があります。

```VeroScript
const int max_count = 100;

int main()
{
	const string product_name = "VeroScript";
	print(product_name);
}
```

初期化後は、その名前を使用して定数を割り当てることはできません。

```VeroScript
const int limit = 10;
// limit = 20; // Compile error.
```

定数には、その宣言に記述された型がそのまま残ります。 `const` は、値を変換したり、そのスコープを変更したりしません。

## 定数メンバー

構造体またはクラスは定数フィールドを宣言できます。

```VeroScript
class Settings
{
public:
	const int version = 1;
};
```

非静的フィールド（宣言既定初期化子の有無を問いません）は、コンストラクター初期化リストで初期化または上書きできます。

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

初期化リストで指定できるのは、現在の型が直接宣言したインスタンスフィールドだけです。コンストラクター初期化リスト内の直接の基本型項目が先に実行され、その後、このリスト内のフィールド項目がフィールドの宣言順に実行されてから、コンストラクター本体が実行されます。宣言既定値も持つフィールドをコンストラクター初期化リストで明示的に初期化した場合（`x(expr)`、`x{expr}`、`x()`、または `x{}` を使用）、宣言既定値はスキップされます（0 回評価）。省略されたフィールドは引き続き宣言既定値を使用します。同じ初期化リストに同じフィールドを二度指定することはできません。コンストラクター本体での書き込みは通常の代入のままなので、`const` フィールドを変更できません。

## 2 層 `const` とラッパーの権限

値型（スカラーおよび構造体）では、前置 `const T` と後置 `T const` は等価です。クラスハンドル（`class C`）と共有ラッパー（`shared<T>` / `handle<T>`）では、外側の `const` と内側の `const` が異なる権限を制御します。

| 宣言 | スロット／ラッパーを再束縛できるか？ | 対象オブジェクト／ペイロードを変更できるか？ | 備考 |
| --- | --- | --- | --- |
| `C` | はい | はい | 可変ハンドルスロットかつ可変オブジェクト。 |
| `const C` | はい | いいえ | ハンドルスロットは再束縛可能、対象オブジェクトは読み取り専用。 |
| `C const` | いいえ | はい | ハンドルスロットは固定、対象オブジェクトは引き続き可変。 |
| `const C const` | いいえ | いいえ | ハンドルスロットと対象オブジェクトの両方が読み取り専用。 |
| `const shared<int>` | いいえ | いいえ | ラッパースロットは読み取り専用、この経路から整数ペイロードは変更不可。 |
| `const shared<C>`（または `const handle<C>`） | いいえ | はい | ラッパースロットは別のペイロードへ再束縛不可、内部の可変 `C` オブジェクトは引き続き書き込み可能。 |
| `shared<const C>`（または `handle<const C>`） | はい | いいえ | ラッパースロットは再束縛可能、参照先の `C` オブジェクトは読み取り専用。 |
| `const shared<const C>` | いいえ | いいえ | ラッパースロットと参照先の `C` オブジェクトの両方が読み取り専用。 |

ラッパー型はフィールドアクセスを暗黙的に転送しません。フィールドには `.value.field` または `.get().field` 経由でアクセスしてください（メソッドは仕様どおり転送されます）。

## `const` メンバー関数

メンバー関数は、パラメーター リストの後に `const` を使用して、現在のオブジェクトの可変状態を変更できないことを示すことができます。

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

Const メンバー関数はクエリに適しています。メンバー関数を呼び出せるかどうかは、オブジェクトの定数と関数の `const` 修飾子によって決まります。

### `mutable` の例外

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

この例外は指定したフィールドだけに適用されます。const オブジェクト全体を書き換え可能にしたり、並行アクセスの安全性を保証したりするものではありません。`mutable` フィールドを `const`、`static`、参照フィールドと併用することはできません。

<!-- docs-navigation -->

---

[ユーザー文書](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/ja-JP/index.md)

言語: [en-US](../../en-US/language-basics/constants.md) · [de-DE](../../de-DE/language-basics/constants.md) · [es-ES](../../es-ES/language-basics/constants.md) · [fr-FR](../../fr-FR/language-basics/constants.md) · [it-IT](../../it-IT/language-basics/constants.md) · [ja-JP](constants.md) · [ko-KR](../../ko-KR/language-basics/constants.md) · [pt-BR](../../pt-BR/language-basics/constants.md) · [ru-RU](../../ru-RU/language-basics/constants.md) · [zh-CN](../../zh-CN/language-basics/constants.md) · [zh-TW](../../zh-TW/language-basics/constants.md)
