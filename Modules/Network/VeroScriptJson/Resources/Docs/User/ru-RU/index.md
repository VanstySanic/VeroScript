# JSON

`vs-json` · `VS::Json` · `VeroScript::Json`

- [Справочник JSON](Reference/README.md)
- [Отображение C++](Reference/native-mapping.md)
- [Отображение скриптов](Reference/script-mapping.md)
- [Закрытое полиморфное отображение](Reference/polymorphic-mapping.md)
- [Отчёты об аннотациях Schema](Reference/schema-annotations.md)
- [Форматы и диалекты Schema](Reference/schema-formats.md)
- [Диагностика и локализация](Reference/diagnostics.md)

## Контракт потокового читателя и необязательная сборка Schema (0.6.1)

- **Строгость потокового `JsonReader` (`JSON-01`)**: публичный потоковый `FReader` и потоковые читатели скриптов принимают политики дублирующихся ключей `Reject` и `ReportAll` и явно отклоняют политики `KeepFirst` и `KeepLast`, предназначенные только для DOM, ещё до первого события (разбор DOM сохраняет `Reject`, `KeepFirst` и `KeepLast`). Проверки лимита байтов токена (`TokenBytes`) также включают первый байт чисел (`TokenBytes = 0` отклоняет `"0"`).
- **Необязательная сборка валидации Schema (`JSON-02`)**: `VEROSCRIPT_JSON_BUILD_SCHEMA` по умолчанию имеет значение `ON` (официальные пакеты `vs-json` и SDK поставляются с полной поддержкой валидации Schema). В исходных и встраиваемых сборках можно задать `VEROSCRIPT_JSON_BUILD_SCHEMA=OFF`, чтобы исключить валидацию Schema (`compile_schema` и зависимости валидатора), сохраняя при этом значения JSON, разбор, сериализацию, потоковую обработку, Pointer/Patch, отображение C++/скриптов и генерацию документов JSON Schema (`TryMappingSchema` и `converter<T>::schema()`).

<!-- docs-navigation -->

---

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
