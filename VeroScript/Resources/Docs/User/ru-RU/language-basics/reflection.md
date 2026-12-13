# Рефлексия

VeroScript предоставляет рефлексию времени выполнения для запросов сведений о модулях, типах, наследовании, глобальных переменных, свободных функциях, полях, методах, элементах перечислений и метаданных объявлений. Типизированные операции также позволяют обращаться к публичным полям экземпляров скрипта и вызывать публичные методы, объявленные в скриптовых классах или интерфейсах. Рефлексия не обходит обычный контроль доступа.

## Объекты рефлексии

Язык предоставляет следующие публичные информационные типы:

- `type<T>` описывает сам тип `T`.
- `field_info<T>` описывает одно поле типа `T`.
- `method_info<T>` описывает один метод типа `T`.
- `enum_member_info<T>` описывает один элемент перечисления типа `T`.
- `module_info` описывает представление текущего модуля.
- `function_info` описывает одну видимую свободную функцию.
- `global_info` описывает одну видимую глобальную переменную верхнего уровня.

Эти типы предоставляются компилятором и не требуют импорта. Запросы используют квалифицированное имя владельца и индекс с отсчётом от нуля. Некорректный индекс вызывает ошибку времени выполнения.

## Информация о типе

Публичные члены `type<T>`:

| Член | Назначение |
| --- | --- |
| `name` | Короткое имя типа. |
| `qualified_name` | Квалифицированное имя типа, пригодное для создания `field_info<T>` и `method_info<T>`. |
| `kind()` | Возвращает категорию типа. |
| `is_abstract()` | Сообщает, является ли тип абстрактным. |
| `base_count()` / `base_name(i)` | Запрашивает количество и имена прямых базовых типов. |
| `field_count()` | Возвращает количество полей, доступных для рефлексии. |
| `method_count()` | Возвращает количество методов, доступных для рефлексии. |
| `metadata_count()`, `metadata_key(i)`, `metadata_value(i)` | Запрашивает метаданные объявления типа. |
| `has_metadata(key)`, `metadata(key)` | Ищет метаданные без ручного перебора. |
| `has_annotation(name)` | Проверяет имя аннотации; принимаются как `name`, так и `@name`. |
| `enum_member_count()`, `enum_member_name(i)`, `enum_member_value(i)` | Запрашивает элементы перечисления. |
| `enum_underlying_type()` | Возвращает базовый тип перечисления. |
| `is_scoped_enum()` | Сообщает, является ли перечисление с областью видимости (`enum class`). |

Запросы, специфичные для перечислений, имеют смысл только для типов перечислений. Перед их вызовом проверяйте `kind()`.

## Информация о поле

Создайте запрос поля с помощью `field_info<T>(owner, index)`:

```VeroScript
type<Record> info = type<Record>();
field_info<Record> field = field_info<Record>(info.qualified_name, 0);

print(field.name());
print(field.declared_type());
print(field.runtime_type());
print(field.is_static());
print(field.is_mutable());
```

Информация о поле предоставляет:

| Член | Назначение |
| --- | --- |
| `name()` | Имя поля. |
| `declared_type()` | Тип поля, как он объявлен в исходном коде. |
| `runtime_type()` | Тип, зафиксированный средой выполнения. |
| `is_static()` | Сообщает, является ли поле статическим. |
| `is_mutable()` | Сообщает, использует ли поле контекстный модификатор `mutable`. |
| `is_declared_on_type()` | Сообщает, объявлено ли поле непосредственно в запрашиваемом типе. |
| `metadata_count()`, `metadata_key(i)`, `metadata_value(i)` | Запрашивает метаданные объявления поля. |
| `has_metadata(key)`, `metadata(key)`, `has_annotation(name)` | Ищет метаданные и аннотации поля по имени. |

## Информация о методе

Создайте запрос метода с помощью `method_info<T>(owner, index)`:

```VeroScript
method_info<Record> method = method_info<Record>(info.qualified_name, 0);

print(method.name());
print(method.return_type());
print(method.parameter_count());
print(method.parameter_type(0));
print(method.parameter_is_ref(0));
print(method.parameter_is_const(0));
```

Информация о методе предоставляет:

| Член | Назначение |
| --- | --- |
| `name()` | Имя метода. |
| `return_type()` | Возвращаемый тип. |
| `parameter_count()` | Количество параметров. |
| `parameter_type(i)` | Базовый тип параметра `i`. |
| `parameter_name(i)` | Имя параметра `i`. |
| `parameter_is_ref(i)` | Сообщает, является ли параметр `i` ссылкой. |
| `parameter_is_const(i)` | Сообщает, является ли параметр `i` `const` или ссылкой только для чтения. |
| `is_static()` | Сообщает, является ли метод статическим. |
| `is_virtual()` | Сообщает, является ли метод виртуальным. |
| `is_abstract()` | Сообщает, является ли метод абстрактным. |
| `is_const()` | Сообщает, является ли метод-член `const`. |
| `is_deleted()` | Сообщает, удалён ли метод через `= delete`. |
| `is_constructor()` / `is_destructor()` | Сообщает, является ли метод конструктором или деструктором. |
| `metadata_count()`, `metadata_key(i)`, `metadata_value(i)` | Запрашивает метаданные объявления метода. |
| `has_metadata(key)`, `metadata(key)`, `has_annotation(name)` | Ищет метаданные и аннотации метода по имени. |

`parameter_type(i)` возвращает целевой тип после удаления завершающего `&` (например, для `C&`, `C const&`, `const C&` и `const C const&` метод `parameter_is_ref(i)` возвращает `true`, `parameter_type(i)` возвращает `C`, `C`, `const C`, `const C`, а `parameter_is_const(i)` — `false`, `true`, `false`, `true`). Обратите внимание, что `parameter_is_const(i)` сообщает константность слота; проверяйте также `parameter_type(i)`, чтобы определить, доступен ли целевой объект класса только для чтения.

## Исполняемая рефлексия

`set<V>` не может записывать поле, объявленное как `const`, даже через изменяемого получателя. Для `const`-получателя можно записывать только поле `mutable`. `get<V>` по-прежнему может читать эти поля.

После выбора дескрипторов для `Counter::value`, `Counter::add` и `Counter::twice` и создания экземпляра `counter` укажите явный тип значения или возвращаемого значения:

```VeroScript
field.set<int>(counter, 10);
int before = field.get<int>(counter);
int after = add.invoke<int>(counter, 5);
int doubled = twice.invoke_static<int>(21);
```

`get<V>` читает публичное поле экземпляра; `set<V>` записывает его и обновляет исходный объект структуры или класса. `invoke<R>` вызывает публичный метод экземпляра, включая методы, объявленные в интерфейсах, а `invoke_static<R>` вызывает публичный статический метод. Абстрактный метод интерфейса разрешается в конкретную реализацию получателя; публичные методы интерфейсов с телами также исполняемы. `R` может быть `void`. Тип `V` или `R` должен точно совпадать с типом времени выполнения выбранного члена. Аргументы метода позиционные, вычисляются один раз и проверяются на соответствие фиксированной сигнатуре дескриптора до вызова. Используйте `parameter_count()` и `parameter_type(i)`, чтобы различать перегрузки. Некорректные, поддельные, устаревшие, сторонние или недоступные дескрипторы завершаются ошибкой во время выполнения. Приватные и защищённые члены, члены хоста, статические поля, конструкторы, деструкторы и удалённые методы остаются доступными для инспекции, но не могут выполняться через эти API. C++, Python и C# AOT на данный момент отклоняют исполняемую рефлексию на этапе компиляции. Пакеты байт-кода от старых сборок разработки не поддерживаются — пересоберите их из исходного кода текущим компилятором. См. [полный запускаемый пример](../../../../Scripts/examples/reflection_executable.vs).

`invoke` и `invoke_static` поддерживают ссылочные параметры и возврат по ссылке. Передавайте ссылочные аргументы явно как `&value`; их типы должны точно совпадать, а изменяемые ссылки не могут привязываться к хранилищу только для чтения. Используйте `invoke<int&>(receiver, ...)` или `invoke<const int&>(receiver, ...)` для возврата по ссылке и те же аргументы типа для `invoke_static`. Возвращённые ссылки сохраняют псевдонимизацию и константность; обычное чтение значения разыменовывает их. Хранилище использует те же управляемые ячейки ссылок, что и при обычных вызовах, без копирования аргументов для имитации обратной записи. Все аргументы проверяются до входа в метод. Изменения, сделанные до выброса исключения методом, подчиняются обычной семантике вызовов.

Чтобы передать возвращённую ссылку в качестве другого ссылочного аргумента, сначала привяжите её к локальной ссылке, а затем передайте `&alias`.

Аргументы-объекты также проверяются по их статическим типам в месте вызова: допустимые восходящие приведения и пустые дескрипторы принимаются, тогда как неявные нисходящие приведения отклоняются до входа в тело метода. Используйте явный `cast<T>` перед передачей значения нисходящего типа. `set<V>` проверяет присваиваемость исходного типа к `V` на этапе компиляции. Выражения типа `void` не могут быть аргументами.

`set<V>` применяет обычное проверяемое преобразование присваивания к своему значению, поэтому значение `int` можно записать в поле `int64` с помощью `set<int64>`. Числовое переполнение отклоняется до изменения поля; при этом `V` по-прежнему должен точно совпадать с объявленным типом поля.

Аргументы-структуры и массивы фиксированного размера, передаваемые по значению, копируются при вычислении каждого аргумента, до того как последующие аргументы смогут изменить источник. Использование возвращаемой ссылки для инициализации переменной-значения, передачи аргумента по значению или возврата значения также копирует значение. Дескрипторы классов и интерфейсов сохраняют обычную семантику. Пересоберите старые пакеты байт-кода из исходников, чтобы получить эти исправления компилятора.

## Информация о модуле, свободных функциях, глобальных переменных и элементах перечислений

`module_info()` открывает объявления, видимые из входного модуля. Используйте `function_count()`, `global_count()` и `type_count()` как границы, затем создавайте `function_info(i)` или `global_info(i)`. `type_name(i)` возвращает имя каждого видимого скриптового типа. Импортированные приватные объявления не раскрываются; приватные объявления входного модуля и экспортированные импортированные объявления остаются видимыми согласно обычным правилам `import`/`export`.

`function_info` сообщает имя, стабильное имя связывания, путь модуля, сигнатуру возвращаемого значения и параметров, флаги ссылочности/`const`, флаги удалённости/экспорта и метаданные объявления. `global_info` сообщает имя, имя связывания, путь модуля, объявленный тип и тип времени выполнения, флаги `const`/экспорта и метаданные объявления. Статические поля-члены остаются полями и не дублируются в `global_info`.

Для перечисления `E` создайте `enum_member_info<E>(type<E>().qualified_name, i)`, чтобы получить имя элемента, полное значение `int64` и метаданные объявления. Это дополняет компактные запросы перечислений, уже доступные в `type<E>`.

## Метаданные объявлений

Объявления могут нести аннотации. Язык хранит имена аннотаций, ключи и значения, но не приписывает им прикладного смысла:

```VeroScript
@entity(sample)
struct BaseRecord
{
	int id;
};

struct Record : BaseRecord
{
	@data(display)
	mutable string label;

	@call(sample)
	virtual int add(const int& value) const
	{
		return id + value;
	}
};
```

Хост, редактор или другой инструмент может перечислять эти сведения через `metadata_count()`, `metadata_key(i)` и `metadata_value(i)` либо использовать `has_metadata(key)`, `metadata(key)` и `has_annotation(name)` для прямого поиска. Отсутствующий ключ возвращает пустую строку из `metadata(key)`; используйте `has_metadata(key)`, когда нужно отличить пустое значение от отсутствующего ключа. В этом примере `@entity`, `@data` и `@call` — запрашиваемые имена метаданных, а не встроенная бизнес-логика; скрипт или интеграция хоста может задавать собственные соглашения.

Аннотации в каталоге привязок хоста и рефлексия скрипта времени выполнения — два отдельных уровня. Каталог привязок описывает API хоста, тогда как информационные типы рефлексии опрашивают текущий скомпилированный модуль скрипта.

## Полный пример

Следующий пример запрашивает наследование, поля, методы, статические методы, глобальные переменные верхнего уровня, элементы перечислений и метаданные объявлений:

```VeroScript
@setting(primary)
export const int ReflectionVersion = 1;

@utility(sample)
export int echo_value(const int& value)
{
	return value;
}

enum class RecordState
{
	@display(primary)
	Ready,
	Archived
};

struct BaseRecord
{
	int id;

	int read_id() const
	{
		return id;
	}
};

@entity(sample)
struct Record : BaseRecord
{
	@data(display)
	mutable string label;

	@call(sample)
	virtual int add(const int& value) const
	{
		return id + value;
	}

	static int identity(int value)
	{
		return value;
	}
};

int main()
{
	type<Record> info = type<Record>();
	print("{} ({})", info.name, info.kind());
	print("bases={}, fields={}, methods={}",
		info.base_count(), info.field_count(), info.method_count());

	for (int i = 0; i < info.field_count(); i++)
	{
		field_info<Record> field = field_info<Record>(info.qualified_name, i);
		print("field {}: declared={}, runtime={}, static={}",
			field.name(), field.declared_type(), field.runtime_type(), field.is_static());
	}

	for (int i = 0; i < info.method_count(); i++)
	{
		method_info<Record> method = method_info<Record>(info.qualified_name, i);
		print("method {}: returns={}, params={}, static={}, virtual={}",
			method.name(), method.return_type(), method.parameter_count(),
			method.is_static(), method.is_virtual());
	}

	module_info module = module_info();
	print("module={}, functions={}, globals={}, types={}",
		module.path(), module.function_count(), module.global_count(), module.type_count());

	for (int i = 0; i < module.function_count(); i++)
	{
		function_info function_meta = function_info(i);
		print("function {}: returns={}, exported={}",
			function_meta.name(), function_meta.return_type(), function_meta.is_exported());
	}

	for (int i = 0; i < module.global_count(); i++)
	{
		global_info global_meta = global_info(i);
		print("global {}: declared={}, runtime={}, const={}",
			global_meta.name(), global_meta.declared_type(),
			global_meta.runtime_type(), global_meta.is_const());
	}

	type<RecordState> state_type = type<RecordState>();
	enum_member_info<RecordState> state =
		enum_member_info<RecordState>(state_type.qualified_name, 0);
	print("enum member {}={} annotated={}",
		state.name(), state.value(), state.has_annotation("display"));
	return 0;
}
```

Запускаемую версию см. в пункте о рефлексии в [Указателе примеров](../examples.md). API рефлексии не зависит от типа возврата точки входа; в примере используется `int main` с явным возвратом кода состояния процесса.

## Границы и ошибки

- Рефлексия поддерживает инспекцию и показанные выше типизированные исполняемые операции; она не предоставляет неограниченного динамического доступа к произвольным членам.
- `field_count()`, `method_count()` и счётчики элементов перечислений описывают текущую информацию о типе времени выполнения; проверяйте границы перед индексацией.
- Отсутствующая информация о типе, недопустимые индексы и неприменимые запросы являются ошибками времени выполнения. Не трактуйте некорректный индекс как пустой результат.

Базовые правила типов описаны в разделах [Типы данных](data-types.md), [Структуры](structs.md), [Классы](classes.md) и [Перечисления](enums.md). Описания интерфейсов со стороны хоста рассмотрены в разделе [Каталоги привязок](../../../../../../Extensions/Language/Cpp/Resources/Docs/User/ru-RU/bindings.md).

## Структурированная рефлексия

<a id="reflection-metadata-contract"></a>

Типы `type<T>`, `field_info`, `method_info`, `module_info`, `function_info`, `global_info` и `enum_member_info` предоставляют `annotation_count`/`annotation`/`annotations`, `comment_count`/`comment`/`comments`, `documentation`, `comments_available`, `comments_retention`, `declaration` и `source_metadata`. Проверяйте счётчики перед индексацией. `annotation_info` и `annotation_argument_info` предоставляют `argument_count`/`argument`/`arguments`; типизированный доступ к значению должен соответствовать скалярному виду. `definition()` возвращает зарегистрированные описательные сведения; используйте `is_valid()`, когда определение может быть не зарегистрировано.

Доступность комментариев выбирается хостом: `Full`, `Documentation` или `NoComments`; значение `Unavailable` означает, что исходная информация отсутствует. `NoComments` не удаляет аннотации или отдельно зарегистрированную документацию. Объекты метаданных удерживают неизменяемый снимок, поэтому горячая перезагрузка не перенаправляет старый объект незаметно. Запросы метаданных не обходят проверки доступа и не делают приватные члены вызываемыми.

[Аннотации и метаданные исходного кода](annotations.md)

## Рефлексия вложенных типов

Используйте `display_name()`, `is_nested()`, `is_local()`, `declaring_type_name()`, `declaring_function_name()` и `access()` для определения владения. `access()` возвращает `none` для объявления вне типа. `qualified_name` остаётся конкретным идентификатором времени выполнения; отображаемые имена не являются ключами поиска.

`nested_type_count()`, `nested_type_name(i)`, `nested_type_parameter_count(i)` и `nested_type_declaration(i)` перечисляют непосредственно принадлежащие и доступные объявления типов, включая нематериализованные шаблоны. Счётчики параметров исключают захваченные внешние параметры. Псевдонимы не являются дополнительными типами времени выполнения. Контекст доступа фиксируется при создании запроса. Локальные и приватные имена не добавляются в глобальное обнаружение.

## Метаданные шаблонов

`module_info.template_declaration_count()` перечисляет открытые объявления без их инстанцирования. Индексированные запросы `template_declaration_id`/`name`/`kind`/`owner` идентифицируют каждую запись. `template_parameter_count`, `template_own_parameter_count` и `template_enclosing_parameter_count` разделяют окружения. Запросы параметров принимают `(declaration_index, parameter_index)` и предоставляют `template_parameter_id`/`name`/`kind`/`value_type`/`default`/`is_enclosing`; объединённый список параметров помещает внешние параметры первыми.

`type<T>`, `method_info<T>` и `function_info` предоставляют `template_declaration_id()`, `template_argument_count()` и индексированные запросы `template_argument_encoding`/`name`/`kind`/`value_type`. Отдельные запросы `template_enclosing_argument_count`/`encoding`/`name` описывают внешние аргументы. Обычные объявления имеют пустые идентификаторы и нулевые счётчики. Кодировки сохраняют разрядность целых чисел, знаковость и идентичность перечислений; отображаемые имена не являются ключами идентичности. Открытые запросы не создают исполняемых методов. Существующие счётчики параметров только для типов сохраняют свой смысл.

<!-- docs-navigation -->

---

[Документация пользователя](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/ru-RU/index.md)

Язык: [en-US](../../en-US/language-basics/reflection.md) · [de-DE](../../de-DE/language-basics/reflection.md) · [es-ES](../../es-ES/language-basics/reflection.md) · [fr-FR](../../fr-FR/language-basics/reflection.md) · [it-IT](../../it-IT/language-basics/reflection.md) · [ja-JP](../../ja-JP/language-basics/reflection.md) · [ko-KR](../../ko-KR/language-basics/reflection.md) · [pt-BR](../../pt-BR/language-basics/reflection.md) · [ru-RU](reflection.md) · [zh-CN](../../zh-CN/language-basics/reflection.md) · [zh-TW](../../zh-TW/language-basics/reflection.md)
