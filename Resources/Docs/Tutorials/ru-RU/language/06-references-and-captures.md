# 06: Ссылки, возврат ссылок и захваты в лямбдах

В этом пособии на нескольких небольших исполняемых программах объясняется разница между псевдонимом существующего значения и замыканием, разделяющим внешнее состояние. Ссылки полезны для изменения существующего объекта или элемента на месте; захваты в лямбдах определяют, как замыкание хранит внешнюю привязку.

## Шаг 1: создайте локальный ссылочный псевдоним

```VeroScript
int main()
{
	int score = 40;
	int& alias = score;
	alias += 2;

	print("score={}, alias={}", score, alias);
	return 0;
}
```

`alias` — не второе целое число. Это ссылочный псевдоним для `score`, поэтому запись через `alias` изменяет `score`. Ссылку нельзя перепривязать к другому целому после инициализации; используйте обычную переменную, когда нужно независимое значение.

## Шаг 2: передайте ссылку в функцию

```VeroScript
void add_one(int& value)
{
	value += 1;
}

int main()
{
	int value = 40;
	add_one(&value);
	print(value);
	return 0;
}
```

`int&` объявляет записываемый ссылочный параметр. Вызов использует `&value`, чтобы сделать операцию псевдонимирования явной. Для доступа только для чтения используйте `const int&`: это позволяет избежать копирования и запрещает функции изменять объект через эту ссылку.

## Шаг 3: верните записываемую ссылку

Ссылка также может быть возвращаемым значением функции, но возвращаемый объект должен продолжать существовать после завершения вызова:

```VeroScript
int counter = 1;

int& counter_ref()
{
	return counter;
}

int main()
{
	counter_ref() += 4;
	int& alias = counter_ref();
	alias += 1;
	print(counter);
	return 0;
}
```

Здесь возвращается глобальная переменная `counter`, поэтому вызывающий код может продолжать изменять её через результат. Не возвращайте ссылку на обычную локальную переменную: эта переменная выходит из области видимости при возврате из функции. Элементы контейнеров и члены объектов также можно возвращать по ссылке, пока их владелец остаётся действительным.

## Шаг 4: измените контейнер при итерации по ссылке

```VeroScript
int main()
{
	array<int> values = array<int>();
	values.push(1);
	values.push(2);

	for (int& value : values)
	{
		value += 10;
	}

	print(values[0]);
	print(values[1]);
	return 0;
}
```

`for (int& value : values)` делает `value` псевдонимом каждого элемента массива, поэтому присваивания в цикле записываются обратно в массив. Без `&` переменная цикла получает значение, и её изменения не сохраняются. Передача элемента по индексу использует ту же явную форму, например `add_one(&values[0])`.

## Шаг 5: захватите внешнее состояние в лямбде

```VeroScript
function() -> int make_counter()
{
	int running = 40;
	return [&]() -> int
	{
		running++;
		return running;
	};
}

int main()
{
	function() -> int next = make_counter();
	print(next());
	print(next());
	return 0;
}
```

`[&]` захватывает используемые внешние локальные переменные по ссылке. VeroScript переносит захваченную локальную привязку в безопасное разделяемое хранилище, поэтому после возврата из `make_counter` замыкание `next` может безопасно обращаться к `running` и изменять его.

Если совместное изменение требуется только для одной переменной, пишите `[&running]`. Для смешанной политики используйте `[=, &running]`, чтобы остальные переменные захватывались по значению, а по ссылке — только `running`.

## Шаг 6: захватите получателя метода-члена

Захват получателя следует собственной семантике типа:

```VeroScript
class Counter
{
public:
	int value;

	function() -> int getter()
	{
		return function() -> int => value;
	}
};

struct Snapshot
{
	int value;

	function() -> int getter()
	{
		return function() -> int => value;
	}
};

int main()
{
	Counter counter = Counter();
	counter.value = 1;
	function() -> int live = counter.getter();
	counter.value = 2;

	Snapshot snapshot = Snapshot();
	snapshot.value = 3;
	function() -> int copied = snapshot.getter();
	snapshot.value = 4;

	print(live());
	print(copied());
	return 0;
}
```

Замыкание класса удерживает объект и выводит `2`; замыкание структуры хранит снимок значения и выводит `3`. Лямбда без захвата `[]` не может обращаться к `this`.

## Как выбрать подходящий вариант

- Используйте обычное значение или захват по значению, когда нужна независимая копия.
- Используйте записываемый ссылочный параметр, когда функция должна изменять значение, принадлежащее вызывающей стороне.
- Используйте ссылочную переменную в цикле по диапазону, когда цикл должен обновлять элементы контейнера на месте.
- Используйте захват по ссылке, когда возвращаемое замыкание должно продолжать разделять изменяемое внешнее состояние.
- Рассмотрите `const T&` для доступа только для чтения без копирования крупного объекта, убедившись, что целевой объект живёт достаточно долго.

## Упражнения

1. Напишите `swap_values(int& left, int& right)` и вызовите её как `swap_values(&a, &b)`.
2. Используйте цикл по диапазону со ссылкой по `array<int>`, чтобы умножить каждый элемент на `2`.
3. Добавьте захваченный по значению `step` в `make_counter` и реализуйте политику `[=, &running]`.
4. Попробуйте вернуть ссылку на обычную локальную переменную, прочитайте диагностику `--check` и измените код так, чтобы возвращалась глобальная переменная или действительный член.
5. Измените `Counter` так, чтобы его поле изменялось после создания замыкания, затем сравните с результатом для структуры.

Полные правила см. в [Ссылках и семантике ссылок](../../../../../VeroScript/Resources/Docs/User/ru-RU/language-basics/references.md) и [Лямбдах и функциональных значениях](../../../../../VeroScript/Resources/Docs/User/ru-RU/language-basics/lambdas.md). Исполняемые примеры: [`examples/ref_foreach.vs`](../../../../../VeroScript/Resources/Scripts/examples/ref_foreach.vs), [`examples/reference_returns.vs`](../../../../../VeroScript/Resources/Scripts/examples/reference_returns.vs) и [`examples/lambda.vs`](../../../../../VeroScript/Resources/Scripts/examples/lambda.vs).

Далее: [Модули, импорты и препроцессор](07-modules-and-preprocessor.md).

<!-- docs-navigation -->

---

[Учебные пособия](../index.md)

Язык: [en-US](../../en-US/language/06-references-and-captures.md) · [de-DE](../../de-DE/language/06-references-and-captures.md) · [es-ES](../../es-ES/language/06-references-and-captures.md) · [fr-FR](../../fr-FR/language/06-references-and-captures.md) · [it-IT](../../it-IT/language/06-references-and-captures.md) · [ja-JP](../../ja-JP/language/06-references-and-captures.md) · [ko-KR](../../ko-KR/language/06-references-and-captures.md) · [pt-BR](../../pt-BR/language/06-references-and-captures.md) · [ru-RU](06-references-and-captures.md) · [zh-CN](../../zh-CN/language/06-references-and-captures.md) · [zh-TW](../../zh-TW/language/06-references-and-captures.md)
