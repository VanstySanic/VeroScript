# Runtime 0.2.1

- On Windows, the CLI now recognizes supported file extensions on UTF-8 paths even when the filename contains characters outside the system code page.
- The debug adapter supports prepared launch and prepared program attachment when the host advertises the corresponding capability. A compatible host can report coroutine activity while keeping the debug connection open across suspension. See [prepared host debugging](../../../../VeroScriptTooling/Resources/Docs/User/en-US/debugging.md#prepared-host-debugging).
- The language server recognizes coroutine syntax in the appropriate contexts. If an LSP rename reports an isolated carriage return, convert the affected documents to LF or CRLF and retry. See [rename line endings](../../../../VeroScriptTooling/Resources/Docs/User/en-US/lsp.md#rename-line-endings).

For an upgrade, install or extract the [matching Runtime](../../../../VeroScriptInstaller/Resources/Docs/User/en-US/index.md) including its standard library and `Vm/` directory. Check the selected executable with `veroscript --version`. Rebuild older bytecode and applications before deploying. Even a source-based `.vsapp` declares the exact Core version in its application manifest. See [application containers](../../../../VeroScriptApplication/Resources/Docs/User/en-US/index.md) and the [CLI reference](../../../../VeroScriptCli/Resources/Docs/User/en-US/index.md).

---

[Release notes](index.md) · [Core 0.2.1 release guide](core-0.2.1.md)

<!-- locale-navigation -->

**English** · [Deutsch](../de-DE/runtime-0.2.1.md) · [Español](../es-ES/runtime-0.2.1.md) · [Français](../fr-FR/runtime-0.2.1.md) · [Italiano](../it-IT/runtime-0.2.1.md) · [日本語](../ja-JP/runtime-0.2.1.md) · [한국어](../ko-KR/runtime-0.2.1.md) · [Português](../pt-BR/runtime-0.2.1.md) · [Русский](../ru-RU/runtime-0.2.1.md) · [简体中文](../zh-CN/runtime-0.2.1.md) · [繁體中文](../zh-TW/runtime-0.2.1.md)
