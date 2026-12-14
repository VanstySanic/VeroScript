# 源码语言适配模块维护

以下入口用于构建 `Extensions/Language` 的源码适配模块。[使用指南](../../User/zh-CN/toolchain/source-adapters.md)应与实际导出的包接口和 CLI 保持一致。发行登记、源码工程版本和生态包版本分别核对。

<a id="javascript"></a>

## JavaScript

用 CMake 3.25 或更高版本、C++17 和配套 Interop SDK 配置[原生模块](../../../../Extensions/Language/JavaScript/VeroScriptJavaScript/CMakeLists.txt)，使 `VEROSCRIPT_NODE_INCLUDE_DIR` 指向 Node.js 头文件。Windows 还需通过 `VEROSCRIPT_NODE_LIBRARY` 提供与目标 Node 架构相符的导入库。加载时检查 Interop ABI 和最低运行时版本。通过同级 [VeroScriptJavaScriptAot](../../../../Extensions/Language/JavaScript/VeroScriptJavaScriptAot/CMakeLists.txt) 工程使用 Core 构建宿主 AOT 编译器。通过 `VEROSCRIPT_JAVASCRIPT_AOT_COMPILER` 指定该编译器，即可随原生模块一起打包。

对于 React Native 0.76+ 移动端构建（JavaScript 与 TypeScript 共用的 `veroscript-react-native`：Android API 26+ `arm64-v8a` / `x86_64` 且满足 16 KiB 页对齐，iOS 15.1+ `arm64` 真机与 `arm64` / `x86_64` 模拟器），请在 [VeroScriptJavaScriptMobile](../../../../Extensions/Language/JavaScript/VeroScriptJavaScriptMobile/README.md) 中针对配套移动端 Interop SDK 与 Bytecode VM 后端构建并验证纯 C++ Turbo Native Module（JSI）。

<a id="typescript"></a>

## TypeScript

[包清单](../../../../Extensions/Language/TypeScript/package.json)分别登记宿主、前端、转译、绑定生成和 AOT 出口。清单中的 TypeScript 依赖用于源码工具。原生宿主入口检查 JavaScript SDK 的版本与能力。使用 CMake 3.25 或更高版本、C++17 和 Core SDK 0.8.1 或更高版本，为宿主构建 [AOT 生成器](../../../../Extensions/Language/TypeScript/VeroScriptTypeScriptAot/CMakeLists.txt)。AOT 源文件位于生成器的 `Private` 目录。

<a id="lua"></a>

## Lua

使用 CMake 3.25 或更高版本、C++17、PUC Lua 5.4 开发文件和 `CMAKE_PREFIX_PATH` 中的配套 Interop SDK 配置 [VeroScriptLua](../../../../Extensions/Language/Lua/VeroScriptLua/CMakeLists.txt)。Windows 上可将 `VEROSCRIPT_LUA_SOURCE_DIR` 指向 PUC Lua 5.4 的 `src` 目录。这样可构建配套解释器与 Lua DLL，并通过 `VeroScriptLua` 组件一同安装。安装源码工具与 AOT CMake 辅助文件时，保留公开的 `vs-lua.lua` 和 `veroscript_tools` 布局。

该组件将 Lua 许可证声明安装到 `share/licenses/VeroScriptLua`。

对于 Android（API 26+、`arm64-v8a` / `x86_64`）与 iOS（15.0+、`arm64` 真机及 `arm64` / `x86_64` 模拟器）移动端构建，使用 `-DVEROSCRIPT_LUA_STATIC=ON`、`-DVEROSCRIPT_LUA_SOURCE_DIR=<lua-5.4-src>`（或匹配的目标 Lua 5.4 库）与 `-DCMAKE_PREFIX_PATH=<VeroScriptInteropMobileSDK>` 配置 `VeroScriptLua`，并通过 `Extensions/Language/Lua/Resources/Examples/MobileEmbedding` 验证移动端静态集成及 Android 16 KiB ELF 页对齐（`-Wl,-z,max-page-size=16384`）。

<a id="rust"></a>

## Rust

[Cargo 工作区](../../../../Extensions/Language/Rust/Cargo.toml)使用 2024 edition，需 Rust 1.85 或更高版本。其 CMake 入口要求 CMake 3.26 或更高版本与共享 Interop SDK。用 `cargo build -p veroscript-rust-tools` 单独构建源码工具。宿主 [AOT 工程](../../../../Extensions/Language/Rust/VeroScriptRustAot/CMakeLists.txt)使用 `VEROSCRIPT_RUST_BUILD_AOT_GENERATOR=ON`。独立配置时提供配套宿主构建的 `VeroScript_DIR`、`VEROSCRIPT_RUST_CPP_AOT_LIBRARY` 和 `VEROSCRIPT_RUST_CPP_AOT_INCLUDE_DIR`。安装 `VeroScriptRustAot` 组件后，使用 `veroscript_add_rust_aot_archive` 编译生成代码。确保目标、编译器、C++ 标准、运行库和构建身份与部署用的 Interop 一致。

设置 `VEROSCRIPT_RUST_TEST_CLI`、`VEROSCRIPT_RUST_STDLIB`、`VEROSCRIPT_RUST_TEST_VM` 和 `VEROSCRIPT_RUST_TEST_JIT`，验证对应的可选集成路径。

对于 Android（`aarch64-linux-android`、`x86_64-linux-android`）和 iOS（`aarch64-apple-ios`、`aarch64-apple-ios-sim`、`x86_64-apple-ios`）移动端构建，将 `VEROSCRIPT_MOBILE_SDK_DIR` 指向解压后的移动端 Interop SDK，由 `veroscript-sys` 校验切片元数据并链接完整静态闭包（`VeroScriptInterop`、`VeroScriptCpp`、`VeroScriptBytecodeVm`、`VeroScript`）及目标 C++ 运行时（Android 使用带 `-Wl,-z,max-page-size=16384` 的 `c++_shared`，iOS 使用 `c++`）。使用 `Extensions/Language/Rust/Resources/Examples/MobileEmbedding` 验证移动端链接。

<a id="visual-basic"></a>

## Visual Basic

使用[解决方案](../../../../Extensions/Language/VisualBasic/VeroScript.VisualBasic.slnx)和具备所需目标包的 .NET SDK。桌面工程面向 `net8.0`、`net9.0`，命令工程面向 `net8.0`。设置 `VeroScriptSourceRoot` 可在同一源码树中引用 C# 工程。否则按 `VeroScriptSdkVersion` 还原配套 C# 包。`VeroScriptIncludeMobile=true` 为宿主工程增加 .NET 10 移动目标，这些目标需要相应工作负载和配套 C# 原生输入。更改宿主依赖或生成目标框架的选择规则时，复核源码嵌入示例与 `Tests/Aot/VerifyHostFrameworks.ps1`。

<a id="java"></a>

## Java

使用 CMake 3.25+、C++17、JDK 17+（`--release 17`）及匹配的 Core 和 Interop（`0x00000102`）目标配置 [VeroScriptJava](../../../../Extensions/Language/Java/CMakeLists.txt)，并启用 `-Xcheck:jni` 运行 JNI 与 AOT 测试。`Java` 已在 `LANGUAGE_DISTRIBUTIONS` 中登记为全仓第 40 项业务，并在 `MOBILE_EXCLUSIONS` 中明确排除移动端。详见 [维护 VeroScript Java](../../../../Extensions/Language/Java/Resources/Docs/Developer/zh-CN/index.md)。

<!-- docs-navigation -->

---

[en-US](../en-US/source-adapters.md) · [de-DE](../de-DE/source-adapters.md) · [es-ES](../es-ES/source-adapters.md) · [fr-FR](../fr-FR/source-adapters.md) · [it-IT](../it-IT/source-adapters.md) · [ja-JP](../ja-JP/source-adapters.md) · [ko-KR](../ko-KR/source-adapters.md) · [pt-BR](../pt-BR/source-adapters.md) · [ru-RU](../ru-RU/source-adapters.md) · [zh-CN](source-adapters.md) · [zh-TW](../zh-TW/source-adapters.md)
