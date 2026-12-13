# Runtime 0.2.1

- Windows CLI 能识别 UTF-8 路径中受支持的扩展名，即使文件名含有系统代码页之外的字符。
- 宿主声明相应能力时，调试适配器支持预备启动和预备程序附加。兼容宿主可以报告协程状态变化，并在协程挂起期间保持调试连接。详见[预备宿主调试](../../../../VeroScriptTooling/Resources/Docs/User/zh-CN/debugging.md#prepared-host-debugging)。
- 语言服务器在适用的语法位置识别协程。若 LSP 重命名报告单独的 CR，请将涉及的文档改为 LF 或 CRLF 后重试。详见[重命名与换行符](../../../../VeroScriptTooling/Resources/Docs/User/zh-CN/lsp.md#rename-line-endings)。

升级时，请完整安装或解压[配套 Runtime](../../../../VeroScriptInstaller/Resources/Docs/User/zh-CN/index.md)，包括标准库和 `Vm/` 目录，并用 `veroscript --version` 确认实际使用的可执行文件。部署前重建旧字节码和应用。即使 `.vsapp` 内含源码，其清单也要求精确匹配 Core 版本。详见[应用容器](../../../../VeroScriptApplication/Resources/Docs/User/zh-CN/index.md)及 [CLI 参考](../../../../VeroScriptCli/Resources/Docs/User/zh-CN/index.md)。

---

[发行说明](index.md) · [Core 0.2.1 发行导览](core-0.2.1.md)

<!-- locale-navigation -->

[English](../en-US/runtime-0.2.1.md) · [Deutsch](../de-DE/runtime-0.2.1.md) · [Español](../es-ES/runtime-0.2.1.md) · [Français](../fr-FR/runtime-0.2.1.md) · [Italiano](../it-IT/runtime-0.2.1.md) · [日本語](../ja-JP/runtime-0.2.1.md) · [한국어](../ko-KR/runtime-0.2.1.md) · [Português](../pt-BR/runtime-0.2.1.md) · [Русский](../ru-RU/runtime-0.2.1.md) · **简体中文** · [繁體中文](../zh-TW/runtime-0.2.1.md)
