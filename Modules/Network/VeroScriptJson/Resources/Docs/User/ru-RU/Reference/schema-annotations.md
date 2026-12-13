# Отчёты об аннотациях Schema

`FSchema::TryValidateWithOptions` / `schema.validate_with_options` возвращают ошибки и аннотации; `TryIsValid`/`is_valid` — это быстрый режим без аннотаций. Вклад вносят только вычисленные успешные ветви. Неудачные или невыбранные ветви и неиспользуемые `$defs` не учитываются; `anyOf` собирает все успешные ветви, а `contains` — все совпавшие элементы. Недействительный общий результат Schema отбрасывает свои аннотации, но сохраняет ошибки.

Поля отображаются следующим образом: `InstancePointer → instance_pointer`, `SchemaLocation → schema_location`, `EvaluationPath → evaluation_path`, `Keyword → keyword`, `Value → value`. Они содержат JSON Pointer экземпляра, абсолютный URI ключевого слова, путь вычисления включая `$ref`, ключевое слово и неизменяемое точное значение JSON. Метаданные включают `title`/`description`/`default`/`examples`/`deprecated`/`readOnly`/`writeOnly`/`format`, применимые метаданные содержимого и обычные неизвестные ключевые слова. `contentSchema` собирается только вместе с `contentMediaType` для строки, без неявного декодирования или валидации. `$comment` исключается, а `default` никогда не изменяет экземпляр.

Аннотации вычисления включают массивы имён свойств для `properties`/`patternProperties`/`additionalProperties`/`unevaluatedProperties`; последний индекс или `true` для `prefixItems`; совпавшие индексы или `true` для `contains`; и `true` для применённых `items`/`unevaluatedItems`. Вложенные отметки не объединяются в родительские экземпляры. Порядок воспроизводим при одинаковых входных данных и параметрах, однако читайте аннотации по пути и ключевому слову, а не по фиксированному индексу.

`FSchemaReportOptions` по умолчанию собирает аннотации, `MaxIssues=MaxAnnotations=256`. Диапазон замечаний — `1–16384`, аннотаций — `0–16384`. Усечение аннотаций сохраняет валидность и устанавливает `bAnnotationsTruncated`/`bTruncated`; неудачные ветви сбрасывают свои флаги усечения. `MaxAnnotations=0` по-прежнему обнаруживает пропущенные аннотации; отключайте сбор через `bCollectAnnotations=false`. `Limits`/`FWork` охватывают объём работы, байты аннотаций, узлы/глубину и отмену. Незавершённое выполнение возвращает `false`, сохраняет отчёт и различает `Cancelled`/`Limit`/`Allocation`. Значения отчёта переживают схемы, входные данные и обратные вызовы резолвера. Параллельные валидации требуют отдельных отчётов.

`TryValidate`/`schema.validate` используют параметры аннотаций по умолчанию; существующие `MaxIssues`/`Limits` и `validate_with_limits` сохраняют действие. Это стабильный формат отчёта модуля, а не заявленное стандартное подробное дерево. В скриптах `schema_report` предоставляет `annotation_count`/`annotation`/`annotations_truncated`; `schema_report_options` предоставляет `limits`/`max_issues`/`max_annotations`/`collect_annotations` и соответствующие сеттеры. Проверяемая точка входа: `try_validate_schema_with_options(schema, value, options, &report, &error)`. Обычный сбой сохраняет отчёт; отмена и ошибки доставки обёрток по-прежнему завершают нативное выполнение с ошибкой.

```VeroScript
VS::Json::schema schema = VS::Json::compile_schema(VS::Json::parse("{\"title\":\"Count\",\"type\":\"integer\"}"));
VS::Json::schema_report_options options = VS::Json::schema_report_options();
options.set_max_annotations(16);
VS::Json::schema_report report = schema.validate_with_options(VS::Json::from_int(3), options);
print(report.annotation(0).get("value").as_string());
```

<!-- docs-navigation -->

---

[JSON](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/ru-RU/index.md)

[en-US](../../en-US/Reference/schema-annotations.md) · [de-DE](../../de-DE/Reference/schema-annotations.md) · [es-ES](../../es-ES/Reference/schema-annotations.md) · [fr-FR](../../fr-FR/Reference/schema-annotations.md) · [it-IT](../../it-IT/Reference/schema-annotations.md) · [ja-JP](../../ja-JP/Reference/schema-annotations.md) · [ko-KR](../../ko-KR/Reference/schema-annotations.md) · [pt-BR](../../pt-BR/Reference/schema-annotations.md) · [ru-RU](schema-annotations.md) · [zh-CN](../../zh-CN/Reference/schema-annotations.md) · [zh-TW](../../zh-TW/Reference/schema-annotations.md)
