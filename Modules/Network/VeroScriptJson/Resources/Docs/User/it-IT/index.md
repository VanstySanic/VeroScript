# JSON

`vs-json` · `VS::Json` · `VeroScript::Json`

- [Riferimento JSON](Reference/README.md)
- [Mapping C++](Reference/native-mapping.md)
- [Mapping degli script](Reference/script-mapping.md)
- [Mapping polimorfico chiuso](Reference/polymorphic-mapping.md)
- [Report delle annotazioni Schema](Reference/schema-annotations.md)
- [Formati e dialetti Schema](Reference/schema-formats.md)
- [Diagnostica e localizzazione](Reference/diagnostics.md)

## Contratto del lettore in streaming e build Schema opzionale (0.6.1)

- **Rigore di `JsonReader` in streaming (`JSON-01`)**: il lettore pubblico in streaming `FReader` e i lettori di flusso degli script accettano le policy per chiavi duplicate `Reject` e `ReportAll` e rifiutano esplicitamente le policy riservate al DOM `KeepFirst` e `KeepLast` prima del primo evento (il parsing DOM mantiene `Reject`, `KeepFirst` e `KeepLast`). I controlli del budget in byte dei token (`TokenBytes`) includono anche il primo byte dei numeri (`TokenBytes = 0` rifiuta `"0"`).
- **Build opzionale della validazione Schema (`JSON-02`)**: `VEROSCRIPT_JSON_BUILD_SCHEMA` è `ON` per impostazione predefinita (i pacchetti e gli SDK ufficiali `vs-json` includono la validazione Schema completa). Le build da sorgente o embedded possono impostare `VEROSCRIPT_JSON_BUILD_SCHEMA=OFF` per omettere la validazione Schema (`compile_schema` e le relative dipendenze di validazione) preservando valori JSON, parsing, serializzazione, streaming, Pointer/Patch, mapping C++/script e generazione di documenti JSON Schema (`TryMappingSchema` e `converter<T>::schema()`).

<!-- docs-navigation -->

---

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
