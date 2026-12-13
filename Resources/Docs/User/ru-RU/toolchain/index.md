# Инструментарий

Инструментарий VeroScript охватывает проверку и запуск скриптов, создание пакетов, отладку, генерацию AOT, каталоги привязок, интеграцию с хостом, а также SDK для браузеров и межъязыковых хостов.

## Карта документации

- [Указатель примеров](../../../../../VeroScript/Resources/Docs/User/ru-RU/examples.md): исполняемые примеры, сгруппированные по языку, стандартной библиотеке и инструментарию.
- [C++ SDK](../../../../../Extensions/Language/Cpp/Resources/Docs/User/ru-RU/index.md): нативное встраивание, привязки хоста, AOT, фронтенд C++, BindGen и Transpiler.
- [Инструмент командной строки](../../../../../VeroScriptCli/Resources/Docs/User/ru-RU/index.md): выполнение, проверка, пути импорта, макросы, бэкенды и переменные окружения.
- [Пакеты и распространение](../../../../../VeroScriptCli/Resources/Docs/User/ru-RU/packages.md): `.vsapp`, `.vslib`, версии пакетов, инспекция и правила распространения.
- [Отладка](../../../../../VeroScriptTooling/Resources/Docs/User/ru-RU/debugging.md): DAP через стандартный ввод/вывод, отладка по TCP и сессии редакторов.
- [Модуль Tooling](../../../../../VeroScriptTooling/Resources/Docs/User/ru-RU/index.md): анализатор, форматтер, языковой сервер, запросы рабочей области и транспорт отладки.
- [Language Server Protocol](../../../../../VeroScriptTooling/Resources/Docs/User/ru-RU/lsp.md): транспорт, жизненный цикл, возможности, синхронизация, конфигурация и локализация.
- [WebAssembly/WASM SDK](../../../../../Extensions/Platform/WebAssembly/Resources/Docs/User/ru-RU/index.md): обёртка TypeScript, обнаружение каталогов языков, виртуальные файлы, C ABI и границы браузера.
- [Python SDK](../../../../../Extensions/Language/Python/Resources/Docs/User/ru-RU/index.md): сессия CPython, значения, привязки хоста, пакеты, отражение и граница локализации.
- [C# SDK](../../../../../Extensions/Language/CSharp/Resources/Docs/User/ru-RU/index.md): управляемая сессия .NET, значения, привязки хоста, пакеты, отражение и правила владения.
- [Java SDK](../../../../../Extensions/Language/Java/Resources/Docs/User/ru-RU/index.md): JNI-сессия для настольной JVM (JDK 17+), значения, привязки хоста, пакеты, отражение и инструменты исходников Java.
- [Языковые адаптеры](source-adapters.md): настольные и мобильные адаптеры хоста и инструменты исходников для JavaScript, TypeScript, Lua, Rust и Visual Basic.
- [Interop SDK](../../../../../VeroScriptInterop/Resources/Docs/User/ru-RU/index.md): межъязыковые сессии, дескрипторы значений, привязки, пакеты, обратные вызовы и правила потоков.
- Мобильное встраивание: нативные сессии и исполнители встраивания [Mobile](../../../../../Extensions/Platform/Mobile/VeroScriptMobile/Resources/Docs/User/ru-RU/index.md), [Android](../../../../../Extensions/Platform/Mobile/VeroScriptAndroid/Resources/Docs/User/ru-RU/index.md) и [iOS](../../../../../Extensions/Platform/Mobile/VeroScriptIOS/Resources/Docs/User/ru-RU/index.md).
- Движки выполнения: бэкенды среды выполнения [Bytecode VM](../../../../../Modules/Execution/VeroScriptBytecodeVm/Resources/Docs/User/ru-RU/index.md) и [AsmJit](../../../../../Modules/Execution/VeroScriptAsmJit/Resources/Docs/User/ru-RU/index.md).
- Упаковка и приложения: [Application](../../../../../VeroScriptApplication/Resources/Docs/User/ru-RU/index.md), [Build](../../../../../VeroScriptBuild/Resources/Docs/User/ru-RU/index.md), [PackageManager](../../../../../VeroScriptPackageManager/Resources/Docs/User/ru-RU/index.md) и [Installer](../../../../../VeroScriptInstaller/Resources/Docs/User/ru-RU/index.md).
- [Локализация диагностики](../../../../../VeroScript/Resources/Docs/User/ru-RU/localization.md): динамические каталоги культур, сопоставление BCP 47, пользовательские каталоги, границы SDK и резервное поведение.

Поддерживайте совместимость версий команд инструментария и языка. Используйте `veroscript --version` для проверки установленной версии; выбирайте язык диагностики через `--lang` или `VERO_LANG`.

<!-- docs-navigation -->

---

[Документация пользователя](../index.md) · [VeroScript](../index.md)

Язык: [en-US](../../en-US/toolchain/index.md) · [de-DE](../../de-DE/toolchain/index.md) · [es-ES](../../es-ES/toolchain/index.md) · [fr-FR](../../fr-FR/toolchain/index.md) · [it-IT](../../it-IT/toolchain/index.md) · [ja-JP](../../ja-JP/toolchain/index.md) · [ko-KR](../../ko-KR/toolchain/index.md) · [pt-BR](../../pt-BR/toolchain/index.md) · [ru-RU](index.md) · [zh-CN](../../zh-CN/toolchain/index.md) · [zh-TW](../../zh-TW/toolchain/index.md)
