# VeroScript

<!-- locale-navigation -->

[English](../../../README.md) · [Deutsch](README.de-DE.md) · [Español](README.es-ES.md) · [Français](README.fr-FR.md) · [Italiano](README.it-IT.md) · [日本語](README.ja-JP.md) · [한국어](README.ko-KR.md) · [Português](README.pt-BR.md) · [Русский](README.ru-RU.md) · **简体中文** · [繁體中文](README.zh-TW.md)

VeroScript 是一门跨平台、可嵌入的脚本语言，提供编译器、标准库、独立字节码虚拟机、可选的原生 JIT 及命令行工具。宿主可以使用 C++ 嵌入 API、C11 进程 ABI、Python、C# 与桌面 Java SDK、桌面及移动端多语言集成，以及 WebAssembly SDK。

[官网](https://veroscript.org/) · [源码](https://github.com/VanstySanic/VeroScript)

<a id="releases"></a>

## 快速开始

VeroScript 仍处于早期开发阶段，新版本可能引入向后不兼容的变更。升级前请查阅[发行说明](../Releases/zh-CN/index.md)，了解兼容性变化及所需的迁移步骤。

1. 查看 [Runtime 下载](https://github.com/VanstySanic/VeroScript/releases)，按操作系统和 CPU 架构选择发行包。如无匹配的包，参阅[源码构建指南](../../../VeroScriptInstaller/Resources/Docs/Developer/zh-CN/build-and-bundle.md)。
2. [安装或解压 Runtime](../../../VeroScriptInstaller/Resources/Docs/User/zh-CN/index.md)，并让终端可以通过 `PATH` 找到 `veroscript`。
3. [运行第一个脚本](../Tutorials/zh-CN/getting-started/01-first-script.md)，在终端中查看 `Hello, World!`。

## 平台

| 部署方式 | 目标配置 |
| --- | --- |
| 桌面 Runtime 与核心 SDK | Windows（x86、x64、ARM64）、Linux（x64、ARM64）、macOS（x64、ARM64） |
| 宿主语言 SDK 与适配器 | C++、C（Interop）、Python、C#、Java（桌面 JVM），以及 [JavaScript、TypeScript、Lua、Rust 和 Visual Basic](../User/zh-CN/toolchain/source-adapters.md) |
| 移动端嵌入 | Android 与 iOS 原生适配器，以及 C#、Visual Basic、Python、JavaScript/TypeScript（React Native）、Lua 和 Rust 移动端嵌入（实验性） |
| 浏览器和 WebAssembly 宿主 | WebAssembly SDK |

包的提供范围与验收状态随产品和版本而异。对应指南、依赖和后端能力见[跨平台部署](../Overview/zh-CN/index.md#跨平台部署)。

## 文档

[综合总览](../Overview/zh-CN/index.md) · [用户文档](../User/zh-CN/index.md) · [教程](../Tutorials/zh-CN/index.md) · [示例](../../../VeroScript/Resources/Scripts/examples/README.md) · [开发文档](../Developer/zh-CN/index.md) · [文档索引](../README.md) · [发行说明](../Releases/zh-CN/index.md) · [VeroScript 0.7.1](../Releases/zh-CN/0.7.1.md)

## 仓库

运行时、工具、可选服务，以及语言、平台和编辑器集成都在同一仓库维护。可独立使用的模块各有自己的源码 README，详细指南由所属模块在 `Resources/Docs` 下维护。

[源码布局](../source-layout.md) · [贡献规范](../Standards/zh-CN/README.md) · [发行维护](../../../VeroScriptInstaller/Resources/Docs/Developer/zh-CN/release-validation.md#release-source-preparation)

## 开发方式

本项目的绝大部分代码在 AI 辅助下开发。项目维护、问题处理和发布决策由维护者负责。

VeroScript 希望成为适合 AI 辅助编写和快速迭代的脚本语言，也欢迎探索 vibe coding 的开发方式。

## 许可证

VeroScript 自有代码采用 MIT 许可证，允许商业使用、修改和再分发。分发软件的副本或实质部分时，包括二进制分发，须保留版权和许可声明。修改源码无需单独标注改动。[MIT 许可证](../../../LICENSE)

发行包在 `LICENSE` 中保留完整声明。单文件应用可将声明嵌入程序，通过许可查看界面或命令展示。提供 SPDX 标识符或网页链接时，仍须保留完整声明。

第三方组件适用各自的许可证。[第三方许可声明](../../Licenses/README.md)
