# JSON

`vs-json` · `VS::Json` · `VeroScript::Json`

- [Referencia de JSON](Reference/README.md)
- [Mapeo en C++](Reference/native-mapping.md)
- [Mapeo en script](Reference/script-mapping.md)
- [Mapeo polimórfico cerrado](Reference/polymorphic-mapping.md)
- [Informes de anotaciones de Schema](Reference/schema-annotations.md)
- [Formatos y dialectos de Schema](Reference/schema-formats.md)
- [Diagnósticos y localización](Reference/diagnostics.md)

## Contrato del lector en flujo y compilación opcional de Schema (0.6.1)

- **Estrictitud de `JsonReader` en flujo (`JSON-01`)**: El lector público en flujo `FReader` y los lectores en flujo de script aceptan las políticas de claves duplicadas `Reject` y `ReportAll`, y rechazan explícitamente `KeepFirst` y `KeepLast` (exclusivas de DOM) antes del primer evento (el análisis DOM conserva `Reject`, `KeepFirst` y `KeepLast`). Las comprobaciones de presupuesto de bytes de token (`TokenBytes`) también incluyen el primer byte de los números (`TokenBytes = 0` rechaza `"0"`).
- **Compilación opcional de validación de Schema (`JSON-02`)**: `VEROSCRIPT_JSON_BUILD_SCHEMA` tiene el valor `ON` por defecto (los paquetes `vs-json` y SDK oficiales incluyen validación completa de Schema). Las compilaciones desde código fuente o embebidas pueden establecer `VEROSCRIPT_JSON_BUILD_SCHEMA=OFF` para omitir la validación de Schema (`compile_schema` y sus dependencias de validador), conservando los valores JSON, análisis, serialización, flujos, Pointer/Patch, mapeo en C++/script y generación de documentos JSON Schema (`TryMappingSchema` y `converter<T>::schema()`).

<!-- docs-navigation -->

---

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
