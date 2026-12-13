# Справочник JSON

Захват значений в скриптах следует правилам неизменяемых привязок Core. Чтобы вызвать изменяющий нативный метод у захваченного значения хоста, используйте `mutable`-лямбду или захват по ссылке изменяемой привязки. Захваты с инициализацией и локальные статические переменные используют обычную семантику Core.

`VeroScriptJson.h` предоставляет независимый C++17 API для работы с данными, компонуемый как `VeroScript::Json`; ВМ не требуется. Установите соответствующий нативный пакет `vs-json` перед компиляцией скриптов, использующих `VS::Json`. Преобразование объектов скриптов дополнительно требует процессора компиляции модуля; одного импорта каталога привязок недостаточно.

Значения представляют собой неизменяемые разделяемые снимки шести типов JSON с исходным текстом чисел, точным десятичным сравнением и проверяемыми преобразованиями. Изменение обёртки фиксируется только при успехе. Читатели могут совместно использовать снимки; синхронизируйте изменения одной и той же обёртки или построителя. Методы `Try*` очищают ошибку при успехе и сохраняют выходное значение при сбое; конструкторы и фабрики всё ещё могут выбрасывать исключения при ошибке выделения памяти. Текст ошибки может оказаться пустым после сбоя выделения памяти: проверяйте `FError::Code` и не выделяющий память `Id()`. Исключения обратного вызова работы сообщают `Callback`; исключения приёмника (sink) — `Sink` или `Allocation` при сбое выделения памяти. Размеры и индексы имеют тип `int64`. Предел глубины DOM по умолчанию и жёсткий предел составляют 256. `as_double` может округлять; точное преобразование необходимо запрашивать явно.

Для массового наполнения контейнеров используйте `FBuilder` вместо многократного копирования снимков. Копии разделяют состояние построителя; `TryFinish` закрывает его, а `TryReset` переиспользует. Pointer (`FPointer`, RFC 6901), Patch (RFC 6902) и Merge Patch (RFC 7396) сохраняют точные значения; удаление корня представляется флагом `FDocument::bHasValue`.

`FReader::Feed` возвращает число потреблённых байтов; сохраняйте и повторно передавайте остаток. Считывайте каждое событие `EventReady`, помечайте последний фрагмент и продолжайте до состояния `Done`. Нефинальное `1`, за которым следует `2 `, образует число `12`. `Visit` диспетчеризует синхронно; возврат `false` приостанавливает обработку после текущего события без его повтора, а исключения переводят читатель в состояние `Failed` до сброса. Контексты посетителя и работы заимствуются только на время вызова. `FWriter::Write` возвращает `bAccepted`; если данные приняты, вызывайте `Resume`, а не передавайте их повторно. `0 + NeedOutput` означает обратное давление (backpressure); `0 + Progress` — ошибка. `Finish` может приостановиться и допускает повторный вызов после завершения. Потоковая запись сохраняет порядок ввода; для сортировки ключей используйте `TryWrite` на DOM.

Параметры скриптов передаются как копии значений: `VS::Json::limits`, `parse_options`, `write_options`; обновляйте возвращённую копию лимитов через `set_limits`. Лимиты предоставляют `input_bytes`/`output_bytes`/`token_bytes`/`nodes`/`depth`/`number_bytes`/`exponent`/`work_units` и соответствующие сеттеры. Счётчики — неотрицательные `int64`; большая глубина не обходит предел 256. Политики дублирующихся ключей: `0` — `Reject`, `1` — `KeepFirst`, `2` — `KeepLast`, `3` — `ReportAll`; `ReportAll` доступен только для читателя/SAX, тогда как `KeepFirst`/`KeepLast` предназначены только для DOM и отклоняются потоковым `FReader` до первого события, а `TokenBytes` учитывает первую цифру чисел (`JSON-01`). Разбор поддерживает `allow_leading_bom`; запись поддерживает `pretty`/`sort_keys`/`indent` (0–16). Используйте `parse_with_options`, `try_parse_with_options`, `write_with_options`, `make_reader_with_options`, `make_writer_with_options`.

Не выбрасывающие исключения функции включают `try_parse`, `try_write`, `try_write_with_options`, `try_number`, `try_from_string`, `try_from_double`, `try_compile_pointer`, `try_as_int64/uint64/double/double_exact/bool/string`, `try_resolve`, `try_patch`, `try_merge_patch`. Ссылки на результат предшествуют конечной ссылке на ошибку; варианты с параметрами следуют документированным публичным объявлениям. Обычные ошибки данных возвращают `false`, сохраняют результат и публикуют `VS::Json::error`; отмена или невозможность доставить обёртки по-прежнему завершают нативный вызов с ошибкой. Методы доступа ошибки: `code`/`message`/`message_id`/`has_source`/`byte_offset`/`line`/`column`/`instance_pointer`/`patch_operation`.

`array_builder`/`object_builder` предоставляют `push`/`set`/`reserve`/`size`/`capacity`/`finish`, `reset_array`/`reset_object` и соответствующие формы `try_*`. Псевдонимы наблюдают одно и то же состояние; `finish` возвращает независимый DOM. Для `try_finish`/`size`/`capacity` результат передаётся первой ссылкой, а ошибка — последней. DOM также поддерживает `try_contains`/`try_keys`. Состояния читателя скрипта: `0` — `NeedInput`, `1` — `EventReady`, `2` — `Done`, `3` — `Failed`; `event()` владеет своими данными. Состояния писателя: `0` — `Active`, `1` — `NeedOutput`, `2` — `Done`, `3` — `Failed`; `write(event)` сообщает о принятии, `take()` вычитывает не более 64 КиБ, затем `resume()` продолжает работу. После сбоя проверяйте `error()` и выполняйте явный сброс.

Schema использует Draft 2020-12, точные числовые ограничения, динамические ссылки и комбинации `unevaluated*`. Сопоставление шаблонов использует Unicode ECMAScript. Метаданные `format` и `content` по умолчанию являются аннотациями без неявного декодирования. `schema_options` задаёт URI извлечения, лимиты и число ресурсов; пустой URI извлечения использует `urn:veroscript:json-schema:root`. `compile_schema_with_options(schema, options, resources)` принимает объект сопоставления URI со схемой. C++ может заимствовать синхронный резолвер во время компиляции; скомпилированные схемы владеют разрешёнными ресурсами. Ссылки не скачиваются по сети и не разрешаются относительно `cwd`. Стандартная мета-схема и восемь ресурсов словарей встроены.

Компиляция и валидация проверяют отмену, объём работы, число узлов, текст и глубину. Длина URI — не более 64 КиБ, шаблона регулярного выражения — 4096 байт, а удерживаемые выделения памяти одного выполнения регулярного выражения — 16 МиБ; защиты стека и шагов хоста также могут возвращать `Limit`. Отчёты содержат от 1 до 16 384 замечаний, включая вложенные ошибки; усечение никогда не означает успех. `schema_report` предоставляет `valid`/`truncated`/`size`/`issue` с JSON-полем `details`. Параметры отчётов и форматов описаны на тематических страницах.

Дополнительные проверяемые вызовы: `try_compile_schema`, `try_validate_schema`, `try_compile_schema_with_options(value, options, resources, &schema, &error)`, `try_validate_schema_with_limits(schema, value, max_issues, limits, &report, &error)`, `try_compile_pointer_with_limits`, `pointer.try_resolve[_with_limits]` и `document.try_get`. Отсутствующий корень документа сохраняет выходное значение и возвращает `false`. Скомпилированные указатели повторно проверяют текущие лимиты токенов, глубины и работы при использовании.

- [Отображение C++](native-mapping.md)
- [Отображение скриптов](script-mapping.md)
- [Закрытое полиморфное отображение](polymorphic-mapping.md)
- [Отчёты об аннотациях Schema](schema-annotations.md)
- [Форматы и диалекты Schema](schema-formats.md)
- [Диагностика и локализация](diagnostics.md)

```VeroScript
VS::Json::schema schema = VS::Json::compile_schema(VS::Json::parse("{\"type\":\"integer\",\"minimum\":0}"));
bool valid = schema.is_valid(VS::Json::from_number("1.0"));
VS::Json::schema_report report = schema.validate(VS::Json::from_string("bad"));
print(report.issue(0).get("keyword").as_string());
```

```cmake
find_package(VeroScriptJson 0.7.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::Json)
```

`FSchemaOptions::MaxResources = 256`

<!-- docs-navigation -->

---

[JSON](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/ru-RU/index.md)

[en-US](../../en-US/Reference/README.md) · [de-DE](../../de-DE/Reference/README.md) · [es-ES](../../es-ES/Reference/README.md) · [fr-FR](../../fr-FR/Reference/README.md) · [it-IT](../../it-IT/Reference/README.md) · [ja-JP](../../ja-JP/Reference/README.md) · [ko-KR](../../ko-KR/Reference/README.md) · [pt-BR](../../pt-BR/Reference/README.md) · [ru-RU](README.md) · [zh-CN](../../zh-CN/Reference/README.md) · [zh-TW](../../zh-TW/Reference/README.md)
