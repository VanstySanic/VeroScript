# 原始碼語言配接模組維護

以下入口用於建置 `Extensions/Language` 下的原始碼配接模組。[使用指南](../../User/zh-TW/toolchain/source-adapters.md)應與實際匯出的套件介面和 CLI 保持一致。發行登記、原始碼專案版本和生態套件版本分開核對。

<a id="javascript"></a>

## JavaScript

以 CMake 3.25 或更新版本、C++17 和相符的 Interop SDK 設定[原生模組](../../../../Extensions/Language/JavaScript/VeroScriptJavaScript/CMakeLists.txt)，將 `VEROSCRIPT_NODE_INCLUDE_DIR` 指向 Node.js 標頭。Windows 另需透過 `VEROSCRIPT_NODE_LIBRARY` 指定符合目標 Node 架構的匯入程式庫。載入時會檢查 Interop ABI 與最低執行階段版本。使用同層的 [VeroScriptJavaScriptAot](../../../../Extensions/Language/JavaScript/VeroScriptJavaScriptAot/CMakeLists.txt) 專案搭配 Core 建置宿主 AOT 編譯器。透過 `VEROSCRIPT_JAVASCRIPT_AOT_COMPILER` 指定後，可與原生模組一起封裝。

對於 React Native 0.76+ 行動端建置（JavaScript 與 TypeScript 共用的 `veroscript-react-native`：Android API 26+ `arm64-v8a` / `x86_64` 且符合 16 KiB 頁對齊，iOS 15.1+ `arm64` 實機與 `arm64` / `x86_64` 模擬器），請於 [VeroScriptJavaScriptMobile](../../../../Extensions/Language/JavaScript/VeroScriptJavaScriptMobile/README.md) 針對相符的行動端 Interop SDK 與 Bytecode VM 後端建置並驗證純 C++ Turbo Native Module（JSI）。

<a id="typescript"></a>

## TypeScript

[套件資訊清單](../../../../Extensions/Language/TypeScript/package.json)分別登記宿主、前端、轉譯、繫結產生和 AOT 的匯出介面。清單中的 TypeScript 相依項目供原始碼工具使用。原生宿主入口會檢查 JavaScript SDK 版本和功能。使用 CMake 3.25 或更新版本、C++17 和 Core SDK 0.7.1 或更新版本，在宿主上建置 [AOT 產生器](../../../../Extensions/Language/TypeScript/VeroScriptTypeScriptAot/CMakeLists.txt)。AOT 原始碼位於產生器的 `Private` 目錄。

<a id="lua"></a>

## Lua

以 CMake 3.25 或更新版本、C++17、PUC Lua 5.4 開發檔案及 `CMAKE_PREFIX_PATH` 中相符的 Interop SDK 設定 [VeroScriptLua](../../../../Extensions/Language/Lua/VeroScriptLua/CMakeLists.txt)。Windows 可將 `VEROSCRIPT_LUA_SOURCE_DIR` 指向 PUC Lua 5.4 的 `src` 目錄，使解譯器和 Lua DLL 一併建置並透過 `VeroScriptLua` 元件安裝。安裝原始碼工具及 AOT CMake 輔助檔時，保留公開的 `vs-lua.lua` 和 `veroscript_tools` 配置。

此元件會將 Lua 授權聲明安裝至 `share/licenses/VeroScriptLua`。

對於 Android（API 26+、`arm64-v8a` / `x86_64`）與 iOS（15.0+、`arm64` 實機及 `arm64` / `x86_64` 模擬器）行動端建置，請以 `-DVEROSCRIPT_LUA_STATIC=ON`、`-DVEROSCRIPT_LUA_SOURCE_DIR=<lua-5.4-src>`（或相符的目標 Lua 5.4 程式庫）與 `-DCMAKE_PREFIX_PATH=<VeroScriptInteropMobileSDK>` 設定 `VeroScriptLua`，並透過 `Extensions/Language/Lua/Resources/Examples/MobileEmbedding` 驗證行動端靜態整合與 Android 16 KiB ELF 頁對齊（`-Wl,-z,max-page-size=16384`）。

<a id="rust"></a>

## Rust

[Cargo 工作區](../../../../Extensions/Language/Rust/Cargo.toml)使用 2024 edition，需 Rust 1.85 或更新版本。其 CMake 入口需要 CMake 3.26 或更新版本及共用 Interop SDK。用 `cargo build -p veroscript-rust-tools` 單獨建置原始碼工具。宿主的 [AOT 專案](../../../../Extensions/Language/Rust/VeroScriptRustAot/CMakeLists.txt)使用 `VEROSCRIPT_RUST_BUILD_AOT_GENERATOR=ON`。獨立設定時，加入相符宿主建置的 `VeroScript_DIR`、`VEROSCRIPT_RUST_CPP_AOT_LIBRARY` 和 `VEROSCRIPT_RUST_CPP_AOT_INCLUDE_DIR`。安裝 `VeroScriptRustAot` 元件後，用 `veroscript_add_rust_aot_archive` 編譯產生的程式碼，並維持目標、編譯器、C++ 標準、執行階段程式庫和建置身分與部署用的 Interop 相符。

設定 `VEROSCRIPT_RUST_TEST_CLI`、`VEROSCRIPT_RUST_STDLIB`、`VEROSCRIPT_RUST_TEST_VM` 和 `VEROSCRIPT_RUST_TEST_JIT`，驗證對應的選用整合路徑。

對於 Android（`aarch64-linux-android`、`x86_64-linux-android`）與 iOS（`aarch64-apple-ios`、`aarch64-apple-ios-sim`、`x86_64-apple-ios`）行動端建置，請將 `VEROSCRIPT_MOBILE_SDK_DIR` 指向解壓縮後的行動端 Interop SDK，由 `veroscript-sys` 驗證切片中繼資料並連結完整靜態閉包（`VeroScriptInterop`、`VeroScriptCpp`、`VeroScriptBytecodeVm`、`VeroScript`）及目標 C++ 執行階段（Android 使用附帶 `-Wl,-z,max-page-size=16384` 的 `c++_shared`，iOS 使用 `c++`）。使用 `Extensions/Language/Rust/Resources/Examples/MobileEmbedding` 驗證行動端連結。

<a id="visual-basic"></a>

## Visual Basic

使用[方案](../../../../Extensions/Language/VisualBasic/VeroScript.VisualBasic.slnx)和含有所需目標套件的 .NET SDK。桌面專案以 `net8.0` 和 `net9.0` 為目標，命令專案以 `net8.0` 為目標。設定 `VeroScriptSourceRoot` 可在同一原始碼樹中參考 C# 專案。否則依 `VeroScriptSdkVersion` 還原相符的 C# 套件。`VeroScriptIncludeMobile=true` 會為宿主專案增加 .NET 10 行動目標，需要相應工作負載與 C# 原生輸入。變更宿主相依項目或產生目標架構的選擇規則時，複核原始碼嵌入範例與 `Tests/Aot/VerifyHostFrameworks.ps1`。

<a id="java"></a>

## Java

使用 CMake 3.25+、C++17、JDK 17+（`--release 17`）及對應的 Core 與 Interop（`0x00000102`）目標設定 [VeroScriptJava](../../../../Extensions/Language/Java/CMakeLists.txt)，並啟用 `-Xcheck:jni` 執行 JNI 與 AOT 測試。`Java` 已於 `LANGUAGE_DISTRIBUTIONS` 登記為全倉第 40 項業務，並於 `MOBILE_EXCLUSIONS` 明確排除行動端。詳見 [維護 VeroScript Java](../../../../Extensions/Language/Java/Resources/Docs/Developer/zh-TW/index.md)。

<!-- docs-navigation -->

---

[en-US](../en-US/source-adapters.md) · [de-DE](../de-DE/source-adapters.md) · [es-ES](../es-ES/source-adapters.md) · [fr-FR](../fr-FR/source-adapters.md) · [it-IT](../it-IT/source-adapters.md) · [ja-JP](../ja-JP/source-adapters.md) · [ko-KR](../ko-KR/source-adapters.md) · [pt-BR](../pt-BR/source-adapters.md) · [ru-RU](../ru-RU/source-adapters.md) · [zh-CN](../zh-CN/source-adapters.md) · [zh-TW](source-adapters.md)
