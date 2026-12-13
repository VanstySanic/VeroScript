# Отображение скриптов

`VS::Json::converter<T>` преобразует объекты скриптов в активной ВМ и генерирует входную и выходную Schema. Зарегистрируйте нативное расширение, затем передайте его привязки, процессоры, зависимости и владельцев (Owners) в окружение модуля перед компиляцией. Владелец проекта объявляет зависимость от провайдера `json`. Один только каталог не может установить процессор компиляции. Нативное отображение C++ остаётся независимым.

`write(value)` принимает ссылку только для чтения (`const T&`). `write_with_options`/`read_with_options`/`try_write`/`try_read` и их варианты с параметрами разделяют общий контракт: обычный сбой возвращает `false` с `VS::Json::error` и неизменным выходным значением; успех очищает ошибку. Отмена, таймаут и неустранимые сбои ВМ по-прежнему завершают выполнение.

Скалярные значения `bool`, целые числа, конечные числа с плавающей точкой и строки сохраняют типы JSON и проверяемые диапазоны без преобразования целых чисел через `double`. Перечисления используют имена членов, опционально `JsonName`. Массивы, деки, очереди, стеки и очереди с приоритетом используют порядок `values()`, стеки — снизу вверх. Множества (`set`) отклоняют дубликаты; мультимножества (`multiset`) сохраняют кратность. `map`/`ordered_map` со строковыми ключами используют объекты; другие отображения и все мультиотображения требуют массивов `key_value_pairs`. Отображаются открытые поля экземпляров структур и классов, классы могут быть `null`, а `VS::Json::value` остаётся без изменений. Порядок хэш-контейнеров следует их контракту; используйте упорядоченные контейнеры для сохранения порядка вставки. Специальные типы хоста и функций требуют явных конвертеров.

Аннотации: `JsonName(value)` переименовывает поля и члены перечислений; `JsonIgnore` пропускает ввод и вывод; `JsonRequired` требует наличия поля, причём допустимость `null` определяется отдельно; `JsonSerializeOnly` отклоняет ввод; `JsonDeserializeOnly` опускает вывод; `JsonProperty(name,setter)` добавляет явный константный геттер без параметров (отсутствие сеттера означает только вывод); `JsonFactory(type)` использует `create(value,context)`; `JsonConverter(type)` выбирает адаптер. Доступные унаследованные открытые поля включаются, статические и недоступные поля исключаются, `const`-поля работают только на вывод. Отсутствующие необязательные поля сохраняют обычные значения по умолчанию после конструирования. Дублирующиеся имена и конфликтующие правила вызывают ошибку. Неизвестные поля вызывают ошибку, если не задано `set_ignore_unknown(true)`.

`mapping_options` предоставляет `ignore_unknown`/`numeric_enums`/`key_value_pairs`/`exact_floating` и сеттеры, а также `set_limits(depth,nodes)`: глубина `1–256`, число узлов положительное. Каждая копия конфигурации по значению создаёт независимый контекст преобразования. `instance_pointer` использует экранирование JSON Pointer. Циклы классов вызывают ошибку; разделяемые ссылки в разных ветвях повторяют значения. Декодирование фиксирует вновь созданное значение только при успехе; фабрики, свойства и конвертеры при этом могут изменять внешнее состояние.

Адаптеры реализуют статические методы `encode(const Target&,VS::Json::value&,mapping_context)`, `decode(VS::Json::value,Target&,mapping_context)`, `schema(mapping_context)`. `custom_converter<Target,Adapter>` дополнительно требует `create(value,context) -> Target`. Структуры без конструктора по умолчанию требуют фабрику или `create`; классы могут начинаться с `null`. Используйте `context.fail`/`fail_range`/`adopt(error)`; возврат `false` без диагностики превращается в `Callback`. Вложенные `converter::encode`/`decode`/`schema_nested` разделяют контекст. Пользовательская Schema должна описывать фактическое преобразование.

`schema()` возвращает входную Schema; `schema_with_options(options,false)` возвращает выходную Schema. Обязательные, игнорируемые, неизвестные и запрещённые поля, диапазоны целых чисел, элементы, перечисления и допустимость `null` следуют выбранному направлению. Рекурсивные типы используют `$defs` без вызова конструкторов. `schema_nested` кэширует по типу И направлению; переключение `set_schema_input` не может переиспользовать неверные определения.

Автоматические отображения предназначены для типов, объявленных непосредственно в модуле или пространстве имён. Локальные и вложенные типы данных не получают вспомогательных функций модуля; `JsonFactory`/`JsonConverter` в них сообщают об ограничении области видимости. Используйте `custom_converter` в допустимой видимой области. Вместо этого `JsonPolymorphic` генерирует статические методы в нешаблонном классе таблицы, который может быть локальным или вложенным. Сгенерированные объявления подчиняются правилам владения, видимости, конструирования и доступа. Разрешайте поля, псевдонимы, базовые типы и адаптеры в объявляющем их модуле; следуйте прямым импортам и реэкспортам, арности и значениям по умолчанию шаблонов, а также приоритету модулей. Сохраняйте параметры шаблонов типов и значений, включая целые числа, `bool`, значения перечислений и квалифицированные `constexpr`-выражения. Различные закрытые типы имеют отдельные кэши Schema; поля `static constexpr` остаются исключёнными.

Библиотеки, собранные с JSON-процессором, сохраняют сгенерированные методы преобразования. Обычные библиотеки `.vslib` могут получать потребительские отображения для доступных открытых полей с учётом правил конструирования и доступа. Вся генерация остаётся ограниченной бюджетами операций процессора, байтов исходного кода и работы. Автономный AOT и другие хосты должны объявлять свой фактически поддерживаемый путь преобразования; покрытие ВМ не является кроссплатформенной гарантией.

```cpp
Description.Bindings = Registry.GetBindings();
Description.CompileProcessing.Registry = Registry.GetProcessors();
Description.AvailableDependencies = Registry.GetDependencies();
Description.Owners = Registry.GetOwners();
```

```VeroScript
struct Record
{
public:
	@JsonName(value="record_id") @JsonRequired int64 id = 7;
	string name = "default";
	@JsonIgnore int transient = 0;
};

int main()
{
	Record source = Record();
	VS::Json::value document = VS::Json::converter<Record>::write(source);
	Record result = VS::Json::converter<Record>::read(document);
	VS::Json::schema shape = VS::Json::compile_schema(VS::Json::converter<Record>::schema());
	assert(result.id == 7 && shape.is_valid(document));
	return 0;
}
```

```cpp
static bool encode(const Target& input, VS::Json::value& output, VS::Json::mapping_context context);
static bool decode(VS::Json::value input, Target& output, VS::Json::mapping_context context);
static VS::Json::value schema(VS::Json::mapping_context context);
```

<!-- docs-navigation -->

---

[JSON](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/ru-RU/index.md)

[en-US](../../en-US/Reference/script-mapping.md) · [de-DE](../../de-DE/Reference/script-mapping.md) · [es-ES](../../es-ES/Reference/script-mapping.md) · [fr-FR](../../fr-FR/Reference/script-mapping.md) · [it-IT](../../it-IT/Reference/script-mapping.md) · [ja-JP](../../ja-JP/Reference/script-mapping.md) · [ko-KR](../../ko-KR/Reference/script-mapping.md) · [pt-BR](../../pt-BR/Reference/script-mapping.md) · [ru-RU](script-mapping.md) · [zh-CN](../../zh-CN/Reference/script-mapping.md) · [zh-TW](../../zh-TW/Reference/script-mapping.md)
