# Core 0.2.1 發行導覽

本頁介紹 Core 0.2.1 原始碼及相關產品的變更。各產品分別管理版本和發行時程。升級前，請核對你使用的產品及目標平台對應的[下載項目](https://github.com/VanstySanic/VeroScript/releases)與發行資訊清單。下表記錄 Core 0.2.1 對應的各產品登記版本。

## 指令碼作者需要了解的變更

- 映射和集合支援以指令碼類別執行個體為鍵，包括有序和允許重複鍵的變體。同一執行個體的別名共用一個鍵，欄位相同的不同執行個體各有獨立的鍵。容器拒絕空參考和介面型別的鍵。請參閱[容器鍵規則](../../../../VeroScript/Resources/Docs/User/zh-TW/language-basics/containers.md)。
- 在 C++ Session 中啟用協程並選用支援的 VM 後，可用 `yield;`、`yield value;`、`await expression` 進行主機驅動的暫停。一般 CLI 和 Interop 執行呼叫仍為同步，`task.await()` 仍是阻塞呼叫。請參閱[語言規則](../../../../VeroScript/Resources/Docs/User/zh-TW/standard-library/concurrent.md#host-driven-coroutines)與 [C++ 主機教學](../../Tutorials/zh-TW/standard-library/09-concurrency-and-events.md#host-driven-coroutine-example)。
- 編譯階段處理器可用 `context.declarations(target, module, owner)` 篩選宣告，並以 `context.has_top_level_function(name)` 查詢目前模組是否有指定的最上層函式。請參閱[編譯擴充功能指南](../../../../VeroScript/Resources/Docs/User/zh-TW/standard-library/compiler.md)。

## 升級前

1. 為目標平台安裝彼此相容的工具、SDK 與原生後端。標頭檔與程式庫應來自同一次建置，架構和 C++ 執行階段組態也應相符。
2. 用配套工具鏈重新檢查 `.vs` 原始碼，重建 `.vsbc` 快取、`.vsapp` 應用程式和 `.vslib` 程式庫。重新產生要部署的 AOT 產物。這次發行對應的 Core 和位元組碼版本為 `0.2.1`，Interop 的 C ABI 和 WebAssembly 的 ABI 各自維持 `0.1.1`。請參閱[版本與相容性](../../../../VeroScript/Resources/Docs/User/zh-TW/language-reference/versioning.md)。

## 產品與工具

| 產品 | 登記版本 | 說明 |
| --- | --- | --- |
| Runtime | 0.2.1 | [CLI、偵錯與應用程式部署變更](runtime-0.2.1.md) |
| Core SDK | 0.2.1 | [宣告檢查與建置整合](../../../../VeroScript/Resources/Docs/Releases/zh-TW/0.2.1.md) |
| C++ SDK | 0.2.1 | [Session 協程、重新載入與主機值](../../../../Extensions/Language/Cpp/Resources/Docs/Releases/zh-TW/0.2.1.md) |
| Interop SDK | 0.2.1 | [C ABI、物件鍵與工作階段歸屬](../../../../VeroScriptInterop/Resources/Docs/Releases/zh-TW/0.2.1.md) |
| 位元組碼 VM | 0.2.1 | [暫停能力與後端選擇](../../../../Modules/Execution/VeroScriptBytecodeVm/Resources/Docs/Releases/zh-TW/0.2.1.md) |
| AsmJit | 0.2.1 | [原生執行與診斷](../../../../Modules/Execution/VeroScriptAsmJit/Resources/Docs/Releases/zh-TW/0.2.1.md) |
| C# SDK | 0.2.1 | [受控生命週期、NuGet 與 AOT 輸出](../../../../Extensions/Language/CSharp/Resources/Docs/Releases/zh-TW/0.2.1.md) |
| GUI | 0.2.1 | [標記匯入、畫面重用與動畫](../../../../Modules/Multimedia/VeroScriptGui/Resources/Docs/Releases/zh-TW/0.2.1.md) |
| RmlUi | 0.2.1 | [文字編輯與輸入處理](../../../../Modules/Multimedia/Backend/VeroScriptRmlUi/Resources/Docs/Releases/zh-TW/0.2.1.md) |
| Python SDK | 0.2.1 | [SDK 指南](../../../../Extensions/Language/Python/Resources/Docs/User/zh-TW/index.md)。原始碼會保護原生呼叫期間保留的值，並統一 [Python AOT](../../../../Extensions/Language/Python/Resources/Docs/User/zh-TW/aot.md) 的物件鍵行為。 |
| WebAssembly SDK | 0.2.1 | [SDK 指南](../../../../Extensions/Platform/WebAssembly/Resources/Docs/User/zh-TW/index.md)。結果 JSON 以 `U+FFFD` 取代無效的 UTF-8。載入器、Wasm、繫結與宣告應使用同一次建置的產物。 |
| VS Code 擴充功能 | 各 0.2.1 | [VeroScript](../../../../Extensions/Editor/VSCode/VeroScriptVSCode/CHANGELOG.md#021) 支援預備程式偵錯。VeroScript 與 [VeroScript GUI](../../../../Extensions/Editor/VSCode/VeroScriptGuiVSCode/CHANGELOG.md#021) 都能在沒有作用中工作區時執行絕對路徑工作。 |
| JetBrains 外掛程式 | 各 0.2.1 | [VeroScript](../../../../Extensions/Editor/JetBrains/VeroScriptJetBrains/Resources/Docs/User/zh-TW/index.md) 為相容主機提供預備程式偵錯。[VeroScript GUI](../../../../Extensions/Editor/JetBrains/VeroScriptGuiJetBrains/Resources/Docs/User/zh-TW/index.md) 改善了應用程式名稱驗證及診斷導覽。 |
| Resources | 0.2.1 | 獨立的 Resources 散發套件提供離線[使用者文件和教學](../../User/zh-TW/index.md)，並附帶指令碼範例。 |

請在目標平台的發行索引中確認可用產品，並核對每個套件記錄的相依版本、ABI 和建置身分。

請依需要查閱[安裝指南](../../../../VeroScriptInstaller/Resources/Docs/User/zh-TW/index.md)。選用模組有各自的發行項目和目標平台需求。Android 和 iOS 配接器的登記版本為 `0.2.1`。

---

[發行說明](index.md)

<!-- locale-navigation -->

[English](../en-US/core-0.2.1.md) · [Deutsch](../de-DE/core-0.2.1.md) · [Español](../es-ES/core-0.2.1.md) · [Français](../fr-FR/core-0.2.1.md) · [Italiano](../it-IT/core-0.2.1.md) · [日本語](../ja-JP/core-0.2.1.md) · [한국어](../ko-KR/core-0.2.1.md) · [Português](../pt-BR/core-0.2.1.md) · [Русский](../ru-RU/core-0.2.1.md) · [简体中文](../zh-CN/core-0.2.1.md) · **繁體中文**
