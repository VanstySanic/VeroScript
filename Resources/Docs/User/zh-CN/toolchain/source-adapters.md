# 语言适配模块

请在所用 VeroScript 版本的发行集合中选择与宿主操作系统和架构匹配的下载。原生嵌入时，按适配模块的要求准备同一发行版本的 [Interop SDK](../../../../../VeroScriptInterop/Resources/Docs/User/zh-CN/index.md) 和 [字节码 VM](../../../../../Modules/Execution/VeroScriptBytecodeVm/Resources/Docs/User/zh-CN/index.md)。[WebAssembly SDK](../../../../../Extensions/Platform/WebAssembly/Resources/Docs/User/zh-CN/index.md) 单独提供。

<a id="javascript"></a>

## JavaScript

使用 Node.js 18 或更高版本。选择与 Node.js 进程匹配的 `veroscript` npm 归档，用 `npm install` 安装下载的文件。包内包含 Node-API 8 原生模块及配套的 Interop 库。从 `veroscript` 导入 `Session` 后，可调用 `loadSource`、`run` 和 `close`。

使用 `veroscript/tools` 或 `veroscript-js` 进行分析、转译及绑定生成。这三项功能使用 TypeScript 5.9.x 解析源码。AOT 使用宿主上的 `veroscript-js-aot`，也可通过 `veroscript-js aot` 的 `--compiler` 指定其路径。

`veroscript-js transpile` 默认使用原生 SDK 校验输出。只转换源码时使用 `--no-check`。`bindgen --catalog` 同样需要原生 SDK。

<a id="typescript"></a>

## TypeScript

使用 Node.js 18.3 或更高版本，安装可移植的 `veroscript-typescript` npm 归档。嵌入脚本时，另安装与宿主匹配的同一发行版本的原生 `veroscript` npm 归档。前端、转译器和绑定生成器入口可独立于原生模块使用。Node.js 项目使用 `NodeNext` 模块解析。

`vs-typescript aot` 接收 `.vs` 输入，通过 `--generator` 指定宿主上的 `VeroScriptTypeScriptAot` 可执行文件。如发行集合中提供了适用宿主的 TypeScript Tools 归档，请从中取得该工具。

宿主声明使用 TypeScript 5.0 语法。

<a id="lua"></a>

## Lua

解压与宿主匹配的 Lua SDK，使用带 64 位有符号整数及双精度浮点数的 PUC Lua 5.4。将 `share/lua/5.4/?.lua` 加入 `LUA_PATH`，将原生模块匹配路径（如 `lib/lua/5.4/?.dll` 或 `lib/lua/5.4/?.so`）加入 `LUA_CPATH`，再用 `require("veroscript")` 加载。Windows 上请使用 SDK 随附的 `bin/VeroScriptLuaInterpreter.exe`，让解释器与模块使用同一个 Lua DLL。

用 `lua "<sdk>/share/lua/5.4/vs-lua.lua"` 执行 `check`、`transpile` 或 `bindgen` 处理 Lua 源码。这些工具使用 Lua 5.4。CMake AOT 辅助工具另需匹配的 VeroScript CLI，生成的原生产物需要 C++ 编译器。

<a id="rust"></a>

## Rust

使用 Rust 1.85 或更高版本。解压可移植的 Cargo SDK，将 `VeroScriptRust` 作为路径依赖。准备配套的原生 Interop SDK，通过 `VEROSCRIPT_INTEROP_LIB_DIR` 指定原生库目录，也可用 `VEROSCRIPT_INTEROP_STATIC_ARCHIVE` 选择具体静态库。独立 `.crate` 文件采用 Cargo 注册表的归档格式。

在解压后的 Cargo 工作区运行 `cargo --config .cargo/config.toml install --offline --locked --path VeroScriptRustTools`，即可安装 `veroscript-rust`。它可以检查 Rust 源码、生成绑定或转译受支持的 Rust 源码。`aot` 命令还需要宿主的 `--generator` 和部署目标 `--target`。

<a id="visual-basic"></a>

## Visual Basic

从发行 NuGet 包中添加 `VeroScript.VisualBasic`，并在包源中提供配套的 `VeroScript.CSharp`。桌面库面向 .NET 8 和 9。请使用配套的原生 Interop SDK，必要时用 `VEROSCRIPT_INTEROP_LIBRARY` 指定库的绝对路径。嵌入示例接受兼容 VM 库作为第一个参数。

将 `VeroScript.VisualBasicTools` NuGet 包安装为 .NET 工具，即可使用 `vs-vb` 的 `analyze`、`bind`、`transpile` 和 `aot`。AOT 通过 `--runtime` 选择配套的 Runtime 可执行文件。生成工程默认面向 `net8.0`。宿主工程需要其他兼容框架时，用 `--target-framework` 显式选择。

<!-- docs-navigation -->

---

[en-US](../../en-US/toolchain/source-adapters.md) · [fr-FR](../../fr-FR/toolchain/source-adapters.md) · [ja-JP](../../ja-JP/toolchain/source-adapters.md) · [ko-KR](../../ko-KR/toolchain/source-adapters.md) · [zh-CN](source-adapters.md) · [zh-TW](../../zh-TW/toolchain/source-adapters.md)
