# Руководство по выпуску Core 0.2.1

Это руководство описывает изменения в исходном коде Core 0.2.1 и связанных с ним продуктах. У каждого продукта собственная версия, и он может выходить по своему графику. Перед обновлением проверьте [загрузки](https://github.com/VanstySanic/VeroScript/releases) и манифест выпуска для используемого продукта и целевой платформы. В таблице приведены версии продуктов, связанные с Core 0.2.1.

## Изменения для авторов скриптов

- Карты и множества, включая упорядоченные варианты и варианты с повторяющимися ключами, могут использовать экземпляры скриптовых классов в качестве ключей. Псевдонимы одного экземпляра разделяют общий ключ. Различные экземпляры с одинаковыми полями сохраняют разные ключи. Нулевые ключи и ключи интерфейсных типов отклоняются. См. [правила ключей контейнеров](../../../../VeroScript/Resources/Docs/User/ru-RU/language-basics/containers.md).
- `yield;`, `yield value;` и `await expression` поддерживают управляемую хостом приостановку, когда C++ Session включает эту возможность и выбранная VM её поддерживает. Обычные вызовы выполнения CLI и Interop остаются синхронными. `task.await()` остаётся блокирующим вызовом. См. [правила языка](../../../../VeroScript/Resources/Docs/User/ru-RU/standard-library/concurrent.md#host-driven-coroutines) и [учебное пособие для хоста C++](../../Tutorials/ru-RU/standard-library/09-concurrency-and-events.md#host-driven-coroutine-example).
- `context.declarations(target, module, owner)` фильтрует объявления в процессорах времени компиляции. `context.has_top_level_function(name)` проверяет наличие функции верхнего уровня в текущем модуле. См. [руководство по расширениям компилятора](../../../../VeroScript/Resources/Docs/User/ru-RU/standard-library/compiler.md).

## Перед обновлением

1. Установите совместимый набор инструментов, SDK и нативных провайдеров для вашей целевой платформы. Используйте заголовки и библиотеки из одной сборки с совместимой архитектурой и настройками среды выполнения C++.
2. Перепроверьте исходники `.vs` и пересоберите кэши `.vsbc`, приложения `.vsapp` и библиотеки `.vslib` совместимым инструментарием. Перегенерируйте развёртываемый код AOT. Core и байткод в этом выпуске используют версию `0.2.1`. C Interop ABI и WebAssembly ABI остаются на версии `0.1.1`. См. [версионирование и совместимость](../../../../VeroScript/Resources/Docs/User/ru-RU/language-reference/versioning.md).

## Продукты и инструменты

| Продукт | Зарегистрированная версия | Что прочитать |
| --- | --- | --- |
| Runtime | 0.2.1 | [Изменения CLI, отладки и развёртывания приложений](runtime-0.2.1.md) |
| Core SDK | 0.2.1 | [Инспекция объявлений и интеграция со сборкой](../../../../VeroScript/Resources/Docs/Releases/ru-RU/0.2.1.md) |
| C++ SDK | 0.2.1 | [Сопрограммы Session, перезагрузка и значения хоста](../../../../Extensions/Language/Cpp/Resources/Docs/Releases/ru-RU/0.2.1.md) |
| Interop SDK | 0.2.1 | [C ABI, ключи-объекты и владение сессией](../../../../VeroScriptInterop/Resources/Docs/Releases/ru-RU/0.2.1.md) |
| Bytecode VM | 0.2.1 | [Возможность приостановки и выбор бэкенда](../../../../Modules/Execution/VeroScriptBytecodeVm/Resources/Docs/Releases/ru-RU/0.2.1.md) |
| AsmJit | 0.2.1 | [Нативное выполнение и диагностика](../../../../Modules/Execution/VeroScriptAsmJit/Resources/Docs/Releases/ru-RU/0.2.1.md) |
| C# SDK | 0.2.1 | [Управляемое время жизни, NuGet и вывод AOT](../../../../Extensions/Language/CSharp/Resources/Docs/Releases/ru-RU/0.2.1.md) |
| GUI | 0.2.1 | [Импорты разметки, переиспользование кадров и анимация](../../../../Modules/Multimedia/VeroScriptGui/Resources/Docs/Releases/ru-RU/0.2.1.md) |
| RmlUi | 0.2.1 | [Редактирование текста и обработка ввода](../../../../Modules/Multimedia/Backend/VeroScriptRmlUi/Resources/Docs/Releases/ru-RU/0.2.1.md) |
| Python SDK | 0.2.1 | [Руководство по SDK](../../../../Extensions/Language/Python/Resources/Docs/User/ru-RU/index.md). Исходный код защищает удерживаемые значения во время нативных вызовов и согласованно обрабатывает ключи-объекты в [Python AOT](../../../../Extensions/Language/Python/Resources/Docs/User/ru-RU/aot.md). |
| WebAssembly SDK | 0.2.1 | [Руководство по SDK](../../../../Extensions/Platform/WebAssembly/Resources/Docs/User/ru-RU/index.md). Результирующий JSON заменяет недопустимый UTF-8 на `U+FFFD`. Развёртывайте загрузчик, Wasm, привязки и объявления из одной сборки. |
| Расширения VS Code | по 0.2.1 | Подготовленная отладка в [VeroScript](../../../../Extensions/Editor/VSCode/VeroScriptVSCode/CHANGELOG.md#021) и задачи с абсолютными путями без активной рабочей области в VeroScript и [VeroScript GUI](../../../../Extensions/Editor/VSCode/VeroScriptGuiVSCode/CHANGELOG.md#021). |
| Плагины JetBrains | по 0.2.1 | [VeroScript](../../../../Extensions/Editor/JetBrains/VeroScriptJetBrains/Resources/Docs/User/ru-RU/index.md) добавляет подготовленные режимы отладки для совместимых хостов. [VeroScript GUI](../../../../Extensions/Editor/JetBrains/VeroScriptGuiJetBrains/Resources/Docs/User/ru-RU/index.md) улучшает проверку имени приложения и навигацию по диагностике. |
| Resources | 0.2.1 | [Руководство пользователя и учебные пособия](../../User/ru-RU/index.md) и примеры скриптов поставляются в отдельном дистрибутиве Resources для офлайн-использования. |

Доступные для вашей целевой платформы продукты смотрите в индексе выпуска. Проверяйте записанные в каждом пакете версии зависимостей, ABI и идентификатор сборки.

Проверьте [руководство по установке](../../../../VeroScriptInstaller/Resources/Docs/User/ru-RU/index.md) для нужного продукта. Опциональные модули имеют собственные записи распространения и требования к целевым платформам. Адаптеры Android и iOS зарегистрированы в версии `0.2.1`.

---

[Примечания к выпускам](index.md)

<!-- locale-navigation -->

[English](../en-US/core-0.2.1.md) · [Deutsch](../de-DE/core-0.2.1.md) · [Español](../es-ES/core-0.2.1.md) · [Français](../fr-FR/core-0.2.1.md) · [Italiano](../it-IT/core-0.2.1.md) · [日本語](../ja-JP/core-0.2.1.md) · [한국어](../ko-KR/core-0.2.1.md) · [Português](../pt-BR/core-0.2.1.md) · **Русский** · [简体中文](../zh-CN/core-0.2.1.md) · [繁體中文](../zh-TW/core-0.2.1.md)
