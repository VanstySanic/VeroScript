# Интегрированный обзор VeroScript

[Исходный код на GitHub](https://github.com/VanstySanic/VeroScript)

Этот обзор связывает язык, инструменты, SDK хостов и руководства по сопровождению по задачам. Подробную семантику, API и ограничения смотрите в справочниках модулей; межмодульные связи и маршруты чтения поддерживаются здесь.

<a id="cross-platform-deployment"></a>

## Кроссплатформенное развёртывание

| Развёртывание | Целевые конфигурации | Руководство |
| --- | --- | --- |
| Настольная среда выполнения и SDK | Windows (x86, x64, ARM64); Linux (x64, ARM64); macOS (x64, ARM64) | [Установка и распространение](../../../../VeroScriptInstaller/Resources/Docs/User/ru-RU/index.md) |
| Мобильное встраивание | Нативные адаптеры Android и iOS, а также мобильное встраивание для C#, Visual Basic, Python, JavaScript/TypeScript, Lua и Rust (экспериментально) | [Mobile SDK](../../../../Extensions/Platform/Mobile/VeroScriptMobile/Resources/Docs/User/ru-RU/index.md) |
| Браузер / WebAssembly | WebAssembly | [WebAssembly SDK](../../../../Extensions/Platform/WebAssembly/Resources/Docs/User/ru-RU/index.md) |

Выберите пакет выпуска для вашей операционной системы и архитектуры процессора. Доступность пакетов и статус проверки зависят от продукта и выпуска; зависимости, доступные бэкенды и требования к развёртыванию приведены в примечаниях к соответствующей платформе.

## Выбор маршрута чтения

| Цель | Начните здесь | Продолжите с |
| --- | --- | --- |
| Писать и запускать скрипты | [Введение](../../../../VeroScript/Resources/Docs/User/ru-RU/introduction.md) → [Основы языка](../../../../VeroScript/Resources/Docs/User/ru-RU/language-basics/index.md) | [CLI](../../../../VeroScriptCli/Resources/Docs/User/ru-RU/index.md), [Стандартная библиотека](../../../../VeroScript/Resources/Docs/User/ru-RU/standard-library/index.md), [Указатель примеров](../../../../VeroScript/Resources/Docs/User/ru-RU/examples.md) |
| Устанавливать, обновлять или распространять | [Установка и распространение](../../../../VeroScriptInstaller/Resources/Docs/User/ru-RU/index.md) | [Пакеты](../../../../VeroScriptCli/Resources/Docs/User/ru-RU/packages.md), [Справочник CLI](../../../../VeroScriptCli/Resources/Docs/User/ru-RU/index.md) |
| Встраивать скрипты в хост | Выберите SDK ниже | [Границы Interop](../../../../VeroScriptInterop/Resources/Docs/User/ru-RU/index.md), [Инструментарий и интеграция](../../User/ru-RU/toolchain/index.md) |
| Редактировать, диагностировать и отлаживать | [Справочник CLI](../../../../VeroScriptCli/Resources/Docs/User/ru-RU/index.md) | [LSP](../../../../VeroScriptTooling/Resources/Docs/User/ru-RU/lsp.md), [Отладка](../../../../VeroScriptTooling/Resources/Docs/User/ru-RU/debugging.md), [Локализация диагностики](../../../../VeroScript/Resources/Docs/User/ru-RU/localization.md) |
| Разрабатывать или сопровождать реализацию | [Маршрут чтения разработчика](#developer-reading-path) | [Все руководства разработчика](../../Developer/ru-RU/index.md) |

Перед выбором бэкенда выполнения, привязок хоста или конфигурации пакетов проверьте установленные компоненты и их версии. Команды и примеры SDK требуют соответствующих компонентов; справочная документация не заменяет проверки сборки и приёмки во время выполнения.

## Выбор SDK хоста

| Хост | Справочник пользователя | Точка входа сопровождения |
| --- | --- | --- |
| Нативный C++ | [C++ SDK](../../../../Extensions/Language/Cpp/Resources/Docs/User/ru-RU/index.md) | [Модули C++](../../../../Extensions/Language/Cpp/Resources/Docs/Developer/ru-RU/index.md) |
| C ABI или собственный хост | [Interop SDK](../../../../VeroScriptInterop/Resources/Docs/User/ru-RU/index.md) | [ABI и время жизни](../../../../VeroScriptInterop/Resources/Docs/Developer/ru-RU/abi-and-lifetime.md) |
| CPython | [Python SDK](../../../../Extensions/Language/Python/Resources/Docs/User/ru-RU/index.md) | [Модули Python](../../../../Extensions/Language/Python/Resources/Docs/Developer/ru-RU/index.md) |
| .NET / C# | [C# SDK](../../../../Extensions/Language/CSharp/Resources/Docs/User/ru-RU/index.md) | [Модули C#](../../../../Extensions/Language/CSharp/Resources/Docs/Developer/ru-RU/index.md) |
| Настольная JVM / Java | [Java SDK](../../../../Extensions/Language/Java/Resources/Docs/User/ru-RU/index.md) | [Модуль Java](../../../../Extensions/Language/Java/Resources/Docs/Developer/ru-RU/index.md) |
| JavaScript / TypeScript (Node.js и React Native) | [Языковые адаптеры — JavaScript / TypeScript](../../User/ru-RU/toolchain/source-adapters.md#javascript) | [Сопровождение адаптеров](../../Developer/ru-RU/source-adapters.md#javascript) |
| Lua 5.4 (настольные и мобильные системы) | [Языковые адаптеры — Lua](../../User/ru-RU/toolchain/source-adapters.md#lua) | [Сопровождение адаптеров](../../Developer/ru-RU/source-adapters.md#lua) |
| Rust (настольные и мобильные системы) | [Языковые адаптеры — Rust](../../User/ru-RU/toolchain/source-adapters.md#rust) | [Сопровождение адаптеров](../../Developer/ru-RU/source-adapters.md#rust) |
| Visual Basic (.NET, настольные и мобильные системы) | [Языковые адаптеры — Visual Basic](../../User/ru-RU/toolchain/source-adapters.md#visual-basic) | [Сопровождение адаптеров](../../Developer/ru-RU/source-adapters.md#visual-basic) |
| Android и iOS (нативное мобильное встраивание) | [Mobile SDK](../../../../Extensions/Platform/Mobile/VeroScriptMobile/Resources/Docs/User/ru-RU/index.md) | [Модуль Mobile](../../../../Extensions/Platform/Mobile/VeroScriptMobile/Resources/Docs/Developer/ru-RU/index.md) |
| Браузер / WebAssembly | [WebAssembly SDK](../../../../Extensions/Platform/WebAssembly/Resources/Docs/User/ru-RU/index.md) | [Модуль WebAssembly](../../../../Extensions/Platform/WebAssembly/Resources/Docs/Developer/ru-RU/index.md) |

Ознакомьтесь с контрактом выбранного SDK в части значений, дескрипторов, обратных вызовов, многопоточности и освобождения ресурсов. Поддерживаемые подмножества языка, ограничения AOT и целевые окружения определяются документацией каждого модуля; само название языка не гарантирует совместимости.

<a id="developer-reading-path"></a>

## Маршрут чтения разработчика

1. Прочитайте [Архитектуру и конвейер ядра](../../../../VeroScript/Resources/Docs/Developer/ru-RU/architecture-and-pipeline.md) и [Выполнение и состояние](../../../../VeroScript/Resources/Docs/Developer/ru-RU/execution-and-state.md) для понимания границ компиляции, выполнения и состояния; продолжите чтением [JIT и конкурентность](../../../../VeroScript/Resources/Docs/Developer/ru-RU/jit-and-concurrency.md) при работе с бэкендами или многопоточностью.
2. Изучите границы хоста в [Interop](../../../../VeroScriptInterop/Resources/Docs/Developer/ru-RU/index.md), [Сессиях C++](../../../../Extensions/Language/Cpp/Resources/Docs/Developer/ru-RU/session.md) и руководствах по соответствующим языковым адаптерам.
3. Изучите границы инструментов в [CLI](../../../../VeroScriptCli/Resources/Docs/Developer/ru-RU/index.md) и [Протоколах Tooling](../../../../VeroScriptTooling/Resources/Docs/Developer/ru-RU/architecture-and-protocols.md).
4. Перед выпуском ознакомьтесь со [Сборкой и ресурсами](../../../../VeroScript/Resources/Docs/Developer/ru-RU/build-and-assets.md), [Сборкой и упаковкой установщика](../../../../VeroScriptInstaller/Resources/Docs/Developer/ru-RU/build-and-bundle.md) и [Процедурой проверки выпуска](../../../../VeroScriptInstaller/Resources/Docs/Developer/ru-RU/release-validation.md).

Предыдущие результаты проверки относятся только к зафиксированным в них исходникам, артефактам и окружениям. Следуйте [Процедуре проверки выпуска](../../../../VeroScriptInstaller/Resources/Docs/Developer/ru-RU/release-validation.md) для сборок продуктов, проверок целостности и записей приёмки среды выполнения; сохраняйте свидетельства в игнорируемых каталогах вывода.

## Документация и публикация

Полная карта модулей приведена на [вводной странице пользователя](../../User/ru-RU/index.md). Владение документацией, локализованное сопровождение, команды проверки и упаковка All/User описаны в [руководстве по сопровождению документации](../../Developer/ru-RU/index.md).

Ссылки и якоря в опубликованных документах работают офлайн; ссылки на исходный код и внешние сайты требуют подключения к сети. Используйте коллекцию User для руководств по использованию и учебных пособий, а All — для руководств по сопровождению и стандартов. Ни одна коллекция не включает History.

[Документация пользователя](../../User/ru-RU/index.md) · [Документация разработчика](../../Developer/ru-RU/index.md)

<!-- locale-navigation -->

Язык: [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
