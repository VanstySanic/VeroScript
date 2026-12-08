# 語言配接模組

請從所用 VeroScript 版本的發行集合選擇符合宿主作業系統與架構的下載。原生嵌入時，依配接模組的需求準備同一發行版本的 [Interop SDK](../../../../../VeroScriptInterop/Resources/Docs/User/zh-TW/index.md) 和[位元組碼 VM](../../../../../Modules/Execution/VeroScriptBytecodeVm/Resources/Docs/User/zh-TW/index.md)。[WebAssembly SDK](../../../../../Extensions/Platform/WebAssembly/Resources/Docs/User/zh-TW/index.md) 另行提供。

<a id="javascript"></a>

## JavaScript

使用 Node.js 18 或更新版本。選擇符合 Node.js 行程的 `veroscript` npm 封存檔，以 `npm install` 安裝下載的檔案。套件內含 Node-API 8 原生模組及相符的 Interop 程式庫。從 `veroscript` 匯入 `Session` 後可使用 `loadSource`、`run` 與 `close`。

可用 `veroscript/tools` 或 `veroscript-js` 分析、轉譯及產生繫結。這三項工具使用 TypeScript 5.9.x 剖析原始碼。AOT 使用宿主上的 `veroscript-js-aot`，也可透過 `veroscript-js aot` 的 `--compiler` 指定路徑。

`veroscript-js transpile` 預設使用原生 SDK 驗證輸出。僅轉換原始碼時使用 `--no-check`。`bindgen --catalog` 也需要原生 SDK。

<a id="typescript"></a>

## TypeScript

使用 Node.js 18.3 或更新版本，安裝可攜的 `veroscript-typescript` npm 封存檔。嵌入指令碼時，另安裝符合宿主且發行版本相同的原生 `veroscript` npm 封存檔。前端、轉譯器和繫結產生器可獨立於原生模組使用。Node.js 專案使用 `NodeNext` 模組解析。

`vs-typescript aot` 接受 `.vs` 輸入，以 `--generator` 指定宿主上的 `VeroScriptTypeScriptAot` 執行檔。若發行集合提供適用宿主的 TypeScript Tools 封存檔，可從中取得此工具。

宿主宣告使用 TypeScript 5.0 語法。

<a id="lua"></a>

## Lua

解壓縮符合宿主的 Lua SDK，使用具備 64 位元有號整數和雙精度浮點數的 PUC Lua 5.4。將 `share/lua/5.4/?.lua` 加入 `LUA_PATH`，將原生模組比對路徑（例如 `lib/lua/5.4/?.dll` 或 `lib/lua/5.4/?.so`）加入 `LUA_CPATH`，再以 `require("veroscript")` 載入。在 Windows 請使用 SDK 隨附的 `bin/VeroScriptLuaInterpreter.exe`，讓直譯器與模組使用相同的 Lua DLL。

以 `lua "<sdk>/share/lua/5.4/vs-lua.lua"` 執行 `check`、`transpile` 或 `bindgen`，處理 Lua 原始碼。這些工具使用 Lua 5.4。CMake AOT 輔助工具另需相符的 VeroScript CLI，產生的原生程式碼需要 C++ 編譯器。

<a id="rust"></a>

## Rust

使用 Rust 1.85 或更新版本。解壓縮可攜的 Cargo SDK，將 `VeroScriptRust` 作為路徑相依項目。準備相符的原生 Interop SDK，以 `VEROSCRIPT_INTEROP_LIB_DIR` 指定原生程式庫目錄，或用 `VEROSCRIPT_INTEROP_STATIC_ARCHIVE` 選取特定靜態程式庫。個別 `.crate` 檔案採用 Cargo 登錄檔的封存格式。

在解壓縮的 Cargo 工作區執行 `cargo --config .cargo/config.toml install --offline --locked --path VeroScriptRustTools` 可安裝 `veroscript-rust`。它能檢查 Rust 原始碼、產生繫結或轉譯支援的 Rust 原始碼。`aot` 命令另需宿主的 `--generator` 和部署目標 `--target`。

<a id="visual-basic"></a>

## Visual Basic

從發行 NuGet 套件添加 `VeroScript.VisualBasic`，並在套件來源中提供相符的 `VeroScript.CSharp`。桌面程式庫以 .NET 8 和 9 為目標。請使用相符的原生 Interop SDK，必要時以 `VEROSCRIPT_INTEROP_LIBRARY` 指定程式庫的絕對路徑。嵌入範例可將相容 VM 程式庫當作第一個引數。

將 `VeroScript.VisualBasicTools` NuGet 套件安裝為 .NET 工具，即可使用 `vs-vb` 的 `analyze`、`bind`、`transpile` 和 `aot`。AOT 使用 `--runtime` 選擇相符的 Runtime 執行檔。產生的專案預設使用 `net8.0`。宿主專案需要其他相容架構時，請使用 `--target-framework`。

<!-- docs-navigation -->

---

[en-US](../../en-US/toolchain/source-adapters.md) · [fr-FR](../../fr-FR/toolchain/source-adapters.md) · [ja-JP](../../ja-JP/toolchain/source-adapters.md) · [ko-KR](../../ko-KR/toolchain/source-adapters.md) · [zh-CN](../../zh-CN/toolchain/source-adapters.md) · [zh-TW](source-adapters.md)
