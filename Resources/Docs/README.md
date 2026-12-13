# VeroScript — Documentation

[Source code / 源码](https://github.com/VanstySanic/VeroScript)

| Language | Overview | User | Developer | Release notes |
| --- | --- | --- | --- | --- |
| en-US | [en-US](Overview/en-US/index.md) | [User guide](User/en-US/index.md) | [Developer guide](Developer/en-US/index.md) | [Release notes](Releases/en-US/index.md) |
| de-DE | [de-DE](Overview/de-DE/index.md) | [Benutzerhandbuch](User/de-DE/index.md) | [Entwicklerhandbuch](Developer/de-DE/index.md) | [Versionshinweise](Releases/de-DE/index.md) |
| es-ES | [es-ES](Overview/es-ES/index.md) | [Guía de usuario](User/es-ES/index.md) | [Guía de desarrollo](Developer/es-ES/index.md) | [Notas de la versión](Releases/es-ES/index.md) |
| fr-FR | [fr-FR](Overview/fr-FR/index.md) | [Guide utilisateur](User/fr-FR/index.md) | [Guide de développement](Developer/fr-FR/index.md) | [Notes de version](Releases/fr-FR/index.md) |
| it-IT | [it-IT](Overview/it-IT/index.md) | [Guida utente](User/it-IT/index.md) | [Guida per gli sviluppatori](Developer/it-IT/index.md) | [Note di rilascio](Releases/it-IT/index.md) |
| ja-JP | [ja-JP](Overview/ja-JP/index.md) | [ユーザーガイド](User/ja-JP/index.md) | [開発者ガイド](Developer/ja-JP/index.md) | [リリースノート](Releases/ja-JP/index.md) |
| ko-KR | [ko-KR](Overview/ko-KR/index.md) | [사용자 안내](User/ko-KR/index.md) | [개발자 안내](Developer/ko-KR/index.md) | [릴리스 노트](Releases/ko-KR/index.md) |
| pt-BR | [pt-BR](Overview/pt-BR/index.md) | [Guia do usuário](User/pt-BR/index.md) | [Guia do desenvolvedor](Developer/pt-BR/index.md) | [Notas de versão](Releases/pt-BR/index.md) |
| ru-RU | [ru-RU](Overview/ru-RU/index.md) | [Руководство пользователя](User/ru-RU/index.md) | [Руководство разработчика](Developer/ru-RU/index.md) | [Примечания к выпускам](Releases/ru-RU/index.md) |
| zh-CN | [zh-CN](Overview/zh-CN/index.md) | [用户文档](User/zh-CN/index.md) | [开发文档](Developer/zh-CN/index.md) | [发行说明](Releases/zh-CN/index.md) |
| zh-TW | [zh-TW](Overview/zh-TW/index.md) | [使用者文件](User/zh-TW/index.md) | [開發文件](Developer/zh-TW/index.md) | [發行說明](Releases/zh-TW/index.md) |

[Tutorials / 教程](Tutorials/README.md)

For development of and contributions to this repository: [project standards / 本项目开发与贡献规范](Standards/README.md). Standards add no license conditions and are omitted from User documentation and functional releases.

仅适用于本仓库开发与贡献：[项目规范](Standards/README.md)。Standards 不增加许可条件，不附带在用户文档和功能发行包中。

## Modules / 模块

| Area / 类别 | Documentation sources / 文档正本 |
| --- | --- |
| Language and tools / 语言与工具 | [VeroScript](../../VeroScript/Resources/Docs/README.md) · [CLI](../../VeroScriptCli/Resources/Docs/README.md) · [Tooling](../../VeroScriptTooling/Resources/Docs/README.md) |
| Host SDKs / 宿主 SDK | [Interop](../../VeroScriptInterop/Resources/Docs/README.md) · [C++](../../Extensions/Language/Cpp/Resources/Docs/README.md) · [Python](../../Extensions/Language/Python/Resources/Docs/README.md) · [C#](../../Extensions/Language/CSharp/Resources/Docs/README.md) · [Java](../../Extensions/Language/Java/Resources/Docs/README.md) · [Language adapters (JS / TS / Lua / Rust / VB)](User/en-US/toolchain/source-adapters.md) · [WebAssembly](../../Extensions/Platform/WebAssembly/Resources/Docs/README.md) |
| Execution engines / 执行引擎 | [Bytecode VM](../../Modules/Execution/VeroScriptBytecodeVm/Resources/Docs/README.md) · [AsmJit](../../Modules/Execution/VeroScriptAsmJit/Resources/Docs/README.md) |
| Packages and applications / 包与应用 | [PackageManager](../../VeroScriptPackageManager/Resources/Docs/README.md) · [Application](../../VeroScriptApplication/Resources/Docs/README.md) · [Build](../../VeroScriptBuild/Resources/Docs/README.md) · [Installer](../../VeroScriptInstaller/Resources/Docs/README.md) |
| Editors / 编辑器 | [VS Code](../../Extensions/Editor/VSCode/VeroScriptVSCode/Resources/Docs/README.md) · [VS Code GUI](../../Extensions/Editor/VSCode/VeroScriptGuiVSCode/Resources/Docs/README.md) · [JetBrains](../../Extensions/Editor/JetBrains/VeroScriptJetBrains/Resources/Docs/README.md) · [JetBrains GUI](../../Extensions/Editor/JetBrains/VeroScriptGuiJetBrains/Resources/Docs/README.md) |
| Embedded platforms / 嵌入平台 | [Mobile](../../Extensions/Platform/Mobile/VeroScriptMobile/Resources/Docs/README.md) · [Android](../../Extensions/Platform/Mobile/VeroScriptAndroid/Resources/Docs/README.md) · [iOS](../../Extensions/Platform/Mobile/VeroScriptIOS/Resources/Docs/README.md) |
| Data and networking / 数据与网络 | [JSON](../../Modules/Network/VeroScriptJson/Resources/Docs/README.md) · [Network](../../Modules/Network/VeroScriptNetwork/Resources/Docs/README.md) · [HTTP](../../Modules/Network/VeroScriptHttp/Resources/Docs/README.md) · [WebSocket](../../Modules/Network/VeroScriptWebSocket/Resources/Docs/README.md) · [Boost](../../Modules/Network/Backend/VeroScriptBoost/Resources/Docs/README.md) · [Curl](../../Modules/Network/Backend/VeroScriptCurl/Resources/Docs/README.md) · [P2P](../../Modules/Network/VeroScriptP2P/Resources/Docs/README.md) · [DataChannel](../../Modules/Network/Backend/VeroScriptDataChannel/Resources/Docs/README.md) |
| Multimedia and GUI / 多媒体与 GUI | [Platform](../../Modules/Multimedia/VeroScriptPlatform/Resources/Docs/README.md) · [Graphics](../../Modules/Multimedia/VeroScriptGraphics/Resources/Docs/README.md) · [Audio](../../Modules/Multimedia/VeroScriptAudio/Resources/Docs/README.md) · [Image](../../Modules/Multimedia/VeroScriptImage/Resources/Docs/README.md) · [Font](../../Modules/Multimedia/VeroScriptFont/Resources/Docs/README.md) · [Gui](../../Modules/Multimedia/VeroScriptGui/Resources/Docs/README.md) · [Sdl3](../../Modules/Multimedia/Backend/VeroScriptSdl3/Resources/Docs/README.md) · [Stb](../../Modules/Multimedia/Backend/VeroScriptStb/Resources/Docs/README.md) · [FontBackend](../../Modules/Multimedia/Backend/VeroScriptFontBackend/Resources/Docs/README.md) · [RmlUi](../../Modules/Multimedia/Backend/VeroScriptRmlUi/Resources/Docs/README.md) · [Media](../../Modules/Multimedia/VeroScriptMedia/Resources/Docs/README.md) · [MediaGStreamer](../../Modules/Multimedia/Backend/VeroScriptMediaGStreamer/Resources/Docs/README.md) · [CEF](../../Modules/Multimedia/VeroScriptCEF/Resources/Docs/README.md) · [WebView](../../Modules/Multimedia/VeroScriptWebView/Resources/Docs/README.md) · [WebViewBackend](../../Modules/Multimedia/Backend/VeroScriptWebViewBackend/Resources/Docs/README.md) · [GuiMedia](../../Modules/Multimedia/VeroScriptGuiMedia/Resources/Docs/README.md) · [GuiCEF](../../Modules/Multimedia/VeroScriptGuiCEF/Resources/Docs/README.md) · [GuiWebView](../../Modules/Multimedia/VeroScriptGuiWebView/Resources/Docs/README.md) |
