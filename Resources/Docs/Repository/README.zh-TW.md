# VeroScript

<!-- locale-navigation -->

[English](../../../README.md) · [Deutsch](README.de-DE.md) · [Español](README.es-ES.md) · [Français](README.fr-FR.md) · [Italiano](README.it-IT.md) · [日本語](README.ja-JP.md) · [한국어](README.ko-KR.md) · [Português](README.pt-BR.md) · [Русский](README.ru-RU.md) · [简体中文](README.zh-CN.md) · **繁體中文**

VeroScript 是一門跨平台、可嵌入的指令碼語言，提供編譯器、標準函式庫、獨立的位元組碼虛擬機器、選用的原生 JIT 及命令列工具。宿主可使用 C++ 嵌入 API、C11 程序 ABI、Python、C# 與桌面 Java SDK、桌面及行動裝置多語言整合，以及 WebAssembly SDK。

[官方網站](https://veroscript.org/) · [原始碼](https://github.com/VanstySanic/VeroScript)

<a id="releases"></a>

## 快速入門

VeroScript 仍處於早期開發階段，新版本可能包含與舊版不相容的變更。升級前請參閱[發行說明](../Releases/zh-TW/index.md)，了解相容性變更及必要的移轉步驟。

1. 查看 [Runtime 下載](https://github.com/VanstySanic/VeroScript/releases)，依作業系統及 CPU 架構選擇套件。如無相符的套件，請參閱[從原始碼建置](../../../VeroScriptInstaller/Resources/Docs/Developer/zh-TW/build-and-bundle.md)。
2. [安裝或解壓縮 Runtime](../../../VeroScriptInstaller/Resources/Docs/User/zh-TW/index.md)，讓終端機可透過 `PATH` 找到 `veroscript`。
3. [執行第一個指令碼](../Tutorials/zh-TW/getting-started/01-first-script.md)，在終端機中查看 `Hello, World!`。

## 平台

| 部署方式 | 目標組態 |
| --- | --- |
| 桌面 Runtime 與核心 SDK | Windows（x86、x64、ARM64）、Linux（x64、ARM64）、macOS（x64、ARM64） |
| 宿主語言 SDK 與配接器 | C++、C（Interop）、Python、C#、Java（桌面 JVM），以及 [JavaScript、TypeScript、Lua、Rust 和 Visual Basic](../User/zh-TW/toolchain/source-adapters.md) |
| 行動裝置嵌入 | Android 與 iOS 原生配接器，以及 C#、Visual Basic、Python、JavaScript/TypeScript（React Native）、Lua 和 Rust 行動裝置嵌入（實驗性） |
| 瀏覽器和 WebAssembly 宿主 | WebAssembly SDK |

套件提供範圍與驗收狀態隨產品和版本而異。對應指南、相依項目及後端能力請參閱[跨平台部署](../Overview/zh-TW/index.md#跨平台部署)。

## 文件

[綜合總覽](../Overview/zh-TW/index.md) · [使用者文件](../User/zh-TW/index.md) · [教學](../Tutorials/zh-TW/index.md) · [範例](../../../VeroScript/Resources/Scripts/examples/README.md) · [開發文件](../Developer/zh-TW/index.md) · [文件索引](../README.md) · [發行說明](../Releases/zh-TW/index.md) · [VeroScript 0.7.1](../Releases/zh-TW/0.7.1.md)

## 儲存庫

執行階段、工具、選用服務，以及語言、平台和編輯器整合皆在同一儲存庫維護。可獨立使用的模組各有自己的原始碼 README，詳細指南由所屬模組在 `Resources/Docs` 下維護。

[原始碼配置](../source-layout.md) · [貢獻規範](../Standards/zh-TW/README.md) · [發行維護](../../../VeroScriptInstaller/Resources/Docs/Developer/zh-TW/release-validation.md#release-source-preparation)

## 開發方式

本專案的絕大部分程式碼是在 AI 輔助下開發的。專案維護、問題處理和發行決策由維護者負責。

VeroScript 希望成為適合 AI 輔助撰寫與快速反覆開發的指令碼語言，也歡迎探索 vibe coding 的開發方式。

## 授權

VeroScript 自有程式碼採用 MIT 授權，允許商業使用、修改和再散布。散布軟體的副本或實質部分時，包括二進位散布，須保留著作權和授權聲明。修改原始碼無須另外標註變更。[MIT 授權](../../../LICENSE)

發行套件在 `LICENSE` 內保留完整聲明。單檔應用程式可內嵌聲明，透過授權檢視畫面或命令顯示。提供 SPDX 識別碼或網頁連結時，仍須保留完整聲明。

第三方元件適用各自的授權條款。[第三方授權聲明](../../Licenses/README.md)
