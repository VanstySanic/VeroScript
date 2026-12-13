# VeroScript 文件

[GitHub 原始碼儲存庫](https://github.com/VanstySanic/VeroScript)

VeroScript 是面向嵌入式情境的指令碼語言。依步驟學習工作，請選擇教學；查詢語法、公開 API、設定和限制，請選擇參考文件。

跨平台部署包括 Windows、Linux、macOS 桌面 Runtime 與核心 SDK、各宿主語言 SDK 與配接器（C++、C Interop、Python、C#、桌面 Java、JavaScript、TypeScript、Lua、Rust 和 Visual Basic）、實驗性的 Android/iOS 原生及多語言行動裝置嵌入，以及面向瀏覽器和 WebAssembly 宿主的 WebAssembly SDK。請選擇符合目標作業系統與 CPU 架構的套件；各模組指南說明其相依性與可用後端。

## 開始閱讀

[教學](../../Tutorials/zh-TW/index.md) · [概述](../../../../VeroScript/Resources/Docs/User/zh-TW/introduction.md) · [語言基本特性](../../../../VeroScript/Resources/Docs/User/zh-TW/language-basics/index.md) · [標準函式庫](../../../../VeroScript/Resources/Docs/User/zh-TW/standard-library/index.md) · [語言參考](../../../../VeroScript/Resources/Docs/User/zh-TW/language-reference/index.md) · [範例](../../../../VeroScript/Resources/Docs/User/zh-TW/examples.md) · [工具鏈](toolchain/index.md)

範例索引中的程式是完整指令碼。參考文件中的簡短片段可能需要補充周圍宣告。所需元件、版本和支援的目標環境，以所選模組的指南為準。

## 模組參考

| 類別 | 參考文件 |
| --- | --- |
| 語言與工具 | [VeroScript](../../../../VeroScript/Resources/Docs/User/zh-TW/index.md) · [CLI](../../../../VeroScriptCli/Resources/Docs/User/zh-TW/index.md) · [Tooling](../../../../VeroScriptTooling/Resources/Docs/User/zh-TW/index.md) |
| 宿主 SDK | [Interop](../../../../VeroScriptInterop/Resources/Docs/User/zh-TW/index.md) · [C++](../../../../Extensions/Language/Cpp/Resources/Docs/User/zh-TW/index.md) · [Python](../../../../Extensions/Language/Python/Resources/Docs/User/zh-TW/index.md) · [C#](../../../../Extensions/Language/CSharp/Resources/Docs/User/zh-TW/index.md) · [Java](../../../../Extensions/Language/Java/Resources/Docs/User/zh-TW/index.md) · [語言配接模組](toolchain/source-adapters.md) · [WebAssembly](../../../../Extensions/Platform/WebAssembly/Resources/Docs/User/zh-TW/index.md) |
| 執行引擎 | [Bytecode VM](../../../../Modules/Execution/VeroScriptBytecodeVm/Resources/Docs/User/zh-TW/index.md) · [AsmJit](../../../../Modules/Execution/VeroScriptAsmJit/Resources/Docs/User/zh-TW/index.md) |
| 套件與應用程式 | [PackageManager](../../../../VeroScriptPackageManager/Resources/Docs/User/zh-TW/index.md) · [Application](../../../../VeroScriptApplication/Resources/Docs/User/zh-TW/index.md) · [Build](../../../../VeroScriptBuild/Resources/Docs/User/zh-TW/index.md) · [Installer](../../../../VeroScriptInstaller/Resources/Docs/User/zh-TW/index.md) |
| 編輯器 | [VS Code](../../../../Extensions/Editor/VSCode/VeroScriptVSCode/Resources/Docs/User/zh-TW/index.md) · [VS Code GUI](../../../../Extensions/Editor/VSCode/VeroScriptGuiVSCode/Resources/Docs/User/zh-TW/index.md) · [JetBrains](../../../../Extensions/Editor/JetBrains/VeroScriptJetBrains/Resources/Docs/User/zh-TW/index.md) · [JetBrains GUI](../../../../Extensions/Editor/JetBrains/VeroScriptGuiJetBrains/Resources/Docs/User/zh-TW/index.md) |
| 嵌入平台 | [Mobile](../../../../Extensions/Platform/Mobile/VeroScriptMobile/Resources/Docs/User/zh-TW/index.md) · [Android](../../../../Extensions/Platform/Mobile/VeroScriptAndroid/Resources/Docs/User/zh-TW/index.md) · [iOS](../../../../Extensions/Platform/Mobile/VeroScriptIOS/Resources/Docs/User/zh-TW/index.md) |
| 資料與網路 | [JSON](../../../../Modules/Network/VeroScriptJson/Resources/Docs/User/zh-TW/index.md) · [Network](../../../../Modules/Network/VeroScriptNetwork/Resources/Docs/User/zh-TW/index.md) · [HTTP](../../../../Modules/Network/VeroScriptHttp/Resources/Docs/User/zh-TW/index.md) · [WebSocket](../../../../Modules/Network/VeroScriptWebSocket/Resources/Docs/User/zh-TW/index.md) · [Boost](../../../../Modules/Network/Backend/VeroScriptBoost/Resources/Docs/User/zh-TW/index.md) · [Curl](../../../../Modules/Network/Backend/VeroScriptCurl/Resources/Docs/User/zh-TW/index.md) · [P2P](../../../../Modules/Network/VeroScriptP2P/Resources/Docs/User/zh-TW/index.md) · [DataChannel](../../../../Modules/Network/Backend/VeroScriptDataChannel/Resources/Docs/User/zh-TW/index.md) |
| 多媒體與 GUI | [Platform](../../../../Modules/Multimedia/VeroScriptPlatform/Resources/Docs/User/zh-TW/index.md) · [Graphics](../../../../Modules/Multimedia/VeroScriptGraphics/Resources/Docs/User/zh-TW/index.md) · [Audio](../../../../Modules/Multimedia/VeroScriptAudio/Resources/Docs/User/zh-TW/index.md) · [Image](../../../../Modules/Multimedia/VeroScriptImage/Resources/Docs/User/zh-TW/index.md) · [Font](../../../../Modules/Multimedia/VeroScriptFont/Resources/Docs/User/zh-TW/index.md) · [Gui](../../../../Modules/Multimedia/VeroScriptGui/Resources/Docs/User/zh-TW/index.md) · [Sdl3](../../../../Modules/Multimedia/Backend/VeroScriptSdl3/Resources/Docs/User/zh-TW/index.md) · [Stb](../../../../Modules/Multimedia/Backend/VeroScriptStb/Resources/Docs/User/zh-TW/index.md) · [FontBackend](../../../../Modules/Multimedia/Backend/VeroScriptFontBackend/Resources/Docs/User/zh-TW/index.md) · [RmlUi](../../../../Modules/Multimedia/Backend/VeroScriptRmlUi/Resources/Docs/User/zh-TW/index.md) · [Media](../../../../Modules/Multimedia/VeroScriptMedia/Resources/Docs/User/zh-TW/index.md) · [MediaGStreamer](../../../../Modules/Multimedia/Backend/VeroScriptMediaGStreamer/Resources/Docs/User/zh-TW/index.md) · [CEF](../../../../Modules/Multimedia/VeroScriptCEF/Resources/Docs/User/zh-TW/index.md) · [WebView](../../../../Modules/Multimedia/VeroScriptWebView/Resources/Docs/User/zh-TW/index.md) · [WebViewBackend](../../../../Modules/Multimedia/Backend/VeroScriptWebViewBackend/Resources/Docs/User/zh-TW/index.md) · [GuiMedia](../../../../Modules/Multimedia/VeroScriptGuiMedia/Resources/Docs/User/zh-TW/index.md) · [GuiCEF](../../../../Modules/Multimedia/VeroScriptGuiCEF/Resources/Docs/User/zh-TW/index.md) · [GuiWebView](../../../../Modules/Multimedia/VeroScriptGuiWebView/Resources/Docs/User/zh-TW/index.md) |

[第三方聲明與原始授權](../../../Licenses/README.md)

<!-- docs-navigation -->

---

[使用者文件](index.md)

語言: [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](index.md)
