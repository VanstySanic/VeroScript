# JSON

`vs-json` · `VS::Json` · `VeroScript::Json`

- [JSON リファレンス](Reference/README.md)
- [C++ 型マッピング](Reference/native-mapping.md)
- [スクリプトオブジェクトの変換](Reference/script-mapping.md)
- [閉じた多態マッピング](Reference/polymorphic-mapping.md)
- [Schema 注釈レポート](Reference/schema-annotations.md)
- [Schema の format と方言](Reference/schema-formats.md)
- [診断とローカライズ](Reference/diagnostics.md)

## ストリーミング Reader 契約と Schema ビルドオプション（0.6.1）

- **ストリーミング `JsonReader` の厳格化（`JSON-01`）**: 公開ストリーミング `FReader` およびスクリプトストリーム API は重複キー方針として `Reject` と `ReportAll` のみを受け付け、DOM 専用の `KeepFirst` / `KeepLast` は最初のイベント前に明示的に拒否します（DOM 解析では `Reject`/`KeepFirst`/`KeepLast` を維持）。`TokenBytes` 予算チェックは数値の先頭バイトにも適用されます（`TokenBytes = 0` は `"0"` を拒否）。
- **Schema 検証の任意ビルド（`JSON-02`）**: `VEROSCRIPT_JSON_BUILD_SCHEMA` は既定で `ON` です（公式 `vs-json` パッケージおよび SDK は完全な Schema 検証を含みます）。組み込みソースビルドで `VEROSCRIPT_JSON_BUILD_SCHEMA=OFF` を指定すると、`compile_schema` などの Schema 検証実装と検証専用依存を除外しつつ、JSON DOM・ストリーミング・Pointer/Patch・C++/スクリプトマッピングおよび Schema ドキュメント生成（`TryMappingSchema`、`converter<T>::schema()`）を維持できます。

<!-- docs-navigation -->

---

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
