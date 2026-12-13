# VeroScript 文档

[GitHub 源码仓库](https://github.com/VanstySanic/VeroScript)

VeroScript 是面向嵌入式场景的脚本语言。按步骤学习任务，请选择教程；查询语法、公开 API、配置和限制，请选择参考文档。

跨平台部署包括 Windows、Linux、macOS 桌面 Runtime 与核心 SDK、各宿主语言 SDK 与适配器（C++、C Interop、Python、C#、桌面 Java、JavaScript、TypeScript、Lua、Rust 和 Visual Basic）、实验性的 Android/iOS 原生及多语言移动端嵌入，以及面向浏览器和 WebAssembly 宿主的 WebAssembly SDK。请选择匹配目标操作系统与 CPU 架构的包；各模块指南说明其依赖和可用后端。

## 开始阅读

[教程](../../Tutorials/zh-CN/index.md) · [概述](../../../../VeroScript/Resources/Docs/User/zh-CN/introduction.md) · [语言基本特性](../../../../VeroScript/Resources/Docs/User/zh-CN/language-basics/index.md) · [标准库](../../../../VeroScript/Resources/Docs/User/zh-CN/standard-library/index.md) · [语言参考](../../../../VeroScript/Resources/Docs/User/zh-CN/language-reference/index.md) · [示例](../../../../VeroScript/Resources/Docs/User/zh-CN/examples.md) · [工具链](toolchain/index.md)

示例索引中的程序是完整脚本。参考文档中的简短片段可能需要补充上下文声明。所需组件、版本和支持的目标环境，以所选模块的指南为准。

## 模块参考

| 类别 | 参考文档 |
| --- | --- |
| 语言与工具 | [VeroScript](../../../../VeroScript/Resources/Docs/User/zh-CN/index.md) · [CLI](../../../../VeroScriptCli/Resources/Docs/User/zh-CN/index.md) · [Tooling](../../../../VeroScriptTooling/Resources/Docs/User/zh-CN/index.md) |
| 宿主 SDK | [Interop](../../../../VeroScriptInterop/Resources/Docs/User/zh-CN/index.md) · [C++](../../../../Extensions/Language/Cpp/Resources/Docs/User/zh-CN/index.md) · [Python](../../../../Extensions/Language/Python/Resources/Docs/User/zh-CN/index.md) · [C#](../../../../Extensions/Language/CSharp/Resources/Docs/User/zh-CN/index.md) · [Java](../../../../Extensions/Language/Java/Resources/Docs/User/zh-CN/index.md) · [语言适配模块](toolchain/source-adapters.md) · [WebAssembly](../../../../Extensions/Platform/WebAssembly/Resources/Docs/User/zh-CN/index.md) |
| 执行引擎 | [Bytecode VM](../../../../Modules/Execution/VeroScriptBytecodeVm/Resources/Docs/User/zh-CN/index.md) · [AsmJit](../../../../Modules/Execution/VeroScriptAsmJit/Resources/Docs/User/zh-CN/index.md) |
| 包与应用 | [PackageManager](../../../../VeroScriptPackageManager/Resources/Docs/User/zh-CN/index.md) · [Application](../../../../VeroScriptApplication/Resources/Docs/User/zh-CN/index.md) · [Build](../../../../VeroScriptBuild/Resources/Docs/User/zh-CN/index.md) · [Installer](../../../../VeroScriptInstaller/Resources/Docs/User/zh-CN/index.md) |
| 编辑器 | [VS Code](../../../../Extensions/Editor/VSCode/VeroScriptVSCode/Resources/Docs/User/zh-CN/index.md) · [VS Code GUI](../../../../Extensions/Editor/VSCode/VeroScriptGuiVSCode/Resources/Docs/User/zh-CN/index.md) · [JetBrains](../../../../Extensions/Editor/JetBrains/VeroScriptJetBrains/Resources/Docs/User/zh-CN/index.md) · [JetBrains GUI](../../../../Extensions/Editor/JetBrains/VeroScriptGuiJetBrains/Resources/Docs/User/zh-CN/index.md) |
| 嵌入平台 | [Mobile](../../../../Extensions/Platform/Mobile/VeroScriptMobile/Resources/Docs/User/zh-CN/index.md) · [Android](../../../../Extensions/Platform/Mobile/VeroScriptAndroid/Resources/Docs/User/zh-CN/index.md) · [iOS](../../../../Extensions/Platform/Mobile/VeroScriptIOS/Resources/Docs/User/zh-CN/index.md) |
| 数据与网络 | [JSON](../../../../Modules/Network/VeroScriptJson/Resources/Docs/User/zh-CN/index.md) · [Network](../../../../Modules/Network/VeroScriptNetwork/Resources/Docs/User/zh-CN/index.md) · [HTTP](../../../../Modules/Network/VeroScriptHttp/Resources/Docs/User/zh-CN/index.md) · [WebSocket](../../../../Modules/Network/VeroScriptWebSocket/Resources/Docs/User/zh-CN/index.md) · [Boost](../../../../Modules/Network/Backend/VeroScriptBoost/Resources/Docs/User/zh-CN/index.md) · [Curl](../../../../Modules/Network/Backend/VeroScriptCurl/Resources/Docs/User/zh-CN/index.md) · [P2P](../../../../Modules/Network/VeroScriptP2P/Resources/Docs/User/zh-CN/index.md) · [DataChannel](../../../../Modules/Network/Backend/VeroScriptDataChannel/Resources/Docs/User/zh-CN/index.md) |
| 多媒体与 GUI | [Platform](../../../../Modules/Multimedia/VeroScriptPlatform/Resources/Docs/User/zh-CN/index.md) · [Graphics](../../../../Modules/Multimedia/VeroScriptGraphics/Resources/Docs/User/zh-CN/index.md) · [Audio](../../../../Modules/Multimedia/VeroScriptAudio/Resources/Docs/User/zh-CN/index.md) · [Image](../../../../Modules/Multimedia/VeroScriptImage/Resources/Docs/User/zh-CN/index.md) · [Font](../../../../Modules/Multimedia/VeroScriptFont/Resources/Docs/User/zh-CN/index.md) · [Gui](../../../../Modules/Multimedia/VeroScriptGui/Resources/Docs/User/zh-CN/index.md) · [Sdl3](../../../../Modules/Multimedia/Backend/VeroScriptSdl3/Resources/Docs/User/zh-CN/index.md) · [Stb](../../../../Modules/Multimedia/Backend/VeroScriptStb/Resources/Docs/User/zh-CN/index.md) · [FontBackend](../../../../Modules/Multimedia/Backend/VeroScriptFontBackend/Resources/Docs/User/zh-CN/index.md) · [RmlUi](../../../../Modules/Multimedia/Backend/VeroScriptRmlUi/Resources/Docs/User/zh-CN/index.md) · [Media](../../../../Modules/Multimedia/VeroScriptMedia/Resources/Docs/User/zh-CN/index.md) · [MediaGStreamer](../../../../Modules/Multimedia/Backend/VeroScriptMediaGStreamer/Resources/Docs/User/zh-CN/index.md) · [CEF](../../../../Modules/Multimedia/VeroScriptCEF/Resources/Docs/User/zh-CN/index.md) · [WebView](../../../../Modules/Multimedia/VeroScriptWebView/Resources/Docs/User/zh-CN/index.md) · [WebViewBackend](../../../../Modules/Multimedia/Backend/VeroScriptWebViewBackend/Resources/Docs/User/zh-CN/index.md) · [GuiMedia](../../../../Modules/Multimedia/VeroScriptGuiMedia/Resources/Docs/User/zh-CN/index.md) · [GuiCEF](../../../../Modules/Multimedia/VeroScriptGuiCEF/Resources/Docs/User/zh-CN/index.md) · [GuiWebView](../../../../Modules/Multimedia/VeroScriptGuiWebView/Resources/Docs/User/zh-CN/index.md) |

[第三方声明与原始许可证](../../../Licenses/README.md)

<!-- docs-navigation -->

---

[用户文档](index.md)

语言: [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](index.md) · [zh-TW](../zh-TW/index.md)
