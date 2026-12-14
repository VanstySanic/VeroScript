# Стандартное пространство имён `std`

VeroScript предоставляет зарезервированное языком пространство имён `std` для встроенных контейнеров, служебных типов-значений, типов рефлексии и публичных функций среды выполнения. В новом коде рекомендуется использовать квалифицированное написание `std::`. Модульные утилиты используют дочерние пространства имён по областям ответственности; устаревшие плоские формы вроде `std::contains` и `std::read_file` псевдонимами не являются.

## Правила разрешения

Используйте `std::name` или корневую квалификацию `::std::name` (запись `std.name` является ошибкой компиляции). Явные `std::` и `::std::` разрешаются непосредственно в стандартное объявление языка или стандартной библиотеки и изолированы от пользовательских типов или функций с тем же коротким именем: например, объявление пользовательского `class pair<K, V>` или `class handle<T>` не перехватывает `std::pair<K, V>`, `std::handle<T>` или `std::shared<T>`. Если ни одно пользовательское объявление не затеняет короткое имя, неквалифицированное `pair<K, V>` и `std::pair<K, V>` обозначают один и тот же стандартный тип. Псевдонимы не создают второй ABI контейнеров и не добавляют диспетчеризацию во время выполнения. Функции форматирования являются публичными точками входа компилятора; остальные функции исходной стандартной библиотеки по-прежнему подчиняются обычным правилам импорта.

```VeroScript
import "math.vs";

int main()
{
	std::array<int> values = {2, 3, 5};
	std::optional<int> selected = std::optional<int>(values[0]);

	std::print("selected={}, root={}", selected.get(), std::sqrt(81.0));
	return 0;
}
```

Базовые типы языка и прямые функции среды выполнения сохраняют свои канонические неквалифицированные имена: `array<int>` и `std::array<int>`, либо `print(...)` и `std::print(...)`, ссылаются на одну и ту же возможность языка. API, принадлежащие модулям, намеренно доступны только через пространства имён; используйте имена вроде `std::algorithm::sort` и `std::strings::contains` после импорта соответствующего модуля. Это не слой совместимости для старых имён `std`; удалённые плоские написания `std` не разрешаются.

Пространство имён `std` зарезервировано. Скрипт не может добавлять объявления в `std` или в одно из его дочерних пространств имён. Псевдонимы пространств имён также не меняют видимость модулей: псевдоним функции из исходной стандартной библиотеки по-прежнему требует импорта предоставляющего её модуля.

## Псевдонимы типов

В следующей таблице перечислены публичные псевдонимы типов. Справа указана существующая идентичность типа языка или рефлексии.

| Написание с `std::` | Каноническое имя |
| --- | --- |
| `string`, `wstring` | `string`, `wstring` |
| `array`, `map`, `multimap` | Одноимённые контейнеры |
| `ordered_map`, `ordered_multimap` | Одноимённые упорядоченные ассоциативные контейнеры |
| `set`, `multiset`, `ordered_multiset` | Одноимённые множества |
| `queue`, `priority_queue`, `stack`, `deque` | Одноимённые последовательные контейнеры |
| `channel`, `task`, `concurrent::task_group`, `concurrent::mutex`, `concurrent::counting_semaphore` | Типы каналов, параллельных задач, мьютексов и семафоров |
| `pair` | `pair` |
| `optional`, `weak` | Одноимённые типы `optional` и `weak` |
| `shared`, `handle` | `handle` |
| `delegate`, `multicast_delegate` | `delegate`, `multicast_delegate` |
| `type`, `field_info`, `method_info` | Информационные типы рефлексии |
| `module_info`, `function_info`, `global_info` | Информационные типы модулей, функций и глобальных переменных |
| `enum_member_info` | Информационный тип элемента перечисления |
| `Equatable<T>`, `Hashable<K>` | Стандартные концепты для сравнимости через `==` и пригодности в качестве ключа контейнера |

Псевдонимы меняют только написание в исходном коде. Аргументы обобщений по-прежнему проверяются по исходным правилам типов, поэтому `std::map<string, int>` остаётся словарём с двумя параметрами.

## Написание преобразований типов

Встроенные преобразования типов остаются глобальными: используйте `cast<T>`, `try_cast<T>`, `const_cast<T>` и приведение в скобках `(T)expression` без префикса `std::`. Формы вроде `std::cast<T>` и `std::try_cast<T>` не являются документированными псевдонимами. Подробнее об их поведении и правилах ошибок см. в разделе [Преобразования типов](../language-reference/type-conversions.md).

```VeroScript
const int published = 41;
double precise = cast<double>(published);
optional<int> narrowed = try_cast<int>(precise);
```

## Псевдонимы функций

### Прямые функции среды выполнения

Эти имена ссылаются на встроенные функции или функции, предоставляемые непосредственно средой выполнения:

| Категория | Функции |
| --- | --- |
| Вывод и форматирование | `print`, `eprint`, `printf`, `format`, `formatf`, `assert`, `std::console::{write, error, flush, clear, is_interactive}` |
| Длина и преобразования | `len`, `to_string`, `to_wstring`, `to_int`, `to_unsigned`, `to_int64`, `to_uint64`, `to_double`, `to_float` |
| Числовые | `abs`, `min`, `max` |
| Протокол ключей контейнеров | `std::hash(k)`, `std::key_equal(a, b)` |
| Утилиты среды выполнения | `range`, `exit` |

Функции времени, консоли, потоков и окружения используют имена по областям ответственности: `std::chrono::now`, `std::chrono::steady_now`, `std::this_thread::sleep`, `std::environment::getenv` и `std::environment::setenv`. Соответствующие плоские псевдонимы в `std` не сохраняются:

```VeroScript
int main()
{
	std::print("elapsed={}", std::chrono::now() > 0.0);
	string mode = std::environment::getenv("MODE");
	std::this_thread::sleep(1);
	return 0;
}
```

### Модульные функции

Следующие имена представляют собой написания в стандартном пространстве имён для экспортированных функций стандартной библиотеки. Они по-прежнему подчиняются обычным правилам `import`:

| Модуль | Функции |
| --- | --- |
| `io.vs` | `std::io::{read_file, write_file, append_file, read_line, pause, read_token, read_string, read_int, read_double, read_bool}` |
| `io.vs` | `std::filesystem::{delete_file, exists, is_file, is_directory, remove_dir, list_dir, mkdir, cwd, chdir}` |
| `string.vs` | `std::strings::{substring, find, last_find, char_code, contains, starts_with, ends_with, trim_left, trim_right, trim, split, join, to_lower, to_upper, replace, repeat, remove_prefix, remove_suffix}` |
| `path.vs` | `std::filesystem::{basename, dirname, join_path, extension, change_extension}` |
| `concurrent.vs` | `std::concurrent::{channel_send, channel_recv, channel_close, send, recv, close, make_channel, try_send, send_for, try_recv, recv_for, is_closed, pending, capacity, spawn, spawn_task, join_task, cancel_task, cancel_requested, when_all, cancel_all, make_mutex, mutex_lock, mutex_try_lock, mutex_lock_for, mutex_unlock, make_semaphore, semaphore_acquire, semaphore_try_acquire, semaphore_acquire_for, semaphore_release, make_synchronized, synchronized_load, synchronized_store, synchronized_exchange, synchronized_fetch_add}` |
| `math.vs` | Плоские числовые имена: `std::{sqrt, sin, cos, tan, floor, ceil, round, trunc, pow, exp, log, log2, asin, acos, atan2, isfinite, isnan, pi, e, clamp, clamp_int}` |
| `algorithm.vs` | `std::algorithm::{sort, reverse, find_index, count, lower_bound, binary_search, fill, copy, contains, equal, is_sorted, min_index, max_index, rotate, shuffle}` |
| `numeric.vs` | `std::numeric::{accumulate, sum, average}` |
| `random.vs` | `std::random::{make_engine, seed, next_uint, next_bounded_uint, next_int, next_double, next_double_range, next_bool}` |
| `traits.vs` | Запросы и преобразования типов времени компиляции в `std::traits::*` (см. [Характеристики типов времени компиляции](../standard-library/traits.md)); независим от `std::i18n` |

Например, в приведённом выше примере функция `std::sqrt` доступна потому, что импортирован модуль `math.vs`. Одно лишь написание `std::sqrt` не загружает модуль стандартной библиотеки; функции `std::format` и `std::formatf` являются точками входа форматирования, предоставляемыми компилятором, и не требуют `string.vs` для разрешения.

## Унифицированные вызовы расширений

Видимую свободную функцию можно вызывать, передавая её первый аргумент в роли получателя:

```VeroScript
int grow(Counter& self, int amount)
{
	/* ... */
}

counter.grow(2); // grow(counter, 2)
```

Настоящие скриптовые, виртуальные, хостовые и встроенные члены всегда имеют приоритет. Только если ни один настоящий член не подошёл, компилятор пробует эквивалентный вызов свободной функции. Вывод типов обобщений, разрешение перегрузок, импорты, видимость пакетов, значения по умолчанию, преобразования и правила `T&`/`const T&` совпадают с обычными вызовами. Ссылочный получатель привязывается неявно; если существуют обе формы, совместимая перегрузка со ссылочным получателем предпочитается копированию получателя. Это преобразование выполняется исключительно на этапе компиляции.

Модуль `concurrent.vs` использует этот механизм для каналов:

```VeroScript
import "concurrent.vs";

channel<int> messages = channel<int>();
messages.send(42);
int value = messages.recv();
messages.close();
```

## Границы

- Скрипт не может объявить `namespace std` или зарегистрировать пользовательский тип или функцию внутри дерева имён `std`.
- Псевдонимы `std::` не являются импортами модулей; модули по-прежнему управляются правилами `import`, `export` и видимости пакетов.
- Не полагайтесь на имена, начинающиеся с `__`. Стабильным публичным интерфейсом являются документированные написания `std::` и страницы стандартной библиотеки.

Полная таблица псевдонимов поддерживается реестром стандартной библиотеки среды выполнения. Правила обычных пространств имён см. в разделе [Пространства имён](namespaces.md), а сигнатуры модулей — в [Справочнике стандартной библиотеки](../standard-library/index.md).

<!-- docs-navigation -->

---

[Документация пользователя](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/ru-RU/index.md)

Язык: [en-US](../../en-US/language-basics/standard-namespace.md) · [de-DE](../../de-DE/language-basics/standard-namespace.md) · [es-ES](../../es-ES/language-basics/standard-namespace.md) · [fr-FR](../../fr-FR/language-basics/standard-namespace.md) · [it-IT](../../it-IT/language-basics/standard-namespace.md) · [ja-JP](../../ja-JP/language-basics/standard-namespace.md) · [ko-KR](../../ko-KR/language-basics/standard-namespace.md) · [pt-BR](../../pt-BR/language-basics/standard-namespace.md) · [ru-RU](standard-namespace.md) · [zh-CN](../../zh-CN/language-basics/standard-namespace.md) · [zh-TW](../../zh-TW/language-basics/standard-namespace.md)
