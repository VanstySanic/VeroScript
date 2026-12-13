# Отображение C++

Подключите `VeroScriptJsonMapping.h` и скомпонуйте `VeroScript::Json`; Core не требуется. Явно регистрируйте поля и свойства с помощью `TObjectMapping<T>` и вызывайте `TryEncode`/`TryDecode`. Выходное значение изменяется только при успехе. Декодирование подготавливает преобразования до обычного конструирования и присваивания; тип без конструктора по умолчанию может предоставить фабрику `shared_ptr<T>`. Побочные эффекты конструкторов, свойств и конвертеров за пределами результата не откатываются.

Имена полей допускают корректный UTF-8 и NUL; пути используют экранирование RFC 6901. Неизвестные поля вызывают ошибку, если не задан флаг `bIgnoreUnknownFields`; `FFieldOptions` управляет обязательностью, игнорированием, сериализацией и десериализацией. Поле только для вывода во входных данных вызывает ошибку; игнорируемые поля пропускаются. Дублирующиеся или конфликтующие направления не проходят регистрацию. Поля базовых классов добавляйте явно; статические члены и свойства не отражаются автоматически, и выполняются только зарегистрированные методы доступа `Property`.

Булевы значения, целые числа до 64 бит, конечные числа с плавающей точкой и владеемые строки UTF-8 сохраняют свой тип JSON. Целые числа не проходят через `double`. Флаг `bExactFloatingPoint` отклоняет округление; в противном случае допускается проверяемое округление чисел с плавающей точкой. `vector`/`list`/`deque`/массивы фиксированного размера отображаются в массивы, фиксированные размеры проверяются. `set` отклоняет дубликаты, `multiset` сохраняет их; порядок обхода определяется контрактом контейнера. Отображения с уникальными строковыми ключами по умолчанию преобразуются в объекты; другим отображениям и мультиотображениям требуется `bMapAsPairs`. `optional`/`shared_ptr`/`unique_ptr` принимают `null`, обычные значения — нет. Зарегистрированные перечисления используют имена, если не включён `bEnumsAsNumbers`, и по-прежнему отклоняют незарегистрированные значения. Неподдерживаемые незарегистрированные типы завершаются ошибкой, а не порождают пустые объекты.

`RegisterConverter<T>` предоставляет типизированные обратные вызовы кодирования, декодирования и Schema. Рекурсивные вызовы `FMappingContext::Encode`/`Decode`/`Schema` разделяют путь, бюджет и отмену. Каждый вызов фиксирует снимок реестра; копии реестра разделяют состояние регистрации, но замена не влияет на активный вызов. Владелец (Owner) конвертера должен удерживать код, деструктор и RTTI. Возвращаемые и вложенные отображённые `shared_ptr` удерживают набор конвертеров вызова, включая копии и псевдонимы, после уничтожения реестра или внешней области. Перемещение объектов по значению или использование другого блока управления требует собственного владельца кода. Владелец RTTI первого ключа типа сохраняется до исчезновения реестра и всех снимков; обратные вызовы и фабрики уничтожаются до владельцев, вне блокировки реестра, включая случай неудачной вставки.

Циклы на активном пути сообщают `json.cycle`; разделение одного объекта в разных ветвях повторяет значения без восстановления идентичности графа. `TryMappingSchema<T>(Input/Output, ...)` использует те же поля и направления, `$defs`/`$ref`, диапазоны целых чисел, длины и перечисления. Отсутствие пользовательской схемы считается ошибкой. Инварианты конструирования, пользовательские сравнения, уникальность ключей в парах отображений и точное преобразование чисел с плавающей точкой остаются проверками декодера. `FMappingOptions::Limits` и заимствованный `FWork` ограничивают объём компактного JSON в байтах, глубину, число узлов, текст и числа. Ошибки сохраняют первую ошибку и путь; отмена не фиксирует вывод.

```cpp
#include <VeroScriptJsonMapping.h>
using namespace VeroScript::Json;

struct Settings
{
	std::string Name;
	int Port = 8080;
};
FMappingRegistry registry;
FError error;
FFieldOptions required;
required.bRequired = true;
bool registered = TObjectMapping<Settings>("app::Settings")
	.Field("name", &Settings::Name, required)
	.Field("port", &Settings::Port)
	.Register(registry, error);

FJsonValue input;
std::shared_ptr<Settings> settings;
bool decoded = registered && TryParse("{\"name\":\"Vero\"}", input, error)
	&& TryDecode(input, settings, error, registry);
// Successful decoding preserves the constructed default port, 8080.
```

```cpp
FJsonValue input_schema, output_schema;
bool ok = TryMappingSchema<Settings>(EMappingDirection::Input, input_schema, error, registry)
	&& TryMappingSchema<Settings>(EMappingDirection::Output, output_schema, error, registry);
```

<!-- docs-navigation -->

---

[JSON](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/ru-RU/index.md)

[en-US](../../en-US/Reference/native-mapping.md) · [de-DE](../../de-DE/Reference/native-mapping.md) · [es-ES](../../es-ES/Reference/native-mapping.md) · [fr-FR](../../fr-FR/Reference/native-mapping.md) · [it-IT](../../it-IT/Reference/native-mapping.md) · [ja-JP](../../ja-JP/Reference/native-mapping.md) · [ko-KR](../../ko-KR/Reference/native-mapping.md) · [pt-BR](../../pt-BR/Reference/native-mapping.md) · [ru-RU](native-mapping.md) · [zh-CN](../../zh-CN/Reference/native-mapping.md) · [zh-TW](../../zh-TW/Reference/native-mapping.md)
