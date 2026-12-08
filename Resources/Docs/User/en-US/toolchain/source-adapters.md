# Language adapters

Use the release collection for your VeroScript version to choose downloads for your host operating system and architecture. For native embedding, obtain the matching [Interop SDK](../../../../../VeroScriptInterop/Resources/Docs/User/en-US/index.md) and [Bytecode VM](../../../../../Modules/Execution/VeroScriptBytecodeVm/Resources/Docs/User/en-US/index.md) as required by the adapter. The [WebAssembly SDK](../../../../../Extensions/Platform/WebAssembly/Resources/Docs/User/en-US/index.md) is available separately.

<a id="javascript"></a>

## JavaScript

Use Node.js 18 or later. Choose the `veroscript` npm tarball for your Node.js process and install the downloaded file with `npm install`. The package includes the Node-API 8 addon and matching native Interop library. Import `veroscript` to use `Session`, including `loadSource`, `run` and `close`.

Use the `veroscript/tools` entry or `veroscript-js` for analysis, transpilation and binding generation. These three tools use TypeScript 5.9.x as the parser. For AOT, use the host `veroscript-js-aot` compiler or pass its path to `veroscript-js aot` with `--compiler`.

The `veroscript-js transpile` command validates its output with the native SDK by default. Use `--no-check` for source conversion alone. `bindgen --catalog` also needs the native SDK.

<a id="typescript"></a>

## TypeScript

Use Node.js 18.3 or later. Install the portable `veroscript-typescript` npm tarball. For embedding, also install the matching native `veroscript` tarball for the same release and host. The frontend, transpiler and binding-generator entries work independently of the addon. Use NodeNext module resolution for Node.js projects.

`vs-typescript aot` takes a `.vs` input and a host `VeroScriptTypeScriptAot` executable passed with `--generator`. Use the matching TypeScript Tools archive when it is listed for your host.

The host declarations use TypeScript 5.0 syntax.

<a id="lua"></a>

## Lua

Extract the Lua SDK archive for your host and use PUC Lua 5.4 with signed 64-bit integers and double-precision numbers. Add its `share/lua/5.4/?.lua` path to `LUA_PATH` and its native module pattern (such as `lib/lua/5.4/?.dll` or `lib/lua/5.4/?.so`) to `LUA_CPATH`, then load `require("veroscript")`. On Windows, use the SDK’s `bin/VeroScriptLuaInterpreter.exe` so the interpreter and module use the same Lua DLL.

Run `lua "<sdk>/share/lua/5.4/vs-lua.lua"` with `check`, `transpile` or `bindgen` for Lua source. These tools use Lua 5.4. The CMake AOT helper additionally needs a matching VeroScript CLI, and native output requires a C++ compiler.

<a id="rust"></a>

## Rust

Use Rust 1.85 or later. Extract the portable Cargo SDK and use `VeroScriptRust` as a path dependency. Add the matching native Interop SDK and set `VEROSCRIPT_INTEROP_LIB_DIR` to its library directory. An explicit `VEROSCRIPT_INTEROP_STATIC_ARCHIVE` selects a particular static archive. The individual `.crate` files use Cargo's registry archive format.

From the extracted Cargo workspace, run `cargo --config .cargo/config.toml install --offline --locked --path VeroScriptRustTools` to install `veroscript-rust`. It can inspect Rust source, generate bindings or transpile supported Rust source. The `aot` command also needs a host `--generator` and a deployment `--target`.

<a id="visual-basic"></a>

## Visual Basic

Add `VeroScript.VisualBasic` from the release NuGet packages, with the matching `VeroScript.CSharp` package available in the feed. The packaged desktop library targets .NET 8 and 9. Use the matching native Interop SDK. Set `VEROSCRIPT_INTEROP_LIBRARY` to its absolute library path if needed. The source embedding example accepts a compatible VM library as its first argument.

Install the `VeroScript.VisualBasicTools` NuGet package as a .NET tool to get `vs-vb`, with `analyze`, `bind`, `transpile` and `aot`. AOT needs the matching Runtime executable via `--runtime`. The generated project defaults to `net8.0`. Use `--target-framework` if the host projects require another compatible framework.

<!-- docs-navigation -->

---

[en-US](source-adapters.md) · [fr-FR](../../fr-FR/toolchain/source-adapters.md) · [ja-JP](../../ja-JP/toolchain/source-adapters.md) · [ko-KR](../../ko-KR/toolchain/source-adapters.md) · [zh-CN](../../zh-CN/toolchain/source-adapters.md) · [zh-TW](../../zh-TW/toolchain/source-adapters.md)
