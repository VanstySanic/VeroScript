# Пакеты и распространение

VeroScript использует отдельные форматы пакетов для запускаемых приложений и библиотек, импортируемых другими скриптами:

| Формат | Назначение |
| --- | --- |
| `.vsapp` | Запускаемый пакет приложения. |
| `.vslib` | Двоичный пакет библиотеки, импортируемый другими скриптами. |
| `.vsbc` | Файл кеша байт-кода, не является пакетом распространения. |
| `.vspkg` / `.zip` | Установочный ZIP-дистрибутив с корневым файлом `veroscript-package.json`; оба расширения нечувствительны к регистру. |

## Сборка пакета приложения

Используйте `--emit-package` для выбора выходного файла:

```powershell
veroscript --emit-package DemoApp.vsapp main.vs
```

Пакет приложения обычно содержит свой входной модуль и его модульные зависимости. Запустите его командой:

```powershell
veroscript DemoApp.vsapp
```

## Сборка пакета библиотеки

Исходный код библиотеки должен явно экспортировать свой публичный API и обычно не предоставляет точку входа приложения:

```powershell
veroscript --emit-package DemoLibrary.vslib package_library.vs
```

Другие скрипты импортируют библиотеку с помощью обычного синтаксиса `import`:

```VeroScript
import "DemoLibrary.vslib";
```

Объявления без `export` остаются приватными для модуля и не входят в API пакета.

## Параметры пакетов

| Параметр | Назначение |
| --- | --- |
| `--package-file <file>` | Добавляет исходный модуль в пакет; можно указывать многократно. |
| `--package-version <N>` | Задаёт версию пакета. |
| `--strip-package-debug` | Удаляет сведения об исходных файлах и отладочные таблицы строк. |
| `package inspect <package>` | Инспектирует пакет `.vsapp` или `.vslib`. |

```powershell
veroscript package inspect DemoLibrary.vslib
```

## Исходные и двоичные пакеты

Во время разработки импортируйте исходные модули `.vs` напрямую, а для распространения компилируйте библиотеки в `.vslib`. Обе формы используют одинаковые правила видимости модулей, однако двоичный пакет должен оставаться совместимым со средой выполнения и привязками, которые его используют.

## Установка пакетов расширений

Необязательный менеджер пакетов по умолчанию выполняет установку в текущий каталог проекта. `--path` выбирает другой проект; `--root` выбирает проверенный Runtime/Core SDK этого CLI, а `--root --path` выбирает другой проверенный корень компонента. Относительные пути отсчитываются от каталога запуска команды. Пакеты Runtime используют `Packages`; пакеты проекта и SDK используют `.veroscript/packages`. Операции запуска, проверки, вычисления и REPL сначала ищут проект, а затем используют только выполняющийся компонент. Пользовательской области установки или неявного слияния сред не существует. AOT использует те же селекторы в рамках поддерживаемых возможностей.

Дистрибутивы расширений используют стандартные ZIP-данные с расширением `.vspkg` или `.zip` (без учёта регистра). `pack` по умолчанию создаёт `<name>-<version>.vspkg`; поддерживается явный вывод `.zip`. Команды `install` и `publish` проверяют то же содержимое архива и корневой `veroscript-package.json`. Переименование повреждённого или некорректного архива не делает его пригодным для установки. URL загрузки не обязан иметь расширение архива; хеши и повторное использование офлайн-кеша по-прежнему основаны на фактических байтах.

```sh
veroscript pack ./library
veroscript pack ./library --output ./library.zip
veroscript pack ./library --output ./library-0.1.1.vspkg
veroscript publish ./library-0.1.1.vspkg
veroscript install ./library.vspkg
veroscript install ./library.zip --path "./My App"
veroscript install ./library.vspkg --root
veroscript install ./library.vspkg --root --path "D:/VeroScript/SDK/Core/0.7.1"
veroscript --path "./My App" "./My App/main.vs"
```

[Установка и управление пакетами расширений](../../../../../VeroScriptPackageManager/Resources/Docs/User/ru-RU/index.md)

<!-- docs-navigation -->

---

[Документация пользователя](index.md) · [VeroScript](../../../../../Resources/Docs/User/ru-RU/index.md)

Язык: [en-US](../en-US/packages.md) · [de-DE](../de-DE/packages.md) · [es-ES](../es-ES/packages.md) · [fr-FR](../fr-FR/packages.md) · [it-IT](../it-IT/packages.md) · [ja-JP](../ja-JP/packages.md) · [ko-KR](../ko-KR/packages.md) · [pt-BR](../pt-BR/packages.md) · [ru-RU](packages.md) · [zh-CN](../zh-CN/packages.md) · [zh-TW](../zh-TW/packages.md)
