# Maintaining source language adapters

Use these entries for builds from `Extensions/Language`. Keep the [consumer guide](../../User/en-US/toolchain/source-adapters.md) aligned with the exported package and CLI interfaces. Product registration is independent of the source project and ecosystem package versions.

<a id="javascript"></a>

## JavaScript

Configure [the addon](../../../../Extensions/Language/JavaScript/VeroScriptJavaScript/CMakeLists.txt) with CMake 3.25 or later, C++17, a matching Interop SDK, and `VEROSCRIPT_NODE_INCLUDE_DIR` pointing to the Node.js headers. Windows also needs the import library in `VEROSCRIPT_NODE_LIBRARY` for the target Node architecture. The addon checks the Interop ABI and minimum runtime version when loaded. Build the host AOT compiler from the sibling [VeroScriptJavaScriptAot](../../../../Extensions/Language/JavaScript/VeroScriptJavaScriptAot/CMakeLists.txt) project against Core. Choose it with `VEROSCRIPT_JAVASCRIPT_AOT_COMPILER` to bundle it with the addon.

For React Native 0.76+ mobile builds (`veroscript-react-native`, shared by JavaScript and TypeScript on Android API 26+ `arm64-v8a` / `x86_64` with 16 KiB page alignment and iOS 15.1+ `arm64` device / `arm64` & `x86_64` simulator), build and verify the pure C++ Turbo Native Module (JSI) in [VeroScriptJavaScriptMobile](../../../../Extensions/Language/JavaScript/VeroScriptJavaScriptMobile/README.md) against the matching mobile Interop SDK and Bytecode VM backend.

<a id="typescript"></a>

## TypeScript

The [package manifest](../../../../Extensions/Language/TypeScript/package.json) owns the separate host, frontend, transpilation, binding-generation and AOT exports. Its declared TypeScript dependency handles source tooling. The native host import checks both JavaScript SDK version and capabilities. Build the [AOT generator](../../../../Extensions/Language/TypeScript/VeroScriptTypeScriptAot/CMakeLists.txt) on the host with CMake 3.25 or later, C++17 and Core SDK 0.7.1 or later. The AOT sources are in the generator's `Private` directory.

<a id="lua"></a>

## Lua

Configure [VeroScriptLua](../../../../Extensions/Language/Lua/VeroScriptLua/CMakeLists.txt) with CMake 3.25 or later, C++17, PUC Lua 5.4 development files and the matching Interop SDK on `CMAKE_PREFIX_PATH`. On Windows, configure `VEROSCRIPT_LUA_SOURCE_DIR` to the PUC Lua 5.4 `src` directory to build and install a matching interpreter and Lua DLL together in the `VeroScriptLua` component. Keep the public `vs-lua.lua` and `veroscript_tools` layout when installing the source tools and the AOT CMake helper.

The component installs the Lua license notice under `share/licenses/VeroScriptLua`.

For Android (API 26+, `arm64-v8a` / `x86_64`) and iOS (15.0+, `arm64` / simulator `arm64` & `x86_64`) mobile builds, configure `VeroScriptLua` with `-DVEROSCRIPT_LUA_STATIC=ON`, `-DVEROSCRIPT_LUA_SOURCE_DIR=<lua-5.4-src>` (or a matching target Lua 5.4 library), and `-DCMAKE_PREFIX_PATH=<VeroScriptInteropMobileSDK>`. Verify mobile static integration and Android 16 KiB ELF page alignment (`-Wl,-z,max-page-size=16384`) against `Extensions/Language/Lua/Resources/Examples/MobileEmbedding`.

<a id="rust"></a>

## Rust

The [Cargo workspace](../../../../Extensions/Language/Rust/Cargo.toml) uses edition 2024 and Rust 1.85 or later. Its CMake entry requires CMake 3.26 or later and a shared Interop SDK. Use `cargo build -p veroscript-rust-tools` for the standalone source tools. The host [AOT project](../../../../Extensions/Language/Rust/VeroScriptRustAot/CMakeLists.txt) uses `VEROSCRIPT_RUST_BUILD_AOT_GENERATOR=ON`. For standalone configuration, supply `VeroScript_DIR`, `VEROSCRIPT_RUST_CPP_AOT_LIBRARY` and `VEROSCRIPT_RUST_CPP_AOT_INCLUDE_DIR` from the matching host builds. Install the `VeroScriptRustAot` component. Compile generated code with the installed `veroscript_add_rust_aot_archive` CMake helper and match the deployment Interop target, compiler, C++ standard, runtime library and build identity.

Set `VEROSCRIPT_RUST_TEST_CLI`, `VEROSCRIPT_RUST_STDLIB`, `VEROSCRIPT_RUST_TEST_VM` and `VEROSCRIPT_RUST_TEST_JIT` to exercise the corresponding optional integration paths.

For Android (`aarch64-linux-android`, `x86_64-linux-android`) and iOS (`aarch64-apple-ios`, `aarch64-apple-ios-sim`, `x86_64-apple-ios`) mobile builds, set `VEROSCRIPT_MOBILE_SDK_DIR` to the extracted mobile Interop SDK so `veroscript-sys` validates slice metadata and links the static closure (`VeroScriptInterop`, `VeroScriptCpp`, `VeroScriptBytecodeVm`, `VeroScript`) plus the target C++ runtime (`c++_shared` on Android with `-Wl,-z,max-page-size=16384`, `c++` on iOS). Verify mobile linking with `Extensions/Language/Rust/Resources/Examples/MobileEmbedding`.

<a id="visual-basic"></a>

## Visual Basic

Use the [solution](../../../../Extensions/Language/VisualBasic/VeroScript.VisualBasic.slnx) and a .NET SDK with the required target packs. The desktop projects target `net8.0` and `net9.0`. The command project targets `net8.0`. Configure `VeroScriptSourceRoot` for project references to C# in the same tree. Otherwise restore matching C# packages selected by `VeroScriptSdkVersion`. `VeroScriptIncludeMobile=true` adds the .NET 10 mobile targets to the host project. Installed workloads and matching C# native inputs are required for those targets. Reuse the source embedding example and `Tests/Aot/VerifyHostFrameworks.ps1` when changing host dependencies or generated target-framework selection.

<a id="java"></a>

## Java

Configure [VeroScriptJava](../../../../Extensions/Language/Java/CMakeLists.txt) with CMake 3.25 or later, C++17, JDK 17+ (`--release 17`), and the matching Core and Interop (`0x00000102`) targets. Run the JNI and AOT test targets with `-Xcheck:jni`. `Java` is registered as the 40th business in `LANGUAGE_DISTRIBUTIONS` and excluded from mobile in `MOBILE_EXCLUSIONS`. See [Maintaining VeroScript Java](../../../../Extensions/Language/Java/Resources/Docs/Developer/en-US/index.md).

<!-- docs-navigation -->

---

[en-US](source-adapters.md) · [de-DE](../de-DE/source-adapters.md) · [es-ES](../es-ES/source-adapters.md) · [fr-FR](../fr-FR/source-adapters.md) · [it-IT](../it-IT/source-adapters.md) · [ja-JP](../ja-JP/source-adapters.md) · [ko-KR](../ko-KR/source-adapters.md) · [pt-BR](../pt-BR/source-adapters.md) · [ru-RU](../ru-RU/source-adapters.md) · [zh-CN](../zh-CN/source-adapters.md) · [zh-TW](../zh-TW/source-adapters.md)
