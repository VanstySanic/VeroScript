# Модуль ввода-вывода

Файл модуля: `io.vs`

Импортируйте его следующим образом:

```VeroScript
import "io.vs";
```

## Файлы и каталоги

| Функция | Описание |
| --- | --- |
| `std::io::read_file(string path)` | Считывает текстовый файл целиком. |
| `std::io::write_file(string path, string content)` | Перезаписывает текстовый файл. |
| `std::io::append_file(string path, string content)` | Дописывает текст в конец и создаёт файл, если он отсутствует. |
| `std::io::read_bytes(string path)` | Считывает файл целиком в собственный байтовый буфер. |
| `std::io::read_bytes(string path, int64 max_bytes)` | Считывает байты с явным ограничением максимума; превышение объёма вызывает ошибку. |
| `std::io::write_bytes(string path, region source)` | Перезаписывает файл байтами из буфера или представления. |
| `std::io::append_bytes(string path, region source)` | Дописывает в файл байты из буфера или представления. |
| `std::filesystem::exists(string path)` | Проверяет, существует ли путь. |
| `std::filesystem::delete_file(string path)` | Удаляет файл. |
| `std::filesystem::is_file(string path)` | Проверяет, указывает ли путь на обычный файл. |
| `std::filesystem::is_directory(string path)` | Проверяет, указывает ли путь на каталог. |
| `std::filesystem::remove_dir(string path)` | Удаляет один пустой каталог. |
| `std::filesystem::list_dir(string path)` | Возвращает массив имён элементов каталога. |
| `std::filesystem::mkdir(string path)` | Создаёт каталог и его родительские каталоги. |
| `std::filesystem::cwd()` | Возвращает текущий рабочий каталог. |
| `std::filesystem::chdir(string path)` | Изменяет текущий рабочий каталог. |

Доступная область файловой системы зависит от разрешений хоста и текущего рабочего каталога. Ошибка чтения, записи, удаления, создания или смены каталога сообщается во время выполнения.
`std::filesystem::exists` возвращает `false` только если путь отсутствует; ошибки проверки сообщаются как ошибки. `std::filesystem::delete_file` принимает файлы и символические ссылки, но отклоняет фактические каталоги. `std::filesystem::chdir` изменяет рабочий каталог процесса хоста, влияя на другие сессии и код хоста. Для этой операции требуются разрешения как на запись в среду, так и на смену рабочего каталога процесса. Нативные хосты C++ задают `FScriptCapabilities::bAllowProcessDirectoryChange`; хосты C, C# и Python предоставляют `PROCESS_DIRECTORY_CHANGE` через маску возможностей скрипта.

`std::filesystem::is_file` и `std::filesystem::is_directory` переходят по символическим ссылкам, возвращают `false` для отсутствующих путей и требуют разрешения на чтение файлов. Прочие ошибки проверки сообщаются как ошибки. `std::filesystem::remove_dir` требует разрешения на удаление файлов, возвращает `false` для отсутствующего пути и отклоняет файлы, непустые каталоги и символические ссылки на каталоги. Она не удаляет содержимое рекурсивно.

## Стандартный ввод

| Функция | Описание |
| --- | --- |
| `std::io::read_line()` | Считывает одну строку без завершающего перевода строки; возвращает пустую строку при EOF. |
| `std::io::try_read_line()` | Возвращает пустой `optional` только при обычном EOF. |
| `std::io::try_read_token()` | Возвращает следующий токен или пустой `optional` при обычном EOF. |
| `std::io::pause()` | Ожидает одну строку ввода; при EOF в неинтерактивном хосте возвращается немедленно. |
| `std::io::read_token()` | Считывает следующий токен, разделённый пробелами. |
| `std::io::read_string()` | Считывает строковый токен. |
| `std::io::read_int()` | Считывает целочисленный токен. |
| `std::io::read_double()` | Считывает токен с плавающей запятой. |
| `std::io::read_bool()` | Считывает логический токен. |

Функции ввода токенов считывают значения, разделённые пробелами. Используйте `std::io::read_line`, когда важна вся строка целиком, и типизированную функцию `read_*`, когда значения нужно считывать по отдельности.


- [Основы стандартной библиотеки](foundation.md)

`region` обозначает перегрузки для `buffer`, `view` и `readonly_view`. Чтение файлов отклоняет каталоги, включая пустые каталоги. Лимиты байтового ввода-вывода, поведение при явном нуле и контракты EOF описаны в [справочнике основ стандартной библиотеки](foundation.md#io-contract).

<!-- docs-navigation -->

---

[Документация пользователя](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/ru-RU/index.md)

Язык: [en-US](../../en-US/standard-library/io.md) · [de-DE](../../de-DE/standard-library/io.md) · [es-ES](../../es-ES/standard-library/io.md) · [fr-FR](../../fr-FR/standard-library/io.md) · [it-IT](../../it-IT/standard-library/io.md) · [ja-JP](../../ja-JP/standard-library/io.md) · [ko-KR](../../ko-KR/standard-library/io.md) · [pt-BR](../../pt-BR/standard-library/io.md) · [ru-RU](io.md) · [zh-CN](../../zh-CN/standard-library/io.md) · [zh-TW](../../zh-TW/standard-library/io.md)
