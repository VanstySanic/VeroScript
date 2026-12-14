# アノテーションとソースメタデータ

宣言の前に @Name または @Name(arguments) を置きます。読み込んだ拡張が動作を定義するまでは、アノテーションは説明用の情報です。値を保持する `std::attribute<T>` とは別の機能です。

引数はフラグ、スカラーの種類、名前付き値、入れ子のグループを、重複した名前を含めて記述順に保持します。任意の実行式ではありません。重複を保持するには添字で列挙します。find_annotations は登録された照合規則に従い、find_arguments は引数名との完全一致で検索し、アノテーション名には @ が含まれます。

```VeroScript
/// Example metadata.
@Tag(data=(size=4, enabled=true), label="Example")
class Value
{
};

int main()
{
	type<Value> info = type<Value>();
	assert(info.has_annotation("@Tag"));
	annotation_info tag = info.annotation(0);
	assert(tag.name() == "@Tag");
	assert(tag.argument(0).argument(1).bool_value());
	print(tag.argument(0).argument(0).int64_value());
	return 0;
}
```

## 構造化されたリフレクション

[リフレクション — 構造化されたリフレクション](reflection.md#reflection-metadata-contract) を参照してください。

[リフレクション](reflection.md) · [コメント](comments.md) · [std::compiler](../standard-library/compiler.md)

## アノテーション名の照合

名前は既定で大文字と小文字を区別します。`annotation_definition.case_sensitive = false` を設定すると `@GuiWidget`、`@guiWidget`、`@GUIWIDGET` が同じ定義を参照します。処理器の購読、`has_annotation`、`find_annotations`、`annotation_info.matches_name(name)` はこの規則に従います。`name()` と `raw_text()` は元の表記、`definition().name()` は登録名、`definition().case_sensitive()` は照合規則を返します。引数名とメタデータのキーは区別を維持します。未登録のアノテーションは大文字と小文字を区別します。

先頭の `@` プレフィックスの扱いはメソッドによって異なります。

- `has_annotation(name)` は先頭の `@` を省略できます（例: `has_annotation("@Note")` と `has_annotation("Note")` の両方が `@Note` に一致します）。
- `find_annotations(name)` と `annotation_info.matches_name(name)` は保存されている `@` プレフィックスの有無と一致させる必要があります。`@` 付きで保存された `@Note` に対して、`find_annotations("@Note")` は一致しますが、`find_annotations("Note")` は空配列を返します。`case_sensitive = false` の場合、`find_annotations("@guiwidget")` や `matches_name("@gUIwIDGET")` は `@GuiWidget` に一致しますが、`find_annotations("guiwidget")` は空配列を返します。`@` なしで登録されたマクロ形式アノテーション（`guimeta(...)` など）は `@` なしで照合します。

```VeroScript
@Note(text="example")
class Marked
{
};

int main()
{
	type<Marked> info = type<Marked>();
	assert(info.has_annotation("@Note"));
	assert(info.has_annotation("Note"));
	assert(len(info.find_annotations("@Note")) == 1);
	assert(len(info.find_annotations("Note")) == 0);
	return 0;
}
```

## 列挙子および仮引数アノテーション

アノテーションは列挙子（`@Display Ready`）や、自由関数・メソッド・インターフェース・コンストラクター・演算子・ジェネリック宣言の仮引数前置アノテーション（`@Tag`、`@Tag()`、`@Tag(...)`、`Tag(...)`）にも付与できます。

<!-- docs-navigation -->

---

[ユーザー文書](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/ja-JP/index.md) · [en-US](../../en-US/language-basics/annotations.md) · [de-DE](../../de-DE/language-basics/annotations.md) · [es-ES](../../es-ES/language-basics/annotations.md) · [fr-FR](../../fr-FR/language-basics/annotations.md) · [it-IT](../../it-IT/language-basics/annotations.md) · [ja-JP](annotations.md) · [ko-KR](../../ko-KR/language-basics/annotations.md) · [pt-BR](../../pt-BR/language-basics/annotations.md) · [ru-RU](../../ru-RU/language-basics/annotations.md) · [zh-CN](../../zh-CN/language-basics/annotations.md) · [zh-TW](../../zh-TW/language-basics/annotations.md)
