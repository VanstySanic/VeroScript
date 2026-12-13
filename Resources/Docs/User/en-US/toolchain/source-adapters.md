# Language adapters

Use the release collection for your VeroScript version to choose downloads for your host operating system and architecture. For native embedding, obtain the matching [Interop SDK](../../../../../VeroScriptInterop/Resources/Docs/User/en-US/index.md) and [Bytecode VM](../../../../../Modules/Execution/VeroScriptBytecodeVm/Resources/Docs/User/en-US/index.md) as required by the adapter. The [WebAssembly SDK](../../../../../Extensions/Platform/WebAssembly/Resources/Docs/User/en-US/index.md) is available separately.

<a id="javascript"></a>

## JavaScript

Use Node.js 18 or later. Choose the `veroscript` npm tarball for your Node.js process and install the downloaded file with `npm install`. The package includes the Node-API 8 addon and matching native Interop library. Import `veroscript` to use `Session`, including `loadSource`, `run` and `close`.

Use the `veroscript/tools` entry or `veroscript-js` for analysis, transpilation and binding generation. These three tools use TypeScript 5.9.x as the parser. For AOT, use the host `veroscript-js-aot` compiler or pass its path to `veroscript-js aot` with `--compiler`.

The `veroscript-js transpile` command validates its output with the native SDK by default. Use `--no-check` for source conversion alone. `bindgen --catalog` also needs the native SDK.

For mobile embedding on Android (API 26+, `arm64-v8a` / `x86_64`, 16 KiB page alignment) and iOS (15.1+, `arm64` device and `arm64` / `x86_64` simulator), install the shared `veroscript-react-native` (`VeroScriptJavaScriptMobile`) React Native 0.76+ Turbo Native Module (JSI) tarball with the Bytecode VM backend. The tarball bundles `dist/index.cjs`, `dist/index.mjs`, and `dist/index.d.ts` TypeScript declarations, preserves `bytes` (`Uint8Array`) vs `string` roundtrips (including NUL/high bytes and Base64-like text), and cleans up native sessions on React Native instance invalidation/reload (`SDK-01`). On Android, point Gradle property `veroscriptInteropSdkDir` or environment variable `VEROSCRIPT_MOBILE_SDK_DIR` to the matching mobile Interop SDK; on iOS, register and link against the matching mobile Interop SDK through `VeroScriptReactNative.podspec`. Mobile targets remain experimental; verify on target simulators/emulators and physical devices.

<a id="typescript"></a>

## TypeScript

Use Node.js 18.3 or later. Install the portable `veroscript-typescript` npm tarball. For desktop embedding, also install the matching native `veroscript` tarball for the same release and host. For Android and iOS mobile embedding, use the TypeScript declarations bundled directly inside `veroscript-react-native` (`dist/index.d.ts`); the desktop `veroscript-typescript` Node tools remain an optional host-side package. The frontend, transpiler and binding-generator entries work independently of the native runtime. Use NodeNext module resolution for Node.js projects.

`vs-typescript aot` takes a `.vs` input and a host `VeroScriptTypeScriptAot` executable passed with `--generator`. Use the matching TypeScript Tools archive when it is listed for your host.

The host declarations use TypeScript 5.0 syntax.

<a id="lua"></a>

## Lua

Extract the Lua SDK archive for your host and use PUC Lua 5.4 with signed 64-bit integers and double-precision numbers. Add its `share/lua/5.4/?.lua` path to `LUA_PATH` and its native module pattern (such as `lib/lua/5.4/?.dll` or `lib/lua/5.4/?.so`) to `LUA_CPATH`, then load `require("veroscript")`. On Windows, use the SDK’s `bin/VeroScriptLuaInterpreter.exe` so the interpreter and module use the same Lua DLL.

For Android (API 26+, `arm64-v8a` / `x86_64`, 16 KiB ELF page alignment via `-Wl,-z,max-page-size=16384`) and iOS (15.0+, `arm64` device and `arm64` / `x86_64` simulator) mobile embedding, consume the registered platform `VeroScriptLuaMobileSDK` archive via `find_package(VeroScriptLua CONFIG REQUIRED)` (supporting both bundled Lua 5.4 and relocatable external PUC Lua 5.4 installations, `SDK-03`), link `VeroScript::VeroScriptLua`, and register the module into each `lua_State*` via `luaL_requiref(L, "veroscript", luaopen_veroscript, 0)` or `veroscript_lua_register_module(L, stdlib_dir, localization_dir)`. Building from source (`-DVEROSCRIPT_LUA_STATIC=ON`) is covered in the Developer guide.

Run `lua "<sdk>/share/lua/5.4/vs-lua.lua"` with `check`, `transpile` or `bindgen` for Lua source. These tools use Lua 5.4. The CMake AOT helper additionally needs a matching VeroScript CLI, and native output requires a C++ compiler.

<a id="rust"></a>

## Rust

Use Rust 1.85 or later. Extract the portable Cargo SDK and use `VeroScriptRust` as a path dependency. Add the matching native Interop SDK and set `VEROSCRIPT_INTEROP_LIB_DIR` to its library directory. An explicit `VEROSCRIPT_INTEROP_STATIC_ARCHIVE` selects a particular static archive. The individual `.crate` files use Cargo's registry archive format.

For Android (`aarch64-linux-android` / `arm64-v8a`, `x86_64-linux-android` / `x86_64`, API 26+) and iOS (`aarch64-apple-ios`, `aarch64-apple-ios-sim`, `x86_64-apple-ios`, iOS 15.0+) mobile embedding with the Bytecode VM backend, set `VEROSCRIPT_MOBILE_SDK_DIR` to the extracted mobile Interop SDK directory. `veroscript-sys` selects the matching slice and links the static closure (`VeroScriptInterop`, `VeroScriptCpp`, `VeroScriptBytecodeVm`, `VeroScript`) along with the target C++ runtime (`c++_shared` on Android, `c++` on iOS). On Android, package the matching `libc++_shared.so`, pass `-Wl,-z,max-page-size=16384`, and keep 16 KiB ELF/ZIP alignment. The `MobileEmbedding` sample crate lives in the source tree at `Extensions/Language/Rust/Resources/Examples/MobileEmbedding/Cargo.toml` (not inside the portable `.crate` release archive).

From the extracted Cargo workspace, run `cargo --config .cargo/config.toml install --offline --locked --path VeroScriptRustTools` to install `veroscript-rust`. It can inspect Rust source, generate bindings or transpile supported Rust source. The `aot` command also needs a host `--generator` and a deployment `--target`.

<a id="visual-basic"></a>

## Visual Basic

Add `VeroScript.VisualBasic` from the release NuGet packages together with the matching 4-TFM unified `VeroScript.CSharp` package (`net8.0`, `net9.0`, `net10.0-android`, `net10.0-ios`) in the feed. The packaged library targets both desktop (`.NET 8` and `.NET 9`) and mobile (`net10.0-android` for Android API 26+ `arm64-v8a` / `x86_64` and `net10.0-ios` for iOS 15.0+ `arm64` device and simulator) with Interop ABI `0x00000102`; see the `MobileLibrary` sample project at `Extensions/Language/VisualBasic/Resources/Examples/MobileLibrary/MobileLibrary.vbproj`. On desktop, use the matching native Interop SDK and set `VEROSCRIPT_INTEROP_LIBRARY` to its absolute library path if needed. The source embedding example accepts a compatible VM library as its first argument.

Install the `VeroScript.VisualBasicTools` NuGet package as a .NET tool to get `vs-vb`, with `analyze`, `bind`, `transpile` and `aot`. AOT needs the matching Runtime executable via `--runtime`. The generated project defaults to `net8.0`. Use `--target-framework` if the host projects require another compatible framework.

<a id="java"></a>

## Java

Use JDK 17 or later (`--release 17`). Extract the desktop Java SDK archive for your host (`win-x64`, `win-x86`, `win-arm64`, `linux-x64`, `linux-arm64`, `macos-x64`, `macos-arm64`) and deploy the common JAR together with the matching native classifier JAR (or explicit native Interop `0x00000102` and Bytecode VM libraries). The companion `VeroScriptJavaTools` host archive provides the frontend, BindGen, transpiler, and AOT emitter. This desktop Java SDK is not a mobile distribution: for Android, use the dedicated [Android SDK](../../../../../Extensions/Platform/Mobile/VeroScriptAndroid/Resources/Docs/User/en-US/index.md); iOS has no JVM runtime. See the [Java SDK guide](../../../../../Extensions/Language/Java/Resources/Docs/User/en-US/index.md).

<!-- docs-navigation -->

---

[en-US](source-adapters.md) · [de-DE](../../de-DE/toolchain/source-adapters.md) · [es-ES](../../es-ES/toolchain/source-adapters.md) · [fr-FR](../../fr-FR/toolchain/source-adapters.md) · [it-IT](../../it-IT/toolchain/source-adapters.md) · [ja-JP](../../ja-JP/toolchain/source-adapters.md) · [ko-KR](../../ko-KR/toolchain/source-adapters.md) · [pt-BR](../../pt-BR/toolchain/source-adapters.md) · [ru-RU](../../ru-RU/toolchain/source-adapters.md) · [zh-CN](../../zh-CN/toolchain/source-adapters.md) · [zh-TW](../../zh-TW/toolchain/source-adapters.md)
