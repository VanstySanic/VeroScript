# 工具鏈

VeroScript 工具鏈涵蓋腳本檢查與執行、套件建置、除錯、AOT 產生、繫結目錄、宿主整合，以及面向不同宿主環境的 SDK。

## 文件目錄

- [範例索引](../../../../../VeroScript/Resources/Docs/User/zh-TW/examples.md)
- [C++ SDK](../../../../../Extensions/Language/Cpp/Resources/Docs/User/zh-TW/index.md)：原生嵌入、宿主繫結、AOT，以及 C++ 宣告與轉換工具。
- [命令列工具](../../../../../VeroScriptCli/Resources/Docs/User/zh-TW/index.md)
- [套件與發佈](../../../../../VeroScriptCli/Resources/Docs/User/zh-TW/packages.md)
- [除錯](../../../../../VeroScriptTooling/Resources/Docs/User/zh-TW/debugging.md)
- [Tooling 模組](../../../../../VeroScriptTooling/Resources/Docs/User/zh-TW/index.md)：分析器、格式化、LSP、工作區查詢和 DAP。
- [語言伺服器](../../../../../VeroScriptTooling/Resources/Docs/User/zh-TW/lsp.md)：傳輸、生命週期、能力、同步、設定和在地化。
- [WebAssembly/WASM SDK](../../../../../Extensions/Platform/WebAssembly/Resources/Docs/User/zh-TW/index.md)
- [Python SDK](../../../../../Extensions/Language/Python/Resources/Docs/User/zh-TW/index.md)
- [C# SDK](../../../../../Extensions/Language/CSharp/Resources/Docs/User/zh-TW/index.md)
- [Java SDK](../../../../../Extensions/Language/Java/Resources/Docs/User/zh-TW/index.md)：桌面 JVM（JDK 17+）JNI 工作階段、值、宿主繫結、套件、反射及 Java 原始碼工具。
- [語言配接模組](source-adapters.md)：JavaScript、TypeScript、Lua、Rust 和 Visual Basic 的桌面與行動端宿主配接器及原始碼工具。
- [Interop SDK](../../../../../VeroScriptInterop/Resources/Docs/User/zh-TW/index.md)
- 行動端嵌入：[Mobile](../../../../../Extensions/Platform/Mobile/VeroScriptMobile/Resources/Docs/User/zh-TW/index.md)、[Android](../../../../../Extensions/Platform/Mobile/VeroScriptAndroid/Resources/Docs/User/zh-TW/index.md) 與 [iOS](../../../../../Extensions/Platform/Mobile/VeroScriptIOS/Resources/Docs/User/zh-TW/index.md) 原生嵌入工作階段和執行器。
- 執行引擎：[位元組碼 VM](../../../../../Modules/Execution/VeroScriptBytecodeVm/Resources/Docs/User/zh-TW/index.md) 與 [AsmJit](../../../../../Modules/Execution/VeroScriptAsmJit/Resources/Docs/User/zh-TW/index.md) 執行階段後端。
- 套件與應用程式：[Application](../../../../../VeroScriptApplication/Resources/Docs/User/zh-TW/index.md)、[Build](../../../../../VeroScriptBuild/Resources/Docs/User/zh-TW/index.md)、[PackageManager](../../../../../VeroScriptPackageManager/Resources/Docs/User/zh-TW/index.md) 與 [Installer](../../../../../VeroScriptInstaller/Resources/Docs/User/zh-TW/index.md)。
- [診斷在地化](../../../../../VeroScript/Resources/Docs/User/zh-TW/localization.md)

工具鏈命令應與語言版本保持相容。用 `veroscript --version` 檢查已安裝版本；診斷語言可透過 `--lang` 或 `VERO_LANG` 選擇。

<!-- docs-navigation -->

---

[使用者文件](../index.md) · [VeroScript](../index.md)

語言: [en-US](../../en-US/toolchain/index.md) · [de-DE](../../de-DE/toolchain/index.md) · [es-ES](../../es-ES/toolchain/index.md) · [fr-FR](../../fr-FR/toolchain/index.md) · [it-IT](../../it-IT/toolchain/index.md) · [ja-JP](../../ja-JP/toolchain/index.md) · [ko-KR](../../ko-KR/toolchain/index.md) · [pt-BR](../../pt-BR/toolchain/index.md) · [ru-RU](../../ru-RU/toolchain/index.md) · [zh-CN](../../zh-CN/toolchain/index.md) · [zh-TW](index.md)
