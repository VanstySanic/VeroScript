# Core 0.2.1 release guide

This guide covers changes in the Core 0.2.1 source and the associated products. Each product has its own version and may ship on a different schedule. Check [downloads](https://github.com/VanstySanic/VeroScript/releases) and the release manifest for the product and target you use before upgrading. The table records the product versions associated with Core 0.2.1.

## Changes for script authors

- Maps and sets, including ordered variants and variants that allow duplicate keys, can use script class instances as keys. Aliases of the same instance share a key. Distinct instances with equal fields keep distinct keys. Null and interface-typed keys are rejected. See [container key rules](../../../../VeroScript/Resources/Docs/User/en-US/language-basics/containers.md).
- `yield;`, `yield value;` and `await expression` support host-driven suspension when the C++ Session opts in and the selected VM supports it. The ordinary CLI and Interop execution calls remain synchronous. `task.await()` remains a blocking call. See the [language rules](../../../../VeroScript/Resources/Docs/User/en-US/standard-library/concurrent.md#host-driven-coroutines) and the [C++ host tutorial](../../Tutorials/en-US/standard-library/09-concurrency-and-events.md#host-driven-coroutine-example).
- `context.declarations(target, module, owner)` filters declarations in compile-time processors. `context.has_top_level_function(name)` checks for a top-level function in the current module. See the [compiler extension guide](../../../../VeroScript/Resources/Docs/User/en-US/standard-library/compiler.md).

## Before upgrading

1. Install a compatible set of tools, SDKs and native providers for your target. Use headers and libraries from the same build, with compatible architecture and C++ runtime settings.
2. Recheck `.vs` sources and rebuild `.vsbc` caches, `.vsapp` applications and `.vslib` libraries with the matching toolchain. Regenerate AOT outputs you deploy. Core and bytecode use `0.2.1` in this release. The C Interop and WebAssembly ABIs each remain at `0.1.1`. See [versioning and compatibility](../../../../VeroScript/Resources/Docs/User/en-US/language-reference/versioning.md).

## Products and tools

| Product | Registered version | What to read |
| --- | --- | --- |
| Runtime | 0.2.1 | [CLI, debugging and application deployment changes](runtime-0.2.1.md) |
| Core SDK | 0.2.1 | [Declaration inspection and build integration](../../../../VeroScript/Resources/Docs/Releases/en-US/0.2.1.md) |
| C++ SDK | 0.2.1 | [Session coroutines, reload and host values](../../../../Extensions/Language/Cpp/Resources/Docs/Releases/en-US/0.2.1.md) |
| Interop SDK | 0.2.1 | [C ABI, object keys and session ownership](../../../../VeroScriptInterop/Resources/Docs/Releases/en-US/0.2.1.md) |
| Bytecode VM | 0.2.1 | [Suspension capability and backend selection](../../../../Modules/Execution/VeroScriptBytecodeVm/Resources/Docs/Releases/en-US/0.2.1.md) |
| AsmJit | 0.2.1 | [Native execution and diagnostics](../../../../Modules/Execution/VeroScriptAsmJit/Resources/Docs/Releases/en-US/0.2.1.md) |
| C# SDK | 0.2.1 | [Managed lifetime, NuGet and AOT output](../../../../Extensions/Language/CSharp/Resources/Docs/Releases/en-US/0.2.1.md) |
| GUI | 0.2.1 | [Markup imports, frame reuse and animation](../../../../Modules/Multimedia/VeroScriptGui/Resources/Docs/Releases/en-US/0.2.1.md) |
| RmlUi | 0.2.1 | [Text editing and input handling](../../../../Modules/Multimedia/Backend/VeroScriptRmlUi/Resources/Docs/Releases/en-US/0.2.1.md) |
| Python SDK | 0.2.1 | [SDK guide](../../../../Extensions/Language/Python/Resources/Docs/User/en-US/index.md). The source protects retained values during native calls and handles object keys consistently in [Python AOT](../../../../Extensions/Language/Python/Resources/Docs/User/en-US/aot.md). |
| WebAssembly SDK | 0.2.1 | [SDK guide](../../../../Extensions/Platform/WebAssembly/Resources/Docs/User/en-US/index.md). The result JSON replaces invalid UTF-8 with `U+FFFD`. Deploy the loader, Wasm, bindings and declarations from the same build. |
| VS Code extensions | 0.2.1 each | Prepared debugging in [VeroScript](../../../../Extensions/Editor/VSCode/VeroScriptVSCode/CHANGELOG.md#021) and absolute-path tasks without an active workspace in both VeroScript and [VeroScript GUI](../../../../Extensions/Editor/VSCode/VeroScriptGuiVSCode/CHANGELOG.md#021). |
| JetBrains plugins | 0.2.1 each | [VeroScript](../../../../Extensions/Editor/JetBrains/VeroScriptJetBrains/Resources/Docs/User/en-US/index.md) adds prepared debug modes for compatible hosts. [VeroScript GUI](../../../../Extensions/Editor/JetBrains/VeroScriptGuiJetBrains/Resources/Docs/User/en-US/index.md) improves application-name validation and diagnostic navigation. |
| Resources | 0.2.1 | The [user guide and tutorials](../../User/en-US/index.md) and script examples have a separate Resources distribution for offline use. |

Consult the release index for the products available on your target. Check each package’s recorded dependency versions, ABI and build identity.

Check the [installation guide](../../../../VeroScriptInstaller/Resources/Docs/User/en-US/index.md) for the product you need. Optional modules have their own distribution entries and target requirements. The Android and iOS adapters are registered at version `0.2.1`.

---

[Release notes](index.md)

<!-- locale-navigation -->

**English** · [Deutsch](../de-DE/core-0.2.1.md) · [Español](../es-ES/core-0.2.1.md) · [Français](../fr-FR/core-0.2.1.md) · [Italiano](../it-IT/core-0.2.1.md) · [日本語](../ja-JP/core-0.2.1.md) · [한국어](../ko-KR/core-0.2.1.md) · [Português](../pt-BR/core-0.2.1.md) · [Русский](../ru-RU/core-0.2.1.md) · [简体中文](../zh-CN/core-0.2.1.md) · [繁體中文](../zh-TW/core-0.2.1.md)
