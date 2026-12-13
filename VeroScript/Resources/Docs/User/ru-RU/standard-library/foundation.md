# Основы стандартной библиотеки

<a id="foundation-imports"></a>

Импортируйте `core.vs` или отдельные модули для строк, ввода-вывода, путей, числовых агрегатов и многопоточности. `std::io::read_*` требует `io.vs`; функции среды, часов и консоли по-прежнему предоставляются средой выполнения. Квалифицированные имена не заменяют импорт.

Разбор (`parse`/`try_parse`) принимает примитивные целые числа фиксированной разрядности, `float`, `double` и `bool`, включая псевдонимы. Внешние пробельные символы ASCII обрезаются, и строка должна совпадать целиком. Допускается только один знак; беззнаковые значения отклоняют минус, включая `-0`. Явное основание системы счисления (только для целых чисел, `2..36`) не удаляет префиксы. Десятичные числа с плавающей запятой отклоняют `NaN`, `Infinity`, шестнадцатеричный текст и значения вне диапазона. `bool` принимает только `true`/`false`. При обычной ошибке разбора `try_parse` возвращает `false`, не изменяя выходной параметр. Недопустимые аргументы, превышение лимитов и отмена являются ошибками.

Позиции в строках остаются байтовыми смещениями UTF-8. `replace` использует непересекающиеся совпадения; пустой шаблон возвращает исходную строку. `split` сохраняет пустые части. `trim` и преобразование регистра используют правила ASCII. Проверка UTF-8 отклоняет некорректные кодировки; `encode`/`decode` сохраняют NUL, BOM и переводы строк и не выполняют замену символов. `region` ниже обозначает фактическую перегрузку для `buffer`, `view` или `readonly_view`.

<a id="io-contract"></a>

Только обычный конец файла (EOF) даёт пустой `optional`. Пустая строка возвращает заполненный `optional` с пустой строкой; незавершённая последняя строка также возвращается. LF и один завершающий CR удаляются. `MaxTextBytes` учитывает оставшееся содержимое строки; внутренний CR при этом учитывается. Чтение токенов оставляет завершающий разделитель в потоке. Устаревшая функция `read_line` возвращает пустую строку при EOF; строгие функции чтения токенов сообщают об EOF как об ошибке. `read_bytes` с явным максимумом отклоняет переполнение вместо усечения; ноль допускает только пустой файл. Байтовый ввод-вывод использует проверяемые аренды памяти (memory leases). Запись в файл могла уже изменить файл к моменту возникновения ошибки; сброс буфера (`flush`) не гарантирует долговечность записи на диск.

Запросы путей выполняются лексически и не обращаются к файловой системе. `native` использует синтаксис хоста; `posix`/`windows` выбирают переносимый явный синтаксис. `C:a` и `/a` не являются абсолютными путями Windows; полные UNC-пути являются абсолютными. Вывод для Windows использует `/`. NUL, неполные UNC-пути и префиксы устройств/буквальных путей отклоняются. Нормализация не доказывает нахождение внутри песочницы. `sum_as` преобразует каждый элемент к `R` перед проверяемым сложением. `sum_as` отклоняет пустые массивы; `accumulate_as` возвращает начальное значение. `R` должен быть явным примитивным числовым типом, отличным от `bool`. `clamp` выводит один общий тип, отклоняет смешанные неявные типы, перевёрнутые или NaN-границы и сохраняет входной NaN.

Фабрики синхронизации создают закрытые роли каналов. Обобщённые операции отправки, приёма и изменения ёмкости отклоняют их; закрытие и запросы только для чтения остаются доступными. Мьютексы нерекурсивны и принадлежат логическому исполнителю; разблокировка чужим исполнителем вызывает ошибку, повторная попытка захвата с `try`/`timed` тем же владельцем возвращает `false`, а выход владельца закрывает удерживаемые блокировки. Семафоры хранят счётчик разрешений и отклоняют избыточное освобождение. Операции `synchronized` (`load`/`store`/`exchange`/`fetch_add`) используют подготовленные снимки и фиксацию; ошибка арифметики не опустошает ячейку. Эти операции не обещают аппаратного отсутствия блокировок.

Псевдонимы задач разделяют состояние Core. `await` потребляет ровно один результат после завершения рабочей задачи; сбой рабочей задачи либо отсутствие или лишние результаты являются ошибкой, а не бесконечным ожиданием приёма. `await_for` возвращает пустой `optional` только по истечении тайм-аута и оставляет задачу активной. Ошибка подготовки или превышение лимита до потребления сохраняют результат. Группа предварительно проверяет `null`, недопустимые и дублирующиеся возможности. Ранее потреблённые задачи остаются потреблёнными после частичного сбоя; `size` сообщает оставшийся диапазон, а завершившийся ошибкой элемент удаляется из этого диапазона. `when_all` оставляет входной массив без изменений, потребляя состояние задач. `cancel_all` запрашивает отмену всех задач перед очисткой; рабочие задачи остаются во владении до фактического выхода. Отмена не может принудительно остановить заблокированный вызов хоста.

Лимиты хоста применяются к каждой операции: `MaxTextBytes`, `MaxReadBytes` и `MaxSplitParts` имеют тип `uint64`; ноль не добавляет ограничений. Ограничения платформы и VM по-прежнему действуют. Рабочие задачи наследуют эту конфигурацию. Порционная нативная работа использует текущий бюджет выполнения и механизм отмены. `reverse`/`rotate`/`shuffle` сохраняют мультимножество элементов при прерывании; пути с наблюдателями подготавливают приватную перестановку и публикуют её один раз без вызова `clone`. `shuffle` отклоняет массив, используемый как собственный генератор случайных чисел, и не откатывает потраченные случайные числа. Автономный AOT явно отклоняет операции, требующие этих сервисов Core, до генерации вывода; неиспользуемые импорты стандартной библиотеки остаются разрешёнными.

См. [Модуль string — поля `format`](string.md#integer-formatting).

`setenv(name, "")` сохраняет существующее пустое значение. Для удаления используйте `unsetenv`; удаление отсутствующей переменной завершается успешно. `try_getenv` отличает отсутствующую переменную от пустой. Имена должны быть непустыми, без `=` и NUL; значения не должны содержать NUL. Имена переменных среды в Windows сохраняют платформенную регистронезависимость; в POSIX сохраняется чувствительность к регистру.

## API

```text
// string.vs
T std::strings::parse<T>(string text);
T std::strings::parse<T>(string text, int base);
bool std::strings::try_parse<T>(string text, T& output);
bool std::strings::try_parse<T>(string text, T& output, int base);
std::memory::buffer std::strings::encode_utf8(string text);
string std::strings::decode_utf8(region bytes);
bool std::strings::is_valid_utf8(string text);
bool std::strings::is_valid_utf8(region bytes);
// io.vs
optional<string> std::io::try_read_line();
optional<string> std::io::try_read_token();
std::memory::buffer std::io::read_bytes(string path);
std::memory::buffer std::io::read_bytes(string path, int64 max_bytes);
void std::io::write_bytes(string path, region source);
void std::io::append_bytes(string path, region source);
// path.vs: each query has both one- and two-argument overloads
bool std::filesystem::is_absolute(string path);
bool std::filesystem::is_absolute(string path, std::filesystem::path_style style);
string std::filesystem::root_path(string path);
string std::filesystem::root_path(string path, std::filesystem::path_style style);
string std::filesystem::lexically_normal(string path);
string std::filesystem::lexically_normal(string path, std::filesystem::path_style style);
// path_style: native, posix, windows
// numeric.vs / math.vs: R explicit, T inferred
R std::numeric::accumulate_as<R, T>(array<T> values, R initial);
R std::numeric::sum_as<R, T>(array<T> values);
T std::clamp<T>(T value, T low, T high);
// runtime-provided
optional<string> std::environment::try_getenv(string name);
void std::environment::unsetenv(string name);
```

## SDK

```text
C++: FEngineConfig.StandardLibraryLimits;
     VeroScriptSession::SetStandardLibraryLimits(FStandardLibraryLimits);
     VeroScriptVm::SetStandardLibraryLimits(FStandardLibraryLimits);
C:   vs_interop_session_set_stdlib_limits(session, &limits);
     vs_interop_stdlib_limits { struct_size, reserved=0, max_text_bytes,
                                max_read_bytes, max_split_parts };
C#:  VeroScriptSession.SetStandardLibraryLimits(VeroScriptStandardLibraryLimits);
Python: Session.set_stdlib_limits(max_text_bytes=0, max_read_bytes=0, max_split_parts=0);
WebAssembly: runtime.setStandardLibraryLimits(maxTextBytes, maxReadBytes, maxSplitParts);
```

См. [Модуль многопоточности — Запросы отмены задач](concurrent.md#concurrency-aot-boundary).

<!-- docs-navigation -->

---

[Документация пользователя](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/ru-RU/index.md)

Язык: [en-US](../../en-US/standard-library/foundation.md) · [de-DE](../../de-DE/standard-library/foundation.md) · [es-ES](../../es-ES/standard-library/foundation.md) · [fr-FR](../../fr-FR/standard-library/foundation.md) · [it-IT](../../it-IT/standard-library/foundation.md) · [ja-JP](../../ja-JP/standard-library/foundation.md) · [ko-KR](../../ko-KR/standard-library/foundation.md) · [pt-BR](../../pt-BR/standard-library/foundation.md) · [ru-RU](foundation.md) · [zh-CN](../../zh-CN/standard-library/foundation.md) · [zh-TW](../../zh-TW/standard-library/foundation.md)
