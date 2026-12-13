# JSON

`vs-json` · `VS::Json` · `VeroScript::Json`

- [Referência de JSON](Reference/README.md)
- [Mapeamento em C++](Reference/native-mapping.md)
- [Mapeamento em script](Reference/script-mapping.md)
- [Mapeamento polimórfico fechado](Reference/polymorphic-mapping.md)
- [Relatórios de anotações de Schema](Reference/schema-annotations.md)
- [Formatos e dialetos de Schema](Reference/schema-formats.md)
- [Diagnósticos e localização](Reference/diagnostics.md)

## Contrato do leitor em streaming e compilação opcional de Schema (0.6.1)

- **Rigor do `JsonReader` em streaming (`JSON-01`)**: O `FReader` público em streaming e os leitores de stream em script aceitam as políticas de chave duplicada `Reject` e `ReportAll` e rejeitam explicitamente `KeepFirst` e `KeepLast` (exclusivas de DOM) antes do primeiro evento (a análise DOM mantém `Reject`, `KeepFirst` e `KeepLast`). As verificações de orçamento de bytes de token (`TokenBytes`) também incluem o primeiro byte dos números (`TokenBytes = 0` rejeita `"0"`).
- **Compilação opcional de validação de Schema (`JSON-02`)**: `VEROSCRIPT_JSON_BUILD_SCHEMA` tem padrão `ON` (os pacotes e SDKs oficiais de `vs-json` incluem validação completa de Schema). Compilações a partir do código-fonte ou embarcadas podem definir `VEROSCRIPT_JSON_BUILD_SCHEMA=OFF` para omitir a validação de Schema (`compile_schema` e suas dependências de validador), preservando valores JSON, análise, serialização, streaming, Pointer/Patch, mapeamento em C++/script e geração de documentos JSON Schema (`TryMappingSchema` e `converter<T>::schema()`).

<!-- docs-navigation -->

---

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
