# 语言适配模块

请在所用 VeroScript 版本的发行集合中选择与宿主操作系统和架构匹配的下载。原生嵌入时，按适配模块的要求准备同一发行版本的 [Interop SDK](../../../../../VeroScriptInterop/Resources/Docs/User/zh-CN/index.md) 和 [字节码 VM](../../../../../Modules/Execution/VeroScriptBytecodeVm/Resources/Docs/User/zh-CN/index.md)。[WebAssembly SDK](../../../../../Extensions/Platform/WebAssembly/Resources/Docs/User/zh-CN/index.md) 单独提供。

<a id="javascript"></a>

## JavaScript

使用 Node.js 18 或更高版本。选择与 Node.js 进程匹配的 `veroscript` npm 归档，用 `npm install` 安装下载的文件。包内包含 Node-API 8 原生模块及配套的 Interop 库。从 `veroscript` 导入 `Session` 后，可调用 `loadSource`、`run` 和 `close`。

使用 `veroscript/tools` 或 `veroscript-js` 进行分析、转译及绑定生成。这三项功能使用 TypeScript 5.9.x 解析源码。AOT 使用宿主上的 `veroscript-js-aot`，也可通过 `veroscript-js aot` 的 `--compiler` 指定其路径。

`veroscript-js transpile` 默认使用原生 SDK 校验输出。只转换源码时使用 `--no-check`。`bindgen --catalog` 同样需要原生 SDK。

在 Android（API 26+、`arm64-v8a` / `x86_64`、16 KiB 页对齐）和 iOS（15.1+、`arm64` 真机及 `arm64` / `x86_64` 模拟器）上进行移动端嵌入时，安装共享的 React Native 0.76+ Turbo Native Module（JSI）包 `veroscript-react-native`（`VeroScriptJavaScriptMobile`，基于 Bytecode VM 后端）。该归档随包提供 `dist/index.cjs`、`dist/index.mjs` 与 `dist/index.d.ts` 类型声明，严格区分 `bytes`（`Uint8Array`）与 `string` 往返（覆盖空字节数组、NUL/高位字节及类 Base64 文本），并在 React Native 实例销毁或重载时安全清理原生会话与回调（`SDK-01`）。Android 端通过 Gradle 属性 `veroscriptInteropSdkDir` 或环境变量 `VEROSCRIPT_MOBILE_SDK_DIR` 指向配套移动 Interop SDK；iOS 端通过 `VeroScriptReactNative.podspec` 完成原生注册与 Interop 链接。移动端目前仍为实验性支持。

<a id="typescript"></a>

## TypeScript

使用 Node.js 18.3 或更高版本，安装可移植的 `veroscript-typescript` npm 归档。在桌面端嵌入脚本时，另安装与宿主匹配的同一发行版本的原生 `veroscript` npm 归档。在 Android 和 iOS 移动端嵌入时，直接使用 `veroscript-react-native` 自带的 TypeScript 声明（`dist/index.d.ts`）；桌面 `veroscript-typescript` Node 工具作为独立可选工具使用。前端、转译器和绑定生成器入口可独立于原生运行时使用。Node.js 项目使用 `NodeNext` 模块解析。

`vs-typescript aot` 接收 `.vs` 输入，通过 `--generator` 指定宿主上的 `VeroScriptTypeScriptAot` 可执行文件。如发行集合中提供了适用宿主的 TypeScript Tools 归档，请从中取得该工具。

宿主声明使用 TypeScript 5.0 语法。

<a id="lua"></a>

## Lua

解压与宿主匹配的 Lua SDK，使用带 64 位有符号整数及双精度浮点数的 PUC Lua 5.4。将 `share/lua/5.4/?.lua` 加入 `LUA_PATH`，将原生模块匹配路径（如 `lib/lua/5.4/?.dll` 或 `lib/lua/5.4/?.so`）加入 `LUA_CPATH`，再用 `require("veroscript")` 加载。Windows 上请使用 SDK 随附的 `bin/VeroScriptLuaInterpreter.exe`，让解释器与模块使用同一个 Lua DLL。

在 Android（API 26+、`arm64-v8a` / `x86_64`，链接附加 `-Wl,-z,max-page-size=16384` 满足 16 KiB ELF 页对齐）和 iOS（15.0+、`arm64` 真机及 `arm64` / `x86_64` 模拟器）上进行移动端嵌入时，直接消费已登记的平台 `VeroScriptLuaMobileSDK` 归档，通过 `find_package(VeroScriptLua CONFIG REQUIRED)`（同时支持 bundled Lua 5.4 与可重定位外部 PUC Lua 5.4 安装，`SDK-03`）链接 `VeroScript::VeroScriptLua`，并通过 `luaL_requiref(L, "veroscript", luaopen_veroscript, 0)` 或 `veroscript_lua_register_module(L, stdlib_dir, localization_dir)` 注册到每个 `lua_State*`。从源码静态构建（`-DVEROSCRIPT_LUA_STATIC=ON`）见开发指南。

用 `lua "<sdk>/share/lua/5.4/vs-lua.lua"` 执行 `check`、`transpile` 或 `bindgen` 处理 Lua 源码。这些工具使用 Lua 5.4。CMake AOT 辅助工具另需匹配的 VeroScript CLI，生成的原生产物需要 C++ 编译器。

<a id="rust"></a>

## Rust

使用 Rust 1.85 或更高版本。解压可移植的 Cargo SDK，将 `VeroScriptRust` 作为路径依赖。准备配套的原生 Interop SDK，通过 `VEROSCRIPT_INTEROP_LIB_DIR` 指定原生库目录，也可用 `VEROSCRIPT_INTEROP_STATIC_ARCHIVE` 选择具体静态库。独立 `.crate` 文件采用 Cargo 注册表的归档格式。

在 Android（`aarch64-linux-android` / `arm64-v8a`、`x86_64-linux-android` / `x86_64`，API 26+）和 iOS（`aarch64-apple-ios`、`aarch64-apple-ios-sim`、`x86_64-apple-ios`，iOS 15.0+）上使用 Bytecode VM 后端进行移动端嵌入时，将 `VEROSCRIPT_MOBILE_SDK_DIR` 指向解压后的移动端 Interop SDK 目录。`veroscript-sys` 会自动选择对应切片并链接完整静态闭包（`VeroScriptInterop`、`VeroScriptCpp`、`VeroScriptBytecodeVm`、`VeroScript`）及目标 C++ 运行时（Android 为 `c++_shared`，iOS 为 `c++`）。Android 上请随产物打包配套的 `libc++_shared.so`，链接时传入 `-Wl,-z,max-page-size=16384`，并保持 16 KiB ELF/ZIP 对齐。`MobileEmbedding` 示例 crate 位于源码树 `Extensions/Language/Rust/Resources/Examples/MobileEmbedding/Cargo.toml`（不包含在可移植 `.crate` 发行归档中）。

在解压后的 Cargo 工作区运行 `cargo --config .cargo/config.toml install --offline --locked --path VeroScriptRustTools`，即可安装 `veroscript-rust`。它可以检查 Rust 源码、生成绑定或转译受支持的 Rust 源码。`aot` 命令还需要宿主的 `--generator` 和部署目标 `--target`。

<a id="visual-basic"></a>

## Visual Basic

从发行 NuGet 包中添加 `VeroScript.VisualBasic`，并在包源中提供配套的四 TFM 统一 `VeroScript.CSharp` 包（`net8.0`、`net9.0`、`net10.0-android`、`net10.0-ios`）。打包后的库同时面向桌面端（`.NET 8` 与 `.NET 9`）和移动端（`net10.0-android` 对应 Android API 26+ `arm64-v8a` / `x86_64`，`net10.0-ios` 对应 iOS 15.0+ `arm64` 真机与模拟器），使用 Interop ABI `0x00000102`；移动端示例工程位于 `Extensions/Language/VisualBasic/Resources/Examples/MobileLibrary/MobileLibrary.vbproj`。桌面端请使用配套的原生 Interop SDK，必要时用 `VEROSCRIPT_INTEROP_LIBRARY` 指定库的绝对路径。嵌入示例接受兼容 VM 库作为第一个参数。

将 `VeroScript.VisualBasicTools` NuGet 包安装为 .NET 工具，即可使用 `vs-vb` 的 `analyze`、`bind`、`transpile` 和 `aot`。AOT 通过 `--runtime` 选择配套的 Runtime 可执行文件。生成工程默认面向 `net8.0`。宿主工程需要其他兼容框架时，用 `--target-framework` 显式选择。

<a id="java"></a>

## Java

使用 JDK 17 及以上版本（`--release 17`）。按目标桌面平台（`win-x64`、`win-x86`、`win-arm64`、`linux-x64`、`linux-arm64`、`macos-x64`、`macos-arm64`）解压桌面 Java SDK 归档，并部署通用 JAR 与对应平台的原生分类器 JAR（或显式提供同版本 Interop `0x00000102` 与 Bytecode VM 原生库）。主机工具归档 `VeroScriptJavaTools` 提供前端、BindGen、转译器与 AOT 代码生成器。桌面 Java SDK 不纳入移动端发行；Android 请使用专属的 [Android SDK](../../../../../Extensions/Platform/Mobile/VeroScriptAndroid/Resources/Docs/User/zh-CN/index.md)，iOS 无 JVM 运行时。详见 [Java SDK 指南](../../../../../Extensions/Language/Java/Resources/Docs/User/zh-CN/index.md)。

<!-- docs-navigation -->

---

[en-US](../../en-US/toolchain/source-adapters.md) · [de-DE](../../de-DE/toolchain/source-adapters.md) · [es-ES](../../es-ES/toolchain/source-adapters.md) · [fr-FR](../../fr-FR/toolchain/source-adapters.md) · [it-IT](../../it-IT/toolchain/source-adapters.md) · [ja-JP](../../ja-JP/toolchain/source-adapters.md) · [ko-KR](../../ko-KR/toolchain/source-adapters.md) · [pt-BR](../../pt-BR/toolchain/source-adapters.md) · [ru-RU](../../ru-RU/toolchain/source-adapters.md) · [zh-CN](source-adapters.md) · [zh-TW](../../zh-TW/toolchain/source-adapters.md)
