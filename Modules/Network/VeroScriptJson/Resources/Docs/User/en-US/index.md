# JSON

`vs-json` · `VS::Json` · `VeroScript::Json`

- [JSON reference](Reference/README.md)
- [C++ mapping](Reference/native-mapping.md)
- [Script mapping](Reference/script-mapping.md)
- [Closed polymorphic mapping](Reference/polymorphic-mapping.md)
- [Schema annotation reports](Reference/schema-annotations.md)
- [Schema formats and dialects](Reference/schema-formats.md)
- [Diagnostics and localization](Reference/diagnostics.md)

## Streaming reader contract & optional Schema build (0.6.1)

- **Streaming `JsonReader` strictness (`JSON-01`)**: Public streaming `FReader` and script stream readers accept `Reject` and `ReportAll` duplicate-key policies and explicitly reject DOM-only `KeepFirst` and `KeepLast` before the first event (DOM parsing retains `Reject`, `KeepFirst`, and `KeepLast`). Token byte-budget checks (`TokenBytes`) also include the first byte of numbers (`TokenBytes = 0` rejects `"0"`).
- **Optional Schema validation build (`JSON-02`)**: `VEROSCRIPT_JSON_BUILD_SCHEMA` defaults to `ON` (official `vs-json` packages and SDKs ship full Schema validation). Source/embedded builds may set `VEROSCRIPT_JSON_BUILD_SCHEMA=OFF` to omit Schema validation (`compile_schema` and its validator dependencies) while preserving JSON values, parsing, serialization, streaming, Pointer/Patch, C++/script mapping, and JSON Schema document generation (`TryMappingSchema` and `converter<T>::schema()`).

<!-- docs-navigation -->

---

[en-US](index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
