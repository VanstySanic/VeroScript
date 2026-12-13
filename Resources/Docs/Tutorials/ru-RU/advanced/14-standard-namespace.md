# 14: Использование стандартного пространства имён `std`

В этом пособии небольшой скрипт с неквалифицированными объявлениями модулей переводится на рекомендуемое публичное написание `std`. `std::` — это псевдоним уровня исходного кода для стандартных имён; он не создаёт второй тип контейнера и не изменяет поведение во время выполнения.

## Шаг 1: подготовьте скрипт оценок

Создайте `scores.vs`:

```VeroScript
import "math.vs";
import "string.vs";

int main()
{
	array<int> scores = {81, 92, 88};
	optional<int> selected = optional<int>(scores[1]);
	double root = std::sqrt(81.0);

	print(format("selected={}, root={}", selected.get(), root));
	return 0;
}
```

Сначала проверьте и запустите его:

```powershell
veroscript --check scores.vs
veroscript scores.vs
```

Первая версия уже квалифицирует математическую функцию, принадлежащую модулю. Функции стандартной библиотеки, принадлежащие модулям, доступны только через своё публичное пространство имён `std`; глобальной остаётся лишь небольшая базовая поверхность встроенных функций.

## Шаг 2: перейдите на `std::`

Измените только квалификацию имён, не меняя алгоритм:

```VeroScript
import "math.vs";
import "string.vs";

int main()
{
	std::array<int> scores = {81, 92, 88};
	std::optional<int> selected = std::optional<int>(scores[1]);
	double root = std::sqrt(81.0);

	std::print(std::format("selected={}, root={}", selected.get(), root));
	std::print(std::strings::contains("scores", "core"));
	return 0;
}
```

Снова выполните те же команды проверки и запуска. `std::array<int>` и `array<int>` обозначают один и тот же тип языка, а `std::print` и `print` — одну и ту же функцию среды выполнения. `std::` разрешается на этапе компиляции и не добавляет накладных расходов во время выполнения.

Точки входа модулей математики, ввода-вывода, файловой системы, строк, путей, конкурентности, времени, потоков, окружения и типизированного ввода доступны только через пространства имён. Их неквалифицированные написания стандартной библиотеки, а также плоские имена совместимости вроде `std::now`, не предоставляются. Пользовательский код по-прежнему может определить несвязанную функцию с тем же неквалифицированным именем.

## Шаг 3: поймите границы импорта

Псевдоним стандартного пространства имён не является импортом модуля. Исходные функции стандартной библиотеки по-прежнему требуют импорта предоставляющего их модуля:

- `math.vs` предоставляет `sqrt`, `sin`, `cos`, `tan`, `floor`, `ceil`, `round`, `trunc`, `pow`, `exp`, `log`, `log2`, `asin`, `acos`, `atan2`, `isfinite`, `isnan`, `pi`, `e`, `clamp` и `clamp_int`.
- `string.vs` предоставляет строковые запросы через `std::strings`, включая `last_find`, `repeat`, `remove_prefix` и `remove_suffix`.
- `io.vs` предоставляет потоковые операции через `std::io` и операции файловой системы через `std::filesystem`.
- `path.vs` добавляет операции с путями в `std::filesystem`; `concurrent.vs` использует `std::concurrent`.

Функции консоли среды выполнения не требуют импорта модуля. Используйте `std::console::write` и `std::console::error` для вывода без перевода строки, `std::console::flush()` для сброса буфера вывода и `std::console::is_interactive()` для определения интерактивного терминала.

Например, удаление `import "math.vs";` не заставит `std::sqrt` автоматически загрузить математический модуль. Сначала импортируйте модуль, затем используйте квалифицированное имя, чтобы зависимость оставалась явной.

## Шаг 4: переведите контейнеры и типы значений

Стандартное пространство имён также охватывает карты, множества, очереди, каналы, задачи и типы информации отражения:

```VeroScript
int main()
{
	std::map<string, int> totals = {"math": 2, "io": 1};

	std::print("math={}, io={}", totals["math"], totals["io"]);
	return 0;
}
```

Используйте сгруппированное написание `std` последовательно. Модули стандартной библиотеки экспортируют зарезервированные символы реализации, а слой пространств имён отображает публичные имена на эти символы без диспетчеризации во время выполнения.

## Шаг 5: сохраняйте защиту значений и преобразования явными

Текущий пример также сочетает привязки `const` с глобальными встроенными преобразованиями. `std::` применяется не ко всем встроенным операциям: оставляйте `cast<T>`, `try_cast<T>` и `const_cast<T>` неквалифицированными.

```VeroScript
const int published_score = selected.get();
double exact_score = cast<double>(scores[1]);
std::optional<int> narrowed = try_cast<int>(exact_score);

const std::array<int> explicitly_unlocked = {13};
// Use this deliberate const escape only when the underlying storage is known writable.
const_cast<std::array<int>>(explicitly_unlocked).push(published_score);
```

`cast<T>` требует выполнения преобразования, а `try_cast<T>` возвращает `optional<T>`, который вызывающий код может проверить. `const_cast<T>` не преобразует значение и не выполняет проверку типа во время выполнения; он лишь снимает `const`-доступ времени компиляции и потому требует осознанного контролируемого применения. Полные правила см. в [Преобразованиях типов](../../../../../VeroScript/Resources/Docs/User/ru-RU/language-reference/type-conversions.md).

## Имена с корневой квалификацией

Ведущий `::` начинает поиск в глобальной/корневой области видимости. Он обходит текущее пространство имён, локальные псевдонимы и резервный поиск `using namespace`:

```VeroScript
int GlobalValue = 3;

namespace Feature
{
	int GlobalValue = 9;

	int read_root_value()
	{
		return ::GlobalValue;
	}
}
```

Используйте `::Name`, когда обращение к корневому объявлению намеренно.

## Упражнения

1. Не заменяйте пример на `std::unordered_map`; сверьтесь с полной таблицей псевдонимов и объясните, какой поддерживаемый контейнер подходит вместо него.
2. Добавьте `std::set<int>` и используйте его для удаления повторяющихся оценок.
3. Импортируйте `string.vs` и вызовите `std::strings::contains` или `std::strings::starts_with`.

См. полную таблицу [стандартного пространства имён `std`](../../../../../VeroScript/Resources/Docs/User/ru-RU/language-basics/standard-namespace.md). Исполняемый пример: [`examples/standard_namespace.vs`](../../../../../VeroScript/Resources/Scripts/examples/standard_namespace.vs).

<!-- docs-navigation -->

---

[Учебные пособия](../index.md)

Язык: [en-US](../../en-US/advanced/14-standard-namespace.md) · [de-DE](../../de-DE/advanced/14-standard-namespace.md) · [es-ES](../../es-ES/advanced/14-standard-namespace.md) · [fr-FR](../../fr-FR/advanced/14-standard-namespace.md) · [it-IT](../../it-IT/advanced/14-standard-namespace.md) · [ja-JP](../../ja-JP/advanced/14-standard-namespace.md) · [ko-KR](../../ko-KR/advanced/14-standard-namespace.md) · [pt-BR](../../pt-BR/advanced/14-standard-namespace.md) · [ru-RU](14-standard-namespace.md) · [zh-CN](../../zh-CN/advanced/14-standard-namespace.md) · [zh-TW](../../zh-TW/advanced/14-standard-namespace.md)
