# 17: Необязательные значения, слабые ссылки и разделяемые дескрипторы структур

В этом пособии создаётся небольшой пример совместного использования состояния с помощью служебных типов, предоставляемых компилятором VeroScript. Вы узнаете, когда использовать `optional<T>`, `weak<T>`, `handle<T>` и `pair<T, U>`, и чем различаются их правила значений и владения.

`shared<T>` — рекомендуемое написание для `handle<T>`; оба имени обозначают один и тот же тип, включая использование внутри контейнеров, обобщённых функций и `weak<T>`. `std::shared<T>` и `std::handle<T>` имеют ту же идентичность. Явный вызов `shared<T>()` конструирует ненулевую обёртку; присваивание `nullptr` очищает дескриптор. Для полезной нагрузки структуры конструирование копирует значение в обёртку, а копирование разделяемого дескриптора сохраняет идентичность. `weak<shared<T>>` наблюдает за обёрткой; `lock()` возвращает сильный дескриптор на тот же объект или `nullptr` после истечения срока жизни. Проверяйте результат `lock()` перед обращением к `.value`. Написание `shared` является зарезервированным встроенным псевдонимом типа, а не синтаксическим ключевым словом. Как и в существующих правилах мягких обобщений, объявленный пользователем `handle<T>` с совпадающей арностью определяет тип, стоящий за обоими написаниями.

## Цель

К концу пособия вы сможете:

- представлять потенциально отсутствующий результат без сигнального значения;
- наблюдать за классом, не удерживая его в живых;
- разделять полезную нагрузку структуры через дескриптор класса;
- отличать снимки записей карты от записываемых представлений записей.

Полный справочник: [Служебные типы значений](../../../../../VeroScript/Resources/Docs/User/ru-RU/language-basics/value-utility-types.md). Проверяйте каждый пример с помощью `--check` перед запуском.

## Шаг 1: представьте необязательный результат

Используйте `optional<T>()` для пустого результата и `optional<T>(value)` для результата со значением. Проверяйте `has_value()` перед вызовом `get()`:

```VeroScript
optional<int> find_score(bool available)
{
	if (available)
	{
		return optional<int>(95);
	}
	return optional<int>();
}

int main()
{
	optional<int> missing = find_score(false);
	print(missing.value_or(0));

	optional<int> found = find_score(true);
	if (found.has_value())
	{
		print(found.get());
	}

	return 0;
}
```

`value_or` удобен, когда достаточно значения по умолчанию. `get()` удобен после явной проверки состояния; вызов на пустом `optional` завершается ошибкой через `assert`. `try_cast<T>` использует ту же модель результата для преобразований, способных завершиться неудачей.

## Шаг 2: наблюдайте за классом без владения им

Переменная класса — это сильный дескриптор. Значение `weak<T>` наблюдает за этим объектом, но не удерживает его от уничтожения:

```VeroScript
class Session
{
public:
	int id = 0;
};

int main()
{
	Session owner = Session();
	owner.id = 42;

	weak<Session> watcher = weak<Session>(owner);
	if (!watcher.expired())
	{
		Session locked = watcher.lock();
		print(locked.id);
	}

	owner = nullptr;
	print(watcher.expired());
	return 0;
}
```

`lock()` возвращает сильный дескриптор, если объект ещё жив, и нулевой дескриптор в противном случае. Всегда проверяйте `expired()` или результат `lock()` перед обращением к членам. Копирование слабого значения создаёт ещё одно наблюдение; сброс одной копии не сбрасывает другую.

## Шаг 3: разделите полезную нагрузку структуры

Присваивание структуры обычно копирует значение. Когда несколько частей программы должны изменять одну общую полезную нагрузку структуры, поместите её в `handle<T>`:

```VeroScript
struct Point
{
	int x = 0;
	int y = 0;
};

void move_right(handle<Point> point)
{
	point.value.x += 1;
}

int main()
{
	shared<Point> first = shared<Point>(Point());
	handle<Point> second = first;

	first.value.x = 10;
	move_right(second);
	print(first.value.x);
	print(second.value.x);

	return 0;
}
```

Присваивание одного `handle<T>` другому копирует дескриптор класса, поэтому обе переменные видят одно и то же `value`. Напротив, `handle<T>(source)` копирует полезную нагрузку в новый разделяемый объект. Присваивание `nullptr` очищает дескриптор. Полный пример: [examples/handle_struct.vs](../../../../../VeroScript/Resources/Scripts/examples/handle_struct.vs).

## Шаг 4: выберите представление `pair`

API карт используют `pair<K, V>`. Результат `entries()` представляет собой массив снимков значений, поэтому изменение снимка не меняет карту. Прямая итерация по карте с `pair<K, V>&` даёт записываемое представление записи:

```VeroScript
int main()
{
	ordered_map<string, int> scores = ordered_map<string, int>();
	scores["alice"] = 95;
	scores["bob"] = 88;

	for (pair<string, int> snapshot : scores.entries())
	{
		print("{} -> {}", snapshot.first, snapshot.second);
	}

	for (pair<string, int>& entry : scores)
	{
		entry.second += 1;
	}

	for (auto& [key, value] : scores)
	{
		print("{} -> {}", key, value);
	}

	return 0;
}
```

Используйте `m.entries()`, когда нужна коллекция независимых значений записей. Используйте прямую итерацию по карте, когда нужно изменять запись напрямую. Полный пример: [examples/pair_map.vs](../../../../../VeroScript/Resources/Scripts/examples/pair_map.vs).

## Упражнения

1. Измените `find_score`, чтобы она возвращала `optional<string>` вместо целого числа.
2. Добавьте второго наблюдателя `weak<Session>` и убедитесь, что сброс одного наблюдателя не сбрасывает другого.
3. Добавьте функцию сдвига по `y` в пример с `handle<Point>` и вызовите её через второй дескриптор.
4. Добавьте `map<string, Point>` и обновите вложенное поле через `pair<string, Point>&`.

## Что нужно запомнить

- `optional<T>` представляет пустое или присутствующее значение и является типом значения.
- `weak<T>` наблюдает за классом, не продлевая его время жизни.
- `handle<T>` разделяет объект класса, чьё открытое поле `value` содержит полезную нагрузку.
- `pair<K, V>` из `entries()` — снимок значения; ссылка на пару при прямой итерации по карте записывает изменения обратно.

Далее: [Использование стандартного пространства имён std](14-standard-namespace.md).

<!-- docs-navigation -->

---

[Учебные пособия](../index.md)

Язык: [en-US](../../en-US/advanced/17-value-utility-types.md) · [de-DE](../../de-DE/advanced/17-value-utility-types.md) · [es-ES](../../es-ES/advanced/17-value-utility-types.md) · [fr-FR](../../fr-FR/advanced/17-value-utility-types.md) · [it-IT](../../it-IT/advanced/17-value-utility-types.md) · [ja-JP](../../ja-JP/advanced/17-value-utility-types.md) · [ko-KR](../../ko-KR/advanced/17-value-utility-types.md) · [pt-BR](../../pt-BR/advanced/17-value-utility-types.md) · [ru-RU](17-value-utility-types.md) · [zh-CN](../../zh-CN/advanced/17-value-utility-types.md) · [zh-TW](../../zh-TW/advanced/17-value-utility-types.md)
