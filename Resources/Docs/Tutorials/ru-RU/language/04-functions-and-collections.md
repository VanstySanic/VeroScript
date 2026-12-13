# 04: Функции и коллекции

Когда `main` начинает разрастаться, выделение кода с чёткой ответственностью обычно полезнее, чем добавление новых комментариев. В этом пособии мы напишем функцию суммирования и сохраним переменное количество значений в `array<int>`.

## Шаг 1: напишите функцию суммирования

```VeroScript
int sum(array<int> values)
{
	int result = 0;
	for (int value : values)
	{
		result = result + value;
	}
	return result;
}

int main()
{
	array<int> values = array<int>();
	values.push(10);
	values.push(20);
	values.push(30);

	print("sum={}", sum(values));
	return 0;
}
```

Объявление функции задаёт тип возвращаемого значения, имя и параметры. `sum` принимает `array<int>` и возвращает `int`.

## Шаг 2: позвольте коллекции расти

`array<int>()` создаёт пустой динамический массив, а `push` добавляет элемент в конец. Также можно использовать инициализацию в фигурных скобках:

```VeroScript
int main()
{
	array<int> values = array<int>{10, 20, 30};

	values.push(40);
	for (int& value : values)
	{
		value = value + 1;
	}

	print("size={}", len(values));
	print("first={}", values[0]);
	return 0;
}
```

Обычный цикл по диапазону `for (int value : values)` получает копию элемента. Добавление `&` создаёт псевдоним элемента, поэтому изменения записываются обратно в контейнер.

## Шаг 3: используйте параметр по умолчанию

```VeroScript
void print_values(array<int> values, string label = "values")
{
	print(label);
	for (int value : values)
	{
		print(value);
	}
}

int main()
{
	array<int> values = array<int>{1, 2, 3};
	print_values(values);
	print_values(values, "numbers");
	return 0;
}
```

Параметры по умолчанию позволяют вызывающей стороне опускать типовую конфигурацию. Значение по умолчанию должно быть совместимо с типом параметра.

## Выбор контейнера

Начинайте с `array<T>` для упорядоченных расширяемых данных. Рассмотрите `map<K, V>` для поиска по ключу и `set<T>` для уникальности. Не вводите более сложный контейнер, пока этого не требует схема доступа.

## Упражнения

1. Напишите функцию `average`, которая возвращает `0.0` для пустого массива.
2. Напишите функцию, которая заменяет каждое отрицательное значение на `0`, используя цикл по диапазону со ссылкой.
3. Сохраните оценки в `map<string, int>` и выведите оценку для одного имени.

См. [`examples/dynamic_array.vs`](../../../../../VeroScript/Resources/Scripts/examples/dynamic_array.vs) и [`examples/ref_foreach.vs`](../../../../../VeroScript/Resources/Scripts/examples/ref_foreach.vs). Страница [Типы данных](../../../../../VeroScript/Resources/Docs/User/ru-RU/language-basics/data-types.md) перечисляет доступные контейнеры.

Далее: [Структуры, классы и интерфейсы](05-structs-classes-and-interfaces.md).

<!-- docs-navigation -->

---

[Учебные пособия](../index.md)

Язык: [en-US](../../en-US/language/04-functions-and-collections.md) · [de-DE](../../de-DE/language/04-functions-and-collections.md) · [es-ES](../../es-ES/language/04-functions-and-collections.md) · [fr-FR](../../fr-FR/language/04-functions-and-collections.md) · [it-IT](../../it-IT/language/04-functions-and-collections.md) · [ja-JP](../../ja-JP/language/04-functions-and-collections.md) · [ko-KR](../../ko-KR/language/04-functions-and-collections.md) · [pt-BR](../../pt-BR/language/04-functions-and-collections.md) · [ru-RU](04-functions-and-collections.md) · [zh-CN](../../zh-CN/language/04-functions-and-collections.md) · [zh-TW](../../zh-TW/language/04-functions-and-collections.md)
