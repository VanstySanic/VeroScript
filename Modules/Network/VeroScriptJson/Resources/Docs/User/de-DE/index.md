# JSON

`vs-json` · `VS::Json` · `VeroScript::Json`

- [JSON-Referenz](Reference/README.md)
- [C++-Mapping](Reference/native-mapping.md)
- [Skript-Mapping](Reference/script-mapping.md)
- [Geschlossenes polymorphes Mapping](Reference/polymorphic-mapping.md)
- [Schema-Annotationsberichte](Reference/schema-annotations.md)
- [Schema-Formate und -Dialekte](Reference/schema-formats.md)
- [Diagnosen und Lokalisierung](Reference/diagnostics.md)

## Vertrag des Streaming-Readers & optionaler Schema-Build (0.6.1)

- **Strenge des Streaming-`JsonReader` (`JSON-01`)**: Der öffentliche Streaming-`FReader` und Skript-Stream-Reader akzeptieren die Richtlinien `Reject` und `ReportAll` für doppelte Schlüssel und lehnen die reinen DOM-Richtlinien `KeepFirst` und `KeepLast` explizit vor dem ersten Ereignis ab (DOM-Parsing behält `Reject`, `KeepFirst` und `KeepLast` bei). Prüfungen des Token-Byte-Budgets (`TokenBytes`) umfassen außerdem das erste Byte von Zahlen (`TokenBytes = 0` lehnt `"0"` ab).
- **Optionaler Schema-Validierungs-Build (`JSON-02`)**: `VEROSCRIPT_JSON_BUILD_SCHEMA` ist standardmäßig `ON` (offizielle `vs-json`-Pakete und -SDKs liefern vollständige Schema-Validierung aus). Quell- und Embedded-Builds können `VEROSCRIPT_JSON_BUILD_SCHEMA=OFF` setzen, um die Schema-Validierung (`compile_schema` und ihre Validator-Abhängigkeiten) auszulassen, während JSON-Werte, Parsing, Serialisierung, Streaming, Pointer/Patch, C++-/Skript-Mapping sowie die Erzeugung von JSON-Schema-Dokumenten (`TryMappingSchema` und `converter<T>::schema()`) erhalten bleiben.

<!-- docs-navigation -->

---

[en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
