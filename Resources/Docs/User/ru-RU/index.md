# Документация VeroScript

[Исходный код на GitHub](https://github.com/VanstySanic/VeroScript)

VeroScript — это встраиваемый скриптовый язык. Выберите учебное пособие, чтобы освоить конкретную задачу, или справочник для уточнения синтаксиса, публичных API, конфигурации и ограничений.

Кроссплатформенное развёртывание включает настольные пакеты Runtime и Core SDK для Windows, Linux и macOS, SDK и адаптеры языков хоста (C++, C Interop, Python, C#, настольная Java, JavaScript, TypeScript, Lua, Rust и Visual Basic), экспериментальное нативное и многоязыковое мобильное встраивание для Android/iOS, а также WebAssembly SDK для браузеров и хостов WebAssembly. Выберите пакет для целевой ОС и архитектуры процессора; руководство каждого модуля определяет его зависимости и доступные бэкенды.

## С чего начать

[Учебные пособия](../../Tutorials/ru-RU/index.md) · [Введение](../../../../VeroScript/Resources/Docs/User/ru-RU/introduction.md) · [Основы языка](../../../../VeroScript/Resources/Docs/User/ru-RU/language-basics/index.md) · [Стандартная библиотека](../../../../VeroScript/Resources/Docs/User/ru-RU/standard-library/index.md) · [Справочник языка](../../../../VeroScript/Resources/Docs/User/ru-RU/language-reference/index.md) · [Примеры](../../../../VeroScript/Resources/Docs/User/ru-RU/examples.md) · [Инструментарий](toolchain/index.md)

Примеры в указателе примеров являются полными скриптами. Коротким справочным фрагментам могут потребоваться окружающие объявления. Следуйте руководству выбранного модуля для уточнения требуемых компонентов, версий и поддерживаемых целей.

## Справочники модулей

| Область | Справочники |
| --- | --- |
| Язык и инструменты | [VeroScript](../../../../VeroScript/Resources/Docs/User/ru-RU/index.md) · [CLI](../../../../VeroScriptCli/Resources/Docs/User/ru-RU/index.md) · [Tooling](../../../../VeroScriptTooling/Resources/Docs/User/ru-RU/index.md) |
| SDK хоста | [Interop](../../../../VeroScriptInterop/Resources/Docs/User/ru-RU/index.md) · [C++](../../../../Extensions/Language/Cpp/Resources/Docs/User/ru-RU/index.md) · [Python](../../../../Extensions/Language/Python/Resources/Docs/User/ru-RU/index.md) · [C#](../../../../Extensions/Language/CSharp/Resources/Docs/User/ru-RU/index.md) · [Java](../../../../Extensions/Language/Java/Resources/Docs/User/ru-RU/index.md) · [Языковые адаптеры](toolchain/source-adapters.md) · [WebAssembly](../../../../Extensions/Platform/WebAssembly/Resources/Docs/User/ru-RU/index.md) |
| Движки выполнения | [Bytecode VM](../../../../Modules/Execution/VeroScriptBytecodeVm/Resources/Docs/User/ru-RU/index.md) · [AsmJit](../../../../Modules/Execution/VeroScriptAsmJit/Resources/Docs/User/ru-RU/index.md) |
| Пакеты и приложения | [PackageManager](../../../../VeroScriptPackageManager/Resources/Docs/User/ru-RU/index.md) · [Application](../../../../VeroScriptApplication/Resources/Docs/User/ru-RU/index.md) · [Build](../../../../VeroScriptBuild/Resources/Docs/User/ru-RU/index.md) · [Installer](../../../../VeroScriptInstaller/Resources/Docs/User/ru-RU/index.md) |
| Редакторы | [VS Code](../../../../Extensions/Editor/VSCode/VeroScriptVSCode/Resources/Docs/User/ru-RU/index.md) · [VS Code GUI](../../../../Extensions/Editor/VSCode/VeroScriptGuiVSCode/Resources/Docs/User/ru-RU/index.md) · [JetBrains](../../../../Extensions/Editor/JetBrains/VeroScriptJetBrains/Resources/Docs/User/ru-RU/index.md) · [JetBrains GUI](../../../../Extensions/Editor/JetBrains/VeroScriptGuiJetBrains/Resources/Docs/User/ru-RU/index.md) |
| Встраиваемые платформы | [Mobile](../../../../Extensions/Platform/Mobile/VeroScriptMobile/Resources/Docs/User/ru-RU/index.md) · [Android](../../../../Extensions/Platform/Mobile/VeroScriptAndroid/Resources/Docs/User/ru-RU/index.md) · [iOS](../../../../Extensions/Platform/Mobile/VeroScriptIOS/Resources/Docs/User/ru-RU/index.md) |
| Данные и сеть | [JSON](../../../../Modules/Network/VeroScriptJson/Resources/Docs/User/ru-RU/index.md) · [Network](../../../../Modules/Network/VeroScriptNetwork/Resources/Docs/User/ru-RU/index.md) · [HTTP](../../../../Modules/Network/VeroScriptHttp/Resources/Docs/User/ru-RU/index.md) · [WebSocket](../../../../Modules/Network/VeroScriptWebSocket/Resources/Docs/User/ru-RU/index.md) · [Boost](../../../../Modules/Network/Backend/VeroScriptBoost/Resources/Docs/User/ru-RU/index.md) · [Curl](../../../../Modules/Network/Backend/VeroScriptCurl/Resources/Docs/User/ru-RU/index.md) · [P2P](../../../../Modules/Network/VeroScriptP2P/Resources/Docs/User/ru-RU/index.md) · [DataChannel](../../../../Modules/Network/Backend/VeroScriptDataChannel/Resources/Docs/User/ru-RU/index.md) |
| Мультимедиа и GUI | [Platform](../../../../Modules/Multimedia/VeroScriptPlatform/Resources/Docs/User/ru-RU/index.md) · [Graphics](../../../../Modules/Multimedia/VeroScriptGraphics/Resources/Docs/User/ru-RU/index.md) · [Audio](../../../../Modules/Multimedia/VeroScriptAudio/Resources/Docs/User/ru-RU/index.md) · [Image](../../../../Modules/Multimedia/VeroScriptImage/Resources/Docs/User/ru-RU/index.md) · [Font](../../../../Modules/Multimedia/VeroScriptFont/Resources/Docs/User/ru-RU/index.md) · [Gui](../../../../Modules/Multimedia/VeroScriptGui/Resources/Docs/User/ru-RU/index.md) · [Sdl3](../../../../Modules/Multimedia/Backend/VeroScriptSdl3/Resources/Docs/User/ru-RU/index.md) · [Stb](../../../../Modules/Multimedia/Backend/VeroScriptStb/Resources/Docs/User/ru-RU/index.md) · [FontBackend](../../../../Modules/Multimedia/Backend/VeroScriptFontBackend/Resources/Docs/User/ru-RU/index.md) · [RmlUi](../../../../Modules/Multimedia/Backend/VeroScriptRmlUi/Resources/Docs/User/ru-RU/index.md) · [Media](../../../../Modules/Multimedia/VeroScriptMedia/Resources/Docs/User/ru-RU/index.md) · [MediaGStreamer](../../../../Modules/Multimedia/Backend/VeroScriptMediaGStreamer/Resources/Docs/User/ru-RU/index.md) · [CEF](../../../../Modules/Multimedia/VeroScriptCEF/Resources/Docs/User/ru-RU/index.md) · [WebView](../../../../Modules/Multimedia/VeroScriptWebView/Resources/Docs/User/ru-RU/index.md) · [WebViewBackend](../../../../Modules/Multimedia/Backend/VeroScriptWebViewBackend/Resources/Docs/User/ru-RU/index.md) · [GuiMedia](../../../../Modules/Multimedia/VeroScriptGuiMedia/Resources/Docs/User/ru-RU/index.md) · [GuiCEF](../../../../Modules/Multimedia/VeroScriptGuiCEF/Resources/Docs/User/ru-RU/index.md) · [GuiWebView](../../../../Modules/Multimedia/VeroScriptGuiWebView/Resources/Docs/User/ru-RU/index.md) |

[Уведомления о сторонних компонентах и оригинальные лицензии](../../../Licenses/README.md)

<!-- docs-navigation -->

---

[Документация пользователя](index.md)

Язык: [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
