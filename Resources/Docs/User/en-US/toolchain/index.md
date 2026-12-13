# Toolchain

The VeroScript toolchain covers checking and running scripts, package creation, debugging, AOT generation, binding catalogs, host integration, and SDKs for browser and cross-language hosts.

## Documentation map

- [Examples index](../../../../../VeroScript/Resources/Docs/User/en-US/examples.md): runnable examples organized by language, standard-library, and toolchain topics.
- [C++ SDK](../../../../../Extensions/Language/Cpp/Resources/Docs/User/en-US/index.md): native embedding, host bindings, AOT, C++ front-end, BindGen, and Transpiler.
- [Command-line tool](../../../../../VeroScriptCli/Resources/Docs/User/en-US/index.md): execution, checking, import paths, macros, backends, and environment variables.
- [Packages and distribution](../../../../../VeroScriptCli/Resources/Docs/User/en-US/packages.md): `.vsapp`, `.vslib`, package versions, inspection, and distribution rules.
- [Debugging](../../../../../VeroScriptTooling/Resources/Docs/User/en-US/debugging.md): DAP over standard input/output, TCP debugging, and editor sessions.
- [Tooling module](../../../../../VeroScriptTooling/Resources/Docs/User/en-US/index.md): analyzer, formatter, language server, workspace queries, and debug transport.
- [Language Server Protocol](../../../../../VeroScriptTooling/Resources/Docs/User/en-US/lsp.md): transport, lifecycle, capabilities, synchronization, configuration, and localization.
- [WebAssembly/WASM SDK](../../../../../Extensions/Platform/WebAssembly/Resources/Docs/User/en-US/index.md): the TypeScript wrapper, language-catalog discovery, virtual files, the C ABI, and browser boundaries.
- [Python SDK](../../../../../Extensions/Language/Python/Resources/Docs/User/en-US/index.md): the CPython session, values, host bindings, packages, reflection, and localization boundary.
- [C# SDK](../../../../../Extensions/Language/CSharp/Resources/Docs/User/en-US/index.md): the managed .NET session, values, host bindings, packages, reflection, and ownership rules.
- [Java SDK](../../../../../Extensions/Language/Java/Resources/Docs/User/en-US/index.md): the desktop JVM (JDK 17+) JNI session, values, host bindings, packages, reflection, and Java source tools.
- [Language adapters](source-adapters.md): desktop and mobile host adapters and source tools for JavaScript, TypeScript, Lua, Rust, and Visual Basic.
- [Interop SDK](../../../../../VeroScriptInterop/Resources/Docs/User/en-US/index.md): cross-language sessions, value handles, bindings, packages, callbacks, and thread rules.
- Mobile embedding: [Mobile](../../../../../Extensions/Platform/Mobile/VeroScriptMobile/Resources/Docs/User/en-US/index.md), [Android](../../../../../Extensions/Platform/Mobile/VeroScriptAndroid/Resources/Docs/User/en-US/index.md), and [iOS](../../../../../Extensions/Platform/Mobile/VeroScriptIOS/Resources/Docs/User/en-US/index.md) native embedding sessions and runners.
- Execution engines: [Bytecode VM](../../../../../Modules/Execution/VeroScriptBytecodeVm/Resources/Docs/User/en-US/index.md) and [AsmJit](../../../../../Modules/Execution/VeroScriptAsmJit/Resources/Docs/User/en-US/index.md) runtime backends.
- Packaging and applications: [Application](../../../../../VeroScriptApplication/Resources/Docs/User/en-US/index.md), [Build](../../../../../VeroScriptBuild/Resources/Docs/User/en-US/index.md), [PackageManager](../../../../../VeroScriptPackageManager/Resources/Docs/User/en-US/index.md), and [Installer](../../../../../VeroScriptInstaller/Resources/Docs/User/en-US/index.md).
- [Diagnostic localization](../../../../../VeroScript/Resources/Docs/User/en-US/localization.md): dynamic culture directories, BCP 47 matching, custom catalogs, SDK boundaries, and fallback behavior.

Keep toolchain commands and language versions compatible. Use `veroscript --version` to inspect the installed version; select the diagnostic language with `--lang` or `VERO_LANG`.

<!-- docs-navigation -->

---

[User documentation](../index.md) · [VeroScript](../index.md)

Language: [en-US](index.md) · [de-DE](../../de-DE/toolchain/index.md) · [es-ES](../../es-ES/toolchain/index.md) · [fr-FR](../../fr-FR/toolchain/index.md) · [it-IT](../../it-IT/toolchain/index.md) · [ja-JP](../../ja-JP/toolchain/index.md) · [ko-KR](../../ko-KR/toolchain/index.md) · [pt-BR](../../pt-BR/toolchain/index.md) · [ru-RU](../../ru-RU/toolchain/index.md) · [zh-CN](../../zh-CN/toolchain/index.md) · [zh-TW](../../zh-TW/toolchain/index.md)
