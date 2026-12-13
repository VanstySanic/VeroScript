# 05: Структуры, классы и интерфейсы

В этом пособии на небольшом примере читаемого объекта сравниваются три пользовательских типа: структуры для значений, классы для разделяемой идентичности и интерфейсы для заменяемого поведения.

## Шаг 1: представьте значение с помощью структуры

```VeroScript
struct Point
{
	int x = 0;
	int y = 0;

	int distance_score() const
	{
		return x * x + y * y;
	}
};

int main()
{
	Point point = Point();
	point.x = 3;
	point.y = 4;
	print(point.distance_score());
	return 0;
}
```

Структура обычно представляет набор значений. Присваивание структуры другой переменной понимается как копирование значения, что хорошо подходит для координат, настроек и небольших записей.

## Шаг 2: представьте разделяемую идентичность с помощью класса

```VeroScript
class Counter
{
public:
	int value = 0;

	Counter(int initial)
	{
		value = initial;
	}

	void add(int amount)
	{
		value = value + amount;
	}
};

int main()
{
	Counter first = Counter(10);
	Counter second = first;
	second.add(5);
	print(first.value);
	return 0;
}
```

Этот код выводит `15`, поскольку `first` и `second` ссылаются на один и тот же объект класса. Присваивание класса копирует идентичность объекта, а не создаёт независимый объект. Когда нужно отдельное состояние, сконструируйте другой объект.

Члены класса по умолчанию закрыты (`private`), поэтому в примере используется `public:` для конструктора и членов. В более крупной программе оставляйте поля закрытыми, если вызывающий код должен работать через контролируемые операции.

### Преобразующие конструкторы и `explicit`

Конструктор без `explicit` с одним параметром-значением может участвовать в неявном преобразовании. Помечайте его как `explicit`, если конструирование должно происходить только напрямую или через `cast<T>`:

```VeroScript
struct UserId
{
	int value;
	explicit UserId(int input)
	{
		value = input;
	}
};

UserId direct(7);
UserId converted = cast<UserId>(8);
```

Запись `UserId invalid = 9;` отклоняется. Это сохраняет предсказуемость разрешения перегрузок и предотвращает случайное создание обёрток.

`(T)expression` является синтаксическим сахаром для `cast<T>(expression)` и подчиняется ровно тем же правилам преобразования:

```VeroScript
double b = 3.75;
int a = (int)b;
int same = cast<int>(b);
```

Предпочитайте `cast<T>`, когда простое имя пользовательского типа можно спутать со скрывающим его выражением значения. `(void)expression;` — явный отброс результата, допустимый только как инструкция. Он вычисляет выражение один раз, сохраняет побочные эффекты и ошибки времени выполнения и отбрасывает результат; обычное `expression;` имеет то же поведение во время выполнения. Такая форма также допустима в инициализаторе `for`, но `(void)expression` нельзя использовать как вложенное значение или аргумент функции.

```VeroScript
int calls = 0;
int touch(double value)
{
	calls += 1;
	return (int)value;
}

int main()
{
	(void)touch(2.75);
	print(calls);
	return 0;
}
```

### Поля кэша `mutable`

Используйте контекстное ключевое слово `mutable` только для нестатического поля `struct` или `class`, когда метод `const` должен обновлять внутреннее состояние реализации, например кэш. Оно не делает объект доступным для записи в целом, не делает код потокобезопасным и не может сочетаться с `const`, `static` или ссылочным полем.

```VeroScript
struct Label
{
	string source;
	mutable string cached;

	string text() const
	{
		if (cached == "")
		{
			cached = source;
		}
		return cached;
	}
};
```

### Переносимые данные только для чтения

Используйте двухуровневые квалификаторы `const` вместо обёртки только для чтения (`readonly<T>` был удалён в 0.5.1): `const S` защищает слот типа значения, тогда как для дескриптора класса `const C` делает целевой объект доступным только для чтения, `C const` фиксирует слот, а `const C const` фиксирует оба.

Используйте `const_cast<T>(value)` только для снятия внешнего `const` слота, когда исходное выражение имеет тот же канонический тип, что и `T`. Он никогда не снимает объектный `const` с `const C`, а обычный `cast<T>` намеренно сохраняет `const`.

Сохраните объявление `Label` выше и используйте этот `main` для следующего шага; первый вывод — `source`.

```VeroScript
int main()
{
	Label label = Label();
	label.source = "source";
	const Label published = label;
	print(published.text());

	// Deliberate outer-slot escape on a const value slot:
	Label copy = const_cast<Label>(published);
	copy.cached = "recomputed";
	return 0;
}
```

### Выбор между `cast` и `try_cast`

Используйте `cast<T>`, когда преобразование обязательно, а неудачное проверяемое ссылочное преобразование должно быть ошибкой. Используйте `try_cast<T>`, когда отношение может не выполняться и вызывающая сторона должна проверить `optional<T>`:

```VeroScript
class Base
{
};

class Derived : public Base
{
};

class Other
{
};

int main()
{
	Base value = Derived();
	optional<Derived> found = try_cast<Derived>(value);
	optional<Other> missing = try_cast<Other>(value);

	if (found.has_value())
	{
		print("derived");
	}
	if (!missing.has_value())
	{
		print("not compatible");
	}
	return 0;
}
```

`try_cast<T>` обрабатывает примитивные преобразования, преобразования scoped enum и ссылочные/интерфейсные преобразования; он не вызывает `explicit`-конструктор. Полные правила преобразований см. в [Преобразованиях типов](../../../../../VeroScript/Resources/Docs/User/ru-RU/language-reference/type-conversions.md).

`cast<T>` также может запрашивать подходящий пользовательский оператор преобразования. `try_cast<T>` не вызывает пользовательские конструкторы или операторы преобразования.

## Шаг 3: опишите поведение с помощью интерфейса

```VeroScript
interface IReadable
{
	virtual int read() const = 0;
};

class Sensor : public IReadable
{
public:
	int value = 42;

	int read() const override
	{
		return value;
	}
};

int read_twice(IReadable value)
{
	return value.read() + value.read();
}

int main()
{
	Sensor sensor = Sensor();
	print(read_twice(sensor));
	return 0;
}
```

Интерфейс не создаёт объектов; он задаёт, что обязана предоставить реализация. `read_twice` зависит от контракта `IReadable`, а не от одного конкретного типа датчика.

## Шаг 4: определите статический служебный тип

Используйте `static class` или `static struct`, когда тип является лишь именованным контейнером для операций или констант. Каждый объявленный член считается статическим, поэтому вызывающий код использует имя типа и `::` без создания объекта:

```VeroScript
public static class Math
{
	public int Base = 40;
	public int Add(int value)
	{
		return Math::Base + value;
	}
}

static struct Limits
{
	int MaxRetries = 3;
}

void main()
{
	print(Math::Add(2));
	print(Limits::MaxRetries);
}
```

Статические служебные типы нельзя конструировать, наследовать или объявлять обобщёнными. Они не могут содержать конструкторов, деструкторов, членов `using`, блока инициализации по умолчанию, полей `mutable` или модификаторов экземпляра вроде `virtual` и `const`. Используйте обычный `class` или `struct`, когда типу нужно состояние экземпляра или наследование.

## Практический выбор

- Используйте `struct`, когда полезны независимые копии значений.
- Используйте `class`, когда несколько частей программы должны разделять изменяемую идентичность.
- Используйте `interface`, когда вызывающий код должен зависеть от поведения, а не от конкретной реализации.
- Используйте статический служебный тип, когда идентичность объекта и состояние экземпляра не нужны.

## Упражнения

1. Добавьте метод `move` в `Point`.
2. Добавьте `reset` в `Counter`, а затем сделайте `value` закрытым (`private`).
3. Создайте вторую реализацию `IReadable` с именем `FixedSensor`.

См. [Структуры](../../../../../VeroScript/Resources/Docs/User/ru-RU/language-basics/structs.md), [Классы](../../../../../VeroScript/Resources/Docs/User/ru-RU/language-basics/classes.md) и [Интерфейсы](../../../../../VeroScript/Resources/Docs/User/ru-RU/language-basics/interfaces.md). Объединённый пример: [`examples/object_basics.vs`](../../../../../VeroScript/Resources/Scripts/examples/object_basics.vs).

Далее: [Ссылки, возврат ссылок и захваты в лямбдах](06-references-and-captures.md).

<!-- docs-navigation -->

---

[Учебные пособия](../index.md)

Язык: [en-US](../../en-US/language/05-structs-classes-and-interfaces.md) · [de-DE](../../de-DE/language/05-structs-classes-and-interfaces.md) · [es-ES](../../es-ES/language/05-structs-classes-and-interfaces.md) · [fr-FR](../../fr-FR/language/05-structs-classes-and-interfaces.md) · [it-IT](../../it-IT/language/05-structs-classes-and-interfaces.md) · [ja-JP](../../ja-JP/language/05-structs-classes-and-interfaces.md) · [ko-KR](../../ko-KR/language/05-structs-classes-and-interfaces.md) · [pt-BR](../../pt-BR/language/05-structs-classes-and-interfaces.md) · [ru-RU](05-structs-classes-and-interfaces.md) · [zh-CN](../../zh-CN/language/05-structs-classes-and-interfaces.md) · [zh-TW](../../zh-TW/language/05-structs-classes-and-interfaces.md)
