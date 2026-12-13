# 03: Значения, условия и циклы

Это пособие объединяет переменные, статические типы, ветвление и повторение в небольшом калькуляторе оценок. Цель — научиться разделять задачу на состояние, решения и повторяющиеся действия.

## Шаг 1: подготовьте состояние

```VeroScript
int main()
{
	int total = 0;
	int count = 5;

	for (int i = 1; i <= count; i = i + 1)
	{
		total = total + i;
	}

	print("total={}", total);
	return 0;
}
```

`total` и `count` имеют тип `int`. Переменная `i` существует только внутри цикла `for`; локальная область видимости не даёт временному состоянию просочиться в несвязанный код.

## Шаг 2: добавьте условие

```VeroScript
int main()
{
	int total = 0;
	int count = 5;

	for (int i = 1; i <= count; i = i + 1)
	{
		total = total + i;
	}

	if (total >= 15)
	{
		print("pass: {}", total);
	}
	else
	{
		print("retry: {}", total);
	}
	return 0;
}
```

Условие `if` должно давать логический результат. Операции сравнения возвращают `bool`; используйте явные сравнения вместо того, чтобы полагаться на трактовку целого числа как условия.

## Шаг 3: перенесите данные в массив

```VeroScript
int main()
{
	int scores[4] = {72, 88, 91, 65};
	int total = 0;

	for (int i = 0; i < len(scores); i = i + 1)
	{
		total = total + scores[i];
	}

	double average = to_double(total) / len(scores);
	print("average={}", average);
	return 0;
}
```

`scores` — нативный массив фиксированного размера. Его индексы начинаются с `0`, а `len(scores)` возвращает его длину. Используйте `array<int>`, когда число элементов должно меняться во время выполнения.

## Шаг 4: используйте дробные литералы

Целую часть литерала с плавающей точкой можно опустить, если сразу после `.` следует десятичная цифра. Суффикс по-прежнему определяет тип хранения: `.5f` имеет тип `float`, а `.5` и `.5e2` — значения типа `double`.

```VeroScript
int main()
{
	float ratio = .5f;
	double half = .5;
	double fifty = .5e2;

	print("ratio={}, half={}, fifty={}", ratio, half, fifty);
	return 0;
}
```

`0.5f` и `.5f` имеют одинаковое значение и тип. После точки должна стоять десятичная цифра; одиночная `.` по-прежнему используется для доступа к членам.

## Шаг 5: обработайте исключение скрипта

Используйте `throw` для ошибки, которую скрипт может описать и от которой может восстановиться. Значение исключения может проходить через вызов функции и обрабатываться подходящим `catch`. `finally` предназначен для очистки, которая должна выполняться независимо от того, завершилась ли операция успешно или вышла через исключение:

```VeroScript
void validate_score(int score)
{
	if (score < 0)
	{
		throw "score must not be negative";
	}
}

int main()
{
	try
	{
		validate_score(-1);
	}
	catch (const string& message)
	{
		print("handled: {}", message);
	}
	finally
	{
		print("cleanup");
	}
	return 0;
}
```

Этот код выводит обработанное сообщение, а затем `cleanup`. Используйте типизированный обработчик, когда тип исключения важен; используйте `catch (...)` только как последний резервный вариант. Одиночный `throw;` внутри обработчика повторно выбрасывает исходное значение.

Полный пример работы с исключениями см. в [`examples/exceptions.vs`](../../../../../VeroScript/Resources/Scripts/examples/exceptions.vs).

## Шаг 6: проверьте инвариант с помощью `assert`

`assert(condition[, message])` — проверка времени выполнения. Условие должно иметь тип `bool`, а необязательное сообщение — `string`:

```VeroScript
int main()
{
	int total = 15;
	assert(total >= 0, "total must be non-negative");
	print("ready");
	return 0;
}
```

Истинное условие продолжает выполнение без вывода. Ложное условие сообщает об ошибке времени выполнения и останавливает текущее выполнение; это не исключение скрипта, поэтому `catch (...)` не может его перехватить.

## Шаг 7: объявление до присваивания (определённое присваивание)

Явно типизированную изменяемую локальную переменную можно объявить без инициализатора, если каждый путь потока управления присваивает ей значение до первого чтения:

```VeroScript
int select_grade(int total)
{
	int tier;
	if (total >= 15)
	{
		tier = 1;
	}
	else
	{
		tier = 2;
	}
	return tier; // valid: both branches assign tier
}
```

Если какая-либо ветвь оставляет `tier` неинициализированной (например, если опустить ветвь `else` и прочитать `tier`), компиляция завершится ошибкой определённого присваивания. Локальные переменные `const`, `auto` и ссылки по-прежнему требуют инициализатора при объявлении. Примеры константных ветвей и конструирования структур при первом присваивании см. в [`examples/definite_assignment.vs`](../../../../../VeroScript/Resources/Scripts/examples/definite_assignment.vs).

## Использованные идеи управления потоком

- `if` выбирает путь в зависимости от условия.
- `for` повторяет действия с явной инициализацией, условием и шагом.
- `try`/`catch` обрабатывает значения скрипта, выброшенные через `throw`, а `finally` выполняет очистку.
- `assert` проверяет логический инвариант и сообщает об ошибке времени выполнения при нарушении.
- `return` завершает функцию с результатом; следующее пособие активно использует его.

## Упражнения

1. Вычислите наивысшую и наинизшую оценку.
2. Посчитайте только оценки больше или равные `60`.
3. Замените фиксированный массив на `array<int>` и используйте цикл по диапазону.
4. Замените десятичный литерал вроде `0.5` на `.5`, затем используйте `.5f` там, где требуется значение `float`.
5. Добавьте типизированный `catch` и блок `finally` к функции, отклоняющей отрицательную оценку.
6. Добавьте `assert` с сообщением для инварианта в ваш расчёт оценок.

Полный пример работы с массивами см. в [`examples/arrays.vs`](../../../../../VeroScript/Resources/Scripts/examples/arrays.vs). Справочные страницы: [Переменные](../../../../../VeroScript/Resources/Docs/User/ru-RU/language-basics/variables.md), [Управление потоком](../../../../../VeroScript/Resources/Docs/User/ru-RU/language-basics/control-flow.md) и [Массивы](../../../../../VeroScript/Resources/Docs/User/ru-RU/language-basics/arrays.md).

Далее: [Функции и коллекции](04-functions-and-collections.md).

<!-- docs-navigation -->

---

[Учебные пособия](../index.md)

Язык: [en-US](../../en-US/language/03-values-and-control-flow.md) · [de-DE](../../de-DE/language/03-values-and-control-flow.md) · [es-ES](../../es-ES/language/03-values-and-control-flow.md) · [fr-FR](../../fr-FR/language/03-values-and-control-flow.md) · [it-IT](../../it-IT/language/03-values-and-control-flow.md) · [ja-JP](../../ja-JP/language/03-values-and-control-flow.md) · [ko-KR](../../ko-KR/language/03-values-and-control-flow.md) · [pt-BR](../../pt-BR/language/03-values-and-control-flow.md) · [ru-RU](03-values-and-control-flow.md) · [zh-CN](../../zh-CN/language/03-values-and-control-flow.md) · [zh-TW](../../zh-TW/language/03-values-and-control-flow.md)
