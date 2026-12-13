# 語言配接模組

請從所用 VeroScript 版本的發行集合選擇符合宿主作業系統與架構的下載。原生嵌入時，依配接模組的需求準備同一發行版本的 [Interop SDK](../../../../../VeroScriptInterop/Resources/Docs/User/zh-TW/index.md) 和[位元組碼 VM](../../../../../Modules/Execution/VeroScriptBytecodeVm/Resources/Docs/User/zh-TW/index.md)。[WebAssembly SDK](../../../../../Extensions/Platform/WebAssembly/Resources/Docs/User/zh-TW/index.md) 另行提供。

<a id="javascript"></a>

## JavaScript

使用 Node.js 18 或更新版本。選擇符合 Node.js 行程的 `veroscript` npm 封存檔，以 `npm install` 安裝下載的檔案。套件內含 Node-API 8 原生模組及相符的 Interop 程式庫。從 `veroscript` 匯入 `Session` 後可使用 `loadSource`、`run` 與 `close`。

可用 `veroscript/tools` 或 `veroscript-js` 分析、轉譯及產生繫結。這三項工具使用 TypeScript 5.9.x 剖析原始碼。AOT 使用宿主上的 `veroscript-js-aot`，也可透過 `veroscript-js aot` 的 `--compiler` 指定路徑。

`veroscript-js transpile` 預設使用原生 SDK 驗證輸出。僅轉換原始碼時使用 `--no-check`。`bindgen --catalog` 也需要原生 SDK。

在 Android（API 26+、`arm64-v8a` / `x86_64`、16 KiB 頁對齊）與 iOS（15.1+、`arm64` 實機與 `arm64` / `x86_64` 模擬器）進行行動端嵌入時，安裝共用的 React Native 0.76+ Turbo Native Module（JSI）套件 `veroscript-react-native`（`VeroScriptJavaScriptMobile`，基於 Bytecode VM 後端）。該封存檔隨包提供 `dist/index.cjs`、`dist/index.mjs` 與 `dist/index.d.ts` 型別宣告，嚴格區分 `bytes`（`Uint8Array`）與 `string` 往返（涵蓋空位元組陣列、NUL/高位位元組及類 Base64 文字），並於 React Native 實例銷毀或重載時安全釋放原生工作階段與回呼（`SDK-01`）。Android 端透過 Gradle 屬性 `veroscriptInteropSdkDir` 或環境變數 `VEROSCRIPT_MOBILE_SDK_DIR` 指向相符行動 Interop SDK；iOS 端透過 `VeroScriptReactNative.podspec` 完成原生註冊與 Interop 連結。行動端目前仍為實驗性支援。

<a id="typescript"></a>

## TypeScript

使用 Node.js 18.3 或更新版本，安裝可攜的 `veroscript-typescript` npm 封存檔。在桌面端嵌入指令碼時，另安裝符合宿主且發行版本相同的原生 `veroscript` npm 封存檔。在 Android 與 iOS 行動端嵌入時，直接使用 `veroscript-react-native` 隨附的 TypeScript 宣告（`dist/index.d.ts`）；桌面 `veroscript-typescript` Node 工具作為獨立可選工具使用。前端、轉譯器和繫結產生器可獨立於原生執行環境使用。Node.js 專案使用 `NodeNext` 模組解析。

`vs-typescript aot` 接受 `.vs` 輸入，以 `--generator` 指定宿主上的 `VeroScriptTypeScriptAot` 執行檔。若發行集合提供適用宿主的 TypeScript Tools 封存檔，可從中取得此工具。

宿主宣告使用 TypeScript 5.0 語法。

<a id="lua"></a>

## Lua

解壓縮符合宿主的 Lua SDK，使用具備 64 位元有號整數和雙精度浮點數的 PUC Lua 5.4。將 `share/lua/5.4/?.lua` 加入 `LUA_PATH`，將原生模組比對路徑（例如 `lib/lua/5.4/?.dll` 或 `lib/lua/5.4/?.so`）加入 `LUA_CPATH`，再以 `require("veroscript")` 載入。在 Windows 請使用 SDK 隨附的 `bin/VeroScriptLuaInterpreter.exe`，讓直譯器與模組使用相同的 Lua DLL。

在 Android（API 26+、`arm64-v8a` / `x86_64`，連結附加 `-Wl,-z,max-page-size=16384` 滿足 16 KiB ELF 頁對齊）與 iOS（15.0+、`arm64` 實機與 `arm64` / `x86_64` 模擬器）進行行動端嵌入時，直接消費已登記的平台 `VeroScriptLuaMobileSDK` 封存檔，透過 `find_package(VeroScriptLua CONFIG REQUIRED)`（同時支援 bundled Lua 5.4 與可重定位外部 PUC Lua 5.4 安裝，`SDK-03`）連結 `VeroScript::VeroScriptLua`，並透過 `luaL_requiref(L, "veroscript", luaopen_veroscript, 0)` 或 `veroscript_lua_register_module(L, stdlib_dir, localization_dir)` 註冊至每個 `lua_State*`。自原始碼靜態建置（`-DVEROSCRIPT_LUA_STATIC=ON`）見開發指南。

以 `lua "<sdk>/share/lua/5.4/vs-lua.lua"` 執行 `check`、`transpile` 或 `bindgen`，處理 Lua 原始碼。這些工具使用 Lua 5.4。CMake AOT 輔助工具另需相符的 VeroScript CLI，產生的原生程式碼需要 C++ 編譯器。

<a id="rust"></a>

## Rust

使用 Rust 1.85 或更新版本。解壓縮可攜的 Cargo SDK，將 `VeroScriptRust` 作為路徑相依項目。準備相符的原生 Interop SDK，以 `VEROSCRIPT_INTEROP_LIB_DIR` 指定原生程式庫目錄，或用 `VEROSCRIPT_INTEROP_STATIC_ARCHIVE` 選取特定靜態程式庫。個別 `.crate` 檔案採用 Cargo 登錄檔的封存格式。

在 Android（`aarch64-linux-android` / `arm64-v8a`、`x86_64-linux-android` / `x86_64`，API 26+）與 iOS（`aarch64-apple-ios`、`aarch64-apple-ios-sim`、`x86_64-apple-ios`，iOS 15.0+）上以 Bytecode VM 後端進行行動端嵌入時，請將 `VEROSCRIPT_MOBILE_SDK_DIR` 設為解壓縮後的行動端 Interop SDK 目錄。`veroscript-sys` 會自動選取對應切片並連結完整靜態閉包（`VeroScriptInterop`、`VeroScriptCpp`、`VeroScriptBytecodeVm`、`VeroScript`）與目標 C++ 執行環境（Android 為 `c++_shared`，iOS 為 `c++`）。Android 上請一併封裝相符的 `libc++_shared.so`，連結時傳入 `-Wl,-z,max-page-size=16384`，並保持 16 KiB ELF/ZIP 對齊。`MobileEmbedding` 範例 crate 位於原始碼樹 `Extensions/Language/Rust/Resources/Examples/MobileEmbedding/Cargo.toml`（不包含於可攜 `.crate` 發行封存檔中）。

在解壓縮的 Cargo 工作區執行 `cargo --config .cargo/config.toml install --offline --locked --path VeroScriptRustTools` 可安裝 `veroscript-rust`。它能檢查 Rust 原始碼、產生繫結或轉譯支援的 Rust 原始碼。`aot` 命令另需宿主的 `--generator` 和部署目標 `--target`。

<a id="visual-basic"></a>

## Visual Basic

從發行 NuGet 套件添加 `VeroScript.VisualBasic`，並在套件來源中提供相符的四 TFM 統一 `VeroScript.CSharp` 套件（`net8.0`、`net9.0`、`net10.0-android`、`net10.0-ios`）。封裝後的程式庫同時以桌面端（`.NET 8` 與 `.NET 9`）及行動端（`net10.0-android` 對應 Android API 26+ `arm64-v8a` / `x86_64`，`net10.0-ios` 對應 iOS 15.0+ `arm64` 實機與模擬器）為目標，使用 Interop ABI `0x00000102`；行動端範例專案位於 `Extensions/Language/VisualBasic/Resources/Examples/MobileLibrary/MobileLibrary.vbproj`。桌面端請使用相符的原生 Interop SDK，必要時以 `VEROSCRIPT_INTEROP_LIBRARY` 指定程式庫的絕對路徑。嵌入範例可將相容 VM 程式庫當作第一個引數。

將 `VeroScript.VisualBasicTools` NuGet 套件安裝為 .NET 工具，即可使用 `vs-vb` 的 `analyze`、`bind`、`transpile` 和 `aot`。AOT 使用 `--runtime` 選擇相符的 Runtime 執行檔。產生的專案預設使用 `net8.0`。宿主專案需要其他相容架構時，請使用 `--target-framework`。

<a id="java"></a>

## Java

使用 JDK 17 及以上版本（`--release 17`）。依目標桌面平台（`win-x64`、`win-x86`、`win-arm64`、`linux-x64`、`linux-arm64`、`macos-x64`、`macos-arm64`）解壓縮桌面 Java SDK 封存檔，並部署共用 JAR 與對應平台的原生分類器 JAR（或明確提供同版本 Interop `0x00000102` 與 Bytecode VM 原生程式庫）。主機工具封存檔 `VeroScriptJavaTools` 提供前端、BindGen、轉譯器與 AOT 程式碼產生器。桌面 Java SDK 不納入行動端發行；Android 請使用專屬的 [Android SDK](../../../../../Extensions/Platform/Mobile/VeroScriptAndroid/Resources/Docs/User/zh-TW/index.md)，iOS 無 JVM 執行環境。詳見 [Java SDK 指南](../../../../../Extensions/Language/Java/Resources/Docs/User/zh-TW/index.md)。

<!-- docs-navigation -->

---

[en-US](../../en-US/toolchain/source-adapters.md) · [de-DE](../../de-DE/toolchain/source-adapters.md) · [es-ES](../../es-ES/toolchain/source-adapters.md) · [fr-FR](../../fr-FR/toolchain/source-adapters.md) · [it-IT](../../it-IT/toolchain/source-adapters.md) · [ja-JP](../../ja-JP/toolchain/source-adapters.md) · [ko-KR](../../ko-KR/toolchain/source-adapters.md) · [pt-BR](../../pt-BR/toolchain/source-adapters.md) · [ru-RU](../../ru-RU/toolchain/source-adapters.md) · [zh-CN](../../zh-CN/toolchain/source-adapters.md) · [zh-TW](source-adapters.md)
