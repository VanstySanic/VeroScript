# Core 0.2.1 发行导览

本页介绍 Core 0.2.1 源码及相关产品的变化。各产品分别管理版本和发行节奏。升级前，请核对你使用的产品和目标平台对应的[下载项](https://github.com/VanstySanic/VeroScript/releases)及发行清单。下表记录 Core 0.2.1 对应的各产品登记版本。

## 脚本作者需要了解的变化

- 映射和集合支持以脚本类实例为键，包括有序和允许重复键的变体。同一实例的别名共享一个键，字段相同的不同实例各有独立的键。容器拒绝空引用和接口类型的键。详见[容器键规则](../../../../VeroScript/Resources/Docs/User/zh-CN/language-basics/containers.md)。
- 在 C++ Session 中启用协程并选用支持的 VM 后，可用 `yield;`、`yield value;`、`await expression` 进行宿主驱动的挂起。普通 CLI 和 Interop 执行调用仍为同步，`task.await()` 仍是阻塞调用。详见[语言规则](../../../../VeroScript/Resources/Docs/User/zh-CN/standard-library/concurrent.md#host-driven-coroutines)和 [C++ 宿主教程](../../Tutorials/zh-CN/standard-library/09-concurrency-and-events.md#host-driven-coroutine-example)。
- 编译期处理器可通过 `context.declarations(target, module, owner)` 筛选声明，并用 `context.has_top_level_function(name)` 查询当前模块中是否存在指定的顶层函数。详见[编译扩展指南](../../../../VeroScript/Resources/Docs/User/zh-CN/standard-library/compiler.md)。

## 升级前

1. 为目标平台安装彼此兼容的工具、SDK 和原生后端。头文件和库应来自同一次构建，架构和 C++ 运行库配置也应匹配。
2. 用配套工具链重新检查 `.vs` 源码，重建 `.vsbc` 缓存、`.vsapp` 应用和 `.vslib` 库。重新生成需要部署的 AOT 产物。本次发行对应的 Core 和字节码版本为 `0.2.1`，Interop 的 C ABI 和 WebAssembly 的 ABI 各自保留 `0.1.1`。详见[版本与兼容性](../../../../VeroScript/Resources/Docs/User/zh-CN/language-reference/versioning.md)。

## 产品与工具

| 产品 | 登记版本 | 说明 |
| --- | --- | --- |
| Runtime | 0.2.1 | [CLI、调试与应用部署变化](runtime-0.2.1.md) |
| Core SDK | 0.2.1 | [声明检查与构建接入](../../../../VeroScript/Resources/Docs/Releases/zh-CN/0.2.1.md) |
| C++ SDK | 0.2.1 | [Session 协程、重载与宿主值](../../../../Extensions/Language/Cpp/Resources/Docs/Releases/zh-CN/0.2.1.md) |
| Interop SDK | 0.2.1 | [C ABI、对象键与会话归属](../../../../VeroScriptInterop/Resources/Docs/Releases/zh-CN/0.2.1.md) |
| 字节码 VM | 0.2.1 | [挂起能力与后端选择](../../../../Modules/Execution/VeroScriptBytecodeVm/Resources/Docs/Releases/zh-CN/0.2.1.md) |
| AsmJit | 0.2.1 | [原生执行与诊断](../../../../Modules/Execution/VeroScriptAsmJit/Resources/Docs/Releases/zh-CN/0.2.1.md) |
| C# SDK | 0.2.1 | [托管生命周期、NuGet 与 AOT 输出](../../../../Extensions/Language/CSharp/Resources/Docs/Releases/zh-CN/0.2.1.md) |
| GUI | 0.2.1 | [标记导入、帧复用与动画](../../../../Modules/Multimedia/VeroScriptGui/Resources/Docs/Releases/zh-CN/0.2.1.md) |
| RmlUi | 0.2.1 | [文本编辑与输入处理](../../../../Modules/Multimedia/Backend/VeroScriptRmlUi/Resources/Docs/Releases/zh-CN/0.2.1.md) |
| Python SDK | 0.2.1 | [SDK 指南](../../../../Extensions/Language/Python/Resources/Docs/User/zh-CN/index.md)。源码保护原生调用期间保留的值，统一了 [Python AOT](../../../../Extensions/Language/Python/Resources/Docs/User/zh-CN/aot.md) 的对象键行为。 |
| WebAssembly SDK | 0.2.1 | [SDK 指南](../../../../Extensions/Platform/WebAssembly/Resources/Docs/User/zh-CN/index.md)。结果 JSON 以 `U+FFFD` 替换无效 UTF-8。加载器、Wasm、绑定与声明应使用同一次构建的产物。 |
| VS Code 扩展 | 各 0.2.1 | [VeroScript](../../../../Extensions/Editor/VSCode/VeroScriptVSCode/CHANGELOG.md#021) 支持预备程序调试。VeroScript 和 [VeroScript GUI](../../../../Extensions/Editor/VSCode/VeroScriptGuiVSCode/CHANGELOG.md#021) 都能在没有活动工作区时运行绝对路径任务。 |
| JetBrains 插件 | 各 0.2.1 | [VeroScript](../../../../Extensions/Editor/JetBrains/VeroScriptJetBrains/Resources/Docs/User/zh-CN/index.md) 为兼容宿主提供预备程序调试。[VeroScript GUI](../../../../Extensions/Editor/JetBrains/VeroScriptGuiJetBrains/Resources/Docs/User/zh-CN/index.md) 改进了应用名称校验和诊断跳转。 |
| Resources | 0.2.1 | 独立的 Resources 分发包提供离线[用户文档和教程](../../User/zh-CN/index.md)，并附带脚本示例。 |

请在目标平台的发行索引中确认可用产品，并核对每个软件包记录的依赖版本、ABI 和构建身份。

按需查阅[安装指南](../../../../VeroScriptInstaller/Resources/Docs/User/zh-CN/index.md)。可选模块有各自的发行条目和目标平台要求。Android 和 iOS 适配器的登记版本为 `0.2.1`。

---

[发行说明](index.md)

<!-- locale-navigation -->

[English](../en-US/core-0.2.1.md) · [Deutsch](../de-DE/core-0.2.1.md) · [Español](../es-ES/core-0.2.1.md) · [Français](../fr-FR/core-0.2.1.md) · [Italiano](../it-IT/core-0.2.1.md) · [日本語](../ja-JP/core-0.2.1.md) · [한국어](../ko-KR/core-0.2.1.md) · [Português](../pt-BR/core-0.2.1.md) · [Русский](../ru-RU/core-0.2.1.md) · **简体中文** · [繁體中文](../zh-TW/core-0.2.1.md)
