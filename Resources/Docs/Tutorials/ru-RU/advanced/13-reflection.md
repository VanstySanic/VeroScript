# 13: Отражение во время выполнения

В этом пособии создаётся небольшой инспектор типов для объяснения API отражения VeroScript. Отражение открывает метаданные текущей системы типов скрипта и типизированные операции над открытыми скриптовыми полями и методами. Оно полезно для инструментов, редакторов и адаптеров сериализации; оно не превращает произвольные члены в динамический интерфейс вызова по строкам и не обходит контроль доступа.

## Шаг 1: добавьте метаданные к объявлениям

Аннотации можно прикреплять к типам, полям, методам, свободным функциям, глобальным переменным и элементам перечислений:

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

	int score;

	int add_score(int amount)
	{
		score += amount;
		return score;
	}
};
```

Язык хранит имена аннотаций, ключи и значения, но не интерпретирует их прикладной смысл. Здесь `entity`, `data` и `call` — пользовательские соглашения о метаданных, а не ключевые слова, автоматически генерирующие поведение.

Следующие шаги продолжаются в том же файле. Сохраните это объявление `Record` и заменяйте или расширяйте `main` по мере продвижения.

## Шаг 2: получите информацию о типе

`type<Record>` описывает сам тип `Record`:

```VeroScript
int main()
{
	type<Record> info = type<Record>();
	print("name={}, qualified={}", info.name, info.qualified_name);
	print("kind={}, abstract={}", info.kind(), info.is_abstract());
	print("fields={}, methods={}", info.field_count(), info.method_count());
	return 0;
}
```

`name` — короткое имя, а `qualified_name` — квалифицированное имя. Объекты информации о полях и методах конструируются по этому квалифицированному имени и индексу с нуля, поэтому обычно сначала получают объект `type<T>`.

## Шаг 3: перечислите поля

Прочитайте каждое поле с помощью `field_info<Record>(info.qualified_name, i)`:

```VeroScript
int main()
{
	type<Record> info = type<Record>();

	for (int i = 0; i < info.field_count(); i++)
	{
		field_info<Record> field = field_info<Record>(info.qualified_name, i);
		print("field {}: declared={}, runtime={}, static={}, mutable={}",
			field.name(), field.declared_type(), field.runtime_type(),
			field.is_static(), field.is_mutable());

		for (int j = 0; j < field.metadata_count(); j++)
		{
			print("  metadata {}={}", field.metadata_key(j), field.metadata_value(j));
		}
	}

	return 0;
}
```

Информация о поле также сообщает, объявлено ли поле непосредственно в текущем типе и использует ли оно контекстный модификатор `mutable`. `declared_type()` полезен для отображения исходного объявления, а `runtime_type()` — типа, записанного средой выполнения.

## Шаг 4: перечислите методы и параметры

`method_info<T>` предоставляет модификаторы методов и сведения о параметрах:

```VeroScript
int main()
{
	type<Record> info = type<Record>();

	for (int i = 0; i < info.method_count(); i++)
	{
		method_info<Record> method = method_info<Record>(info.qualified_name, i);
		print("method {}: returns={}, static={}, virtual={}, const={}",
			method.name(), method.return_type(), method.is_static(),
			method.is_virtual(), method.is_const());

		for (int j = 0; j < method.parameter_count(); j++)
		{
			print("  param {}: name={}, type={}, ref={}, const={}",
				j, method.parameter_name(j), method.parameter_type(j),
				method.parameter_is_ref(j), method.parameter_is_const(j));
		}
	}

	return 0;
}
```

`parameter_type(j)` возвращает базовый тип после снятия `T&` или `const T&`. Проверяйте `parameter_is_ref(j)` и `parameter_is_const(j)` отдельно, когда инструменту нужно восстановить полную семантику параметра.

## Шаг 5: изучите поверхность модуля

`module_info` перечисляет свободные функции, глобальные переменные верхнего уровня и скриптовые типы, видимые из входного модуля. Конструируйте `function_info(i)` и `global_info(i)` с индексами в пределах его счётчиков:

```VeroScript
module_info module = module_info();
print("module={}, globals={}, types={}",
	module.path(), module.global_count(), module.type_count());

for (int i = 0; i < module.function_count(); i++)
{
	function_info function_meta = function_info(i);
	print("{} -> {}", function_meta.name(), function_meta.return_type());
}

for (int i = 0; i < module.global_count(); i++)
{
	global_info global_meta = global_info(i);
	print("global {}: declared={}, const={}",
		global_meta.name(), global_meta.declared_type(), global_meta.is_const());
}
```

Все дескрипторы объявлений предоставляют `has_metadata(key)`, `metadata(key)` и `has_annotation(name)`. Для аннотаций элементов перечислений конструируйте `enum_member_info<E>(type<E>().qualified_name, i)`.

Например, прочитайте первый элемент `RecordState`:

```VeroScript
type<RecordState> state_type = type<RecordState>();
enum_member_info<RecordState> state =
	enum_member_info<RecordState>(state_type.qualified_name, 0);

print("{}={}, annotated={}",
	state.name(), state.value(), state.has_annotation("display"));
```

## Шаг 6: обрабатывайте счётчики и ошибки

Запросы отражения используют счётчики и индексы вместо возврата потенциально пустого динамического объекта. Проверяйте число полей, методов, функций, глобальных переменных, типов или элементов перечислений до индексации. Индексы вне диапазона, отсутствующая информация о типе и неприменимые запросы являются ошибками времени выполнения.

Типизированное исполняемое отражение ограничено открытыми скриптовыми полями экземпляра и открытыми скриптовыми методами экземпляра или статическими методами. Оно не обходит контроль доступа и не предоставляет неограниченного строкового поиска и вызова. Имена вида `__reflection_*` — внутренние вспомогательные символы, а не скриптовый API; не используйте их напрямую.

## Шаг 7: чтение, запись и вызов выбранных членов

Выберите дескрипторы по их метаданным, затем укажите точный тип поля или возвращаемого значения в типизированной операции. Аргументы методов передаются позиционно:

```VeroScript
int main()
{
	type<Record> info = type<Record>();
	int score_index = -1;
	int add_index = -1;
	int identity_index = -1;
	for (int i = 0; i < info.field_count(); i++)
	{
		field_info<Record> candidate = field_info<Record>(info.qualified_name, i);
		if (candidate.name() == "score")
		{
			score_index = i;
		}
	}
	for (int i = 0; i < info.method_count(); i++)
	{
		method_info<Record> candidate = method_info<Record>(info.qualified_name, i);
		if (candidate.name() == "add_score")
		{
			add_index = i;
		}
		if (candidate.name() == "identity")
		{
			identity_index = i;
		}
	}
	if (score_index < 0 || add_index < 0 || identity_index < 0) return 1;

	field_info<Record> score = field_info<Record>(info.qualified_name, score_index);
	method_info<Record> add = method_info<Record>(info.qualified_name, add_index);
	method_info<Record> identity = method_info<Record>(info.qualified_name, identity_index);
	Record record = Record();
	score.set<int>(record, 10);
	print("score={}", score.get<int>(record));
	print("add_score={}", add.invoke<int>(record, 5));
	print("identity={}", identity.invoke_static<int>(21));
	return 0;
}
```

`get<V>` и `set<V>` работают с полем экземпляра; `invoke<R>` вызывает метод экземпляра, а `invoke_static<R>` — статический метод. Тип значения или возврата выбранного члена должен точно совпадать с `V` или `R`. Полный справочник описывает неподдерживаемые сигнатуры и ограничения конкретных бэкендов.

## Упражнения

1. Добавьте статический метод в `Record` и найдите его с помощью `is_static()`.
2. Выведите прямые базовые типы `Record` с помощью `base_count()` и `base_name(i)`.
3. Выведите элементы `RecordState` с помощью `enum_member_count()`, `enum_member_name(i)` и `enum_member_value(i)`.
4. Напишите инструмент, выводящий только поля с метаданными `@data`.

Полные правила см. в [Отражении](../../../../../VeroScript/Resources/Docs/User/ru-RU/language-basics/reflection.md). Пример инспекции: [`examples/reflection.vs`](../../../../../VeroScript/Resources/Scripts/examples/reflection.vs), исполняемые операции: [`examples/reflection_executable.vs`](../../../../../VeroScript/Resources/Scripts/examples/reflection_executable.vs). Описания интерфейса хоста и скриптовое отражение — разные уровни; каталоги хоста описаны в [Каталогах привязок](../../../../../Extensions/Language/Cpp/Resources/Docs/User/ru-RU/bindings.md).

На этом основной маршрут учебных пособий завершён. Обращайтесь к [справочнику инструментария](../../../User/ru-RU/toolchain/index.md) или [справочнику стандартной библиотеки](../../../../../VeroScript/Resources/Docs/User/ru-RU/standard-library/index.md) по мере необходимости.

<!-- docs-navigation -->

---

[Учебные пособия](../index.md)

Язык: [en-US](../../en-US/advanced/13-reflection.md) · [de-DE](../../de-DE/advanced/13-reflection.md) · [es-ES](../../es-ES/advanced/13-reflection.md) · [fr-FR](../../fr-FR/advanced/13-reflection.md) · [it-IT](../../it-IT/advanced/13-reflection.md) · [ja-JP](../../ja-JP/advanced/13-reflection.md) · [ko-KR](../../ko-KR/advanced/13-reflection.md) · [pt-BR](../../pt-BR/advanced/13-reflection.md) · [ru-RU](13-reflection.md) · [zh-CN](../../zh-CN/advanced/13-reflection.md) · [zh-TW](../../zh-TW/advanced/13-reflection.md)
