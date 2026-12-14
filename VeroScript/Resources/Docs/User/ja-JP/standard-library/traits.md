# コンパイル時型トレイト — `std::traits`

モジュールファイル: `traits.vs`

`std::traits`（およびルート修飾の `::std::traits`）は、21 個のコンパイル時型クエリと型変換を提供します。`traits.vs` を直接インポートするか、`core.vs` をインポートすることで同じ宣言にアクセスできます。可視性は通常のモジュール規則に従います。依存モジュールによる `traits.vs` の非公開インポートは呼び出し元へ再エクスポートされず、名前空間修飾だけではインポートの代わりにはなりません。

`std::traits` は `std::i18n` から完全に独立しています。両方の名前空間を同時にインポートして使用しても、互いの状態や名前解決には影響しません。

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

## クエリと変換（全 21 項目）

すべての真偽値クエリは引数なしのコンパイル時呼び出し（`std::traits::query<...>()`）であり、コンストラクター、変換、コールバックを一切実行せずに `bool` 定数へ評価されます。型変換は `*_t<T>` の接尾辞を使用します。`_v` 変数テンプレート、`::value` ラッパークラス、ユーザー特殊化はありません。

| 項目 | 意味論 |
| --- | --- |
| `is_same<A, B>()` | エイリアス展開後の正規化型を比較します。参照、2 層 `const` 修飾、列挙型の同一性、および閉じたジェネリック型引数を保持します。 |
| `is_reference<T>()` | `T` 自体が参照型である場合にのみ `true`。 |
| `is_integral<T>()` | Core の符号付き・符号なし整数型（`char` を含む）に対して `true`。`bool`、列挙型、ユーザー構造体は除外します。 |
| `is_floating_point<T>()` | `float` および `double` に対して `true`。 |
| `is_arithmetic<T>()` | `is_integral<T>()` と `is_floating_point<T>()` の和集合。 |
| `is_class<T>()` | スクリプトクラスおよびクラスとして登録されたホスト型（裸のクラスハンドルを含む）に対して `true`。インターフェースは除外します。 |
| `is_struct<T>()` | スクリプト構造体および構造体として登録されたホスト型に対して `true`。 |
| `is_enum<T>()` | スクリプト列挙型およびホスト列挙型に対して `true`。 |
| `is_interface<T>()` | スクリプトインターフェースおよびホストインターフェースに対して `true`。 |
| `is_shared<T>()` | 標準の `std::shared<U>` / `std::handle<U>` ラッパーに対して `true`（`shared` と `handle` は同一ラッパー型）。裸のクラスハンドル、`weak<U>`、同名のユーザー型には一致しません。`is_handle` エイリアスは存在しません。 |
| `is_weak<T>()` | 標準の `std::weak<U>` ラッパーに対して `true`。 |
| `is_const<T>()` | 非参照型ではスロット `const` と一致し、参照型では常に `false`。 |
| `is_slot_const<T>()` | 直接のストレージスロットが `const` である場合に `true`（参照を 1 層透過し、ラッパーのペイロード内部は見ません）。 |
| `is_object_const<T>()` | クラスまたはインターフェースハンドルが `const` オブジェクトを指す場合に `true`（参照を 1 層透過し、ラッパーのペイロード内部は見ません；クラス・インターフェース以外の型では `false`）。 |
| `remove_reference_t<T>` | 参照を 1 層除去します（`T&` → `T`）。 |
| `remove_const_t<T>` | 非参照型の外側ストレージスロット `const` を除去します（`const C const` → `const C`）。参照および内側のオブジェクト／ペイロード `const` は変更しません。 |
| `add_const_t<T>` | 非参照型に外側ストレージスロット `const` を付与します（`C` → `C const`）。参照は変更しません。 |
| `remove_cvref_t<T>` | 参照を 1 層除去したあと、外側ストレージスロット `const` を除去します（`const C const&` → `const C`）。 |
| `is_convertible<From, To>()` | `From` から `To` への通常の暗黙引数変換が可能かを検査します。`is_convertible<void, void>()` は `true`、片側のみ `void` の場合は `false`。 |
| `is_constructible<T, Args...>()` | 括弧付き直接初期化 `T(args...)` が可能かを検査します（`T()` を検査する場合は `Args...` を空にできます）。`void` は構築不可です。 |
| `is_copy_constructible<T>()` | 同一型の `const` ソーススロットからの値コピーが可能かを検査します（クラスではハンドルコピー、`void` では `false`）。 |

数値・宣言種別・ラッパーの各クエリはトップレベルの `const` を無視し、参照の除去やラッパーペイロードのアンラップは行いません。

## `const` 修飾マトリクス

クラス `C` において、裸のハンドルはオブジェクト `const`（`C` の左）とスロット `const`（`C` の右）を区別します。

| クエリ対象型 | `is_const` | `is_slot_const` | `is_object_const` |
| --- | --- | --- | --- |
| `C` | `false` | `false` | `false` |
| `const C` | `false` | `false` | `true` |
| `C const` | `true` | `true` | `false` |
| `const C const` | `true` | `true` | `true` |
| `C&` | `false` | `false` | `false` |
| `const C&` | `false` | `false` | `true` |
| `C const&` | `false` | `true` | `false` |
| `const C const&` | `false` | `true` | `true` |

`const shared<C>` のようなラッパー型では、外側の `const` はラッパースロットのみを `const` にします。`shared<const C>` の内側オブジェクト `const` を観測するには、ペイロード型を直接クエリする必要があります。通常の値型（スカラーと構造体）では、前置 `const T` と後置 `T const` は等価です。

## 制限付き参照オペランドと使用規則

- **参照オペランド**: 名前解決によって `std::traits` の項目であることが確定した場合に限り、その型引数位置で `int&` や `decltype((x))` のような参照型を受け入れます。一般のテンプレート、コンテナー（`array<T>`）、フィールド、および通常のエイリアスには引き続き通常の参照制限が適用されます。
- **入れ子のトレイト**: 参照を保持する変換結果（`remove_const_t<const int&>` など）は外側の `std::traits` クエリへ直接渡せますが（例: `std::traits::is_reference<std::traits::remove_const_t<const int&>>()` は `true`）、参照が禁止されている場所（`array<std::traits::remove_const_t<const int&>>` など）では使用できません。
- **コンパイル時評価**: クエリは `if constexpr`、`concept`、`requires`、`constexpr` 定数、明示的テンプレートラムダ、および畳み込み式で使用できます。`double` や `int&` のクエリは型のみを検査し、実行時値の読み取りや `constexpr` 値規則の緩和は行いません。
- **能力チェック**: `is_convertible`、`is_constructible`、`is_copy_constructible` は非特権の呼び出し元としてアクセス可能性を評価します。削除済み・非公開・曖昧・制約不適合の候補は、コンストラクターや変換を実行せずに `false` を返します。`explicit` な単一引数コンストラクターは `is_constructible` を満たす一方、`is_convertible` では `false` を返します。

<!-- docs-navigation -->

---

[ユーザー文書](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/ja-JP/index.md)

言語: [en-US](../../en-US/standard-library/traits.md) · [de-DE](../../de-DE/standard-library/traits.md) · [es-ES](../../es-ES/standard-library/traits.md) · [fr-FR](../../fr-FR/standard-library/traits.md) · [it-IT](../../it-IT/standard-library/traits.md) · [ja-JP](traits.md) · [ko-KR](../../ko-KR/standard-library/traits.md) · [pt-BR](../../pt-BR/standard-library/traits.md) · [ru-RU](../../ru-RU/standard-library/traits.md) · [zh-CN](../../zh-CN/standard-library/traits.md) · [zh-TW](../../zh-TW/standard-library/traits.md)
