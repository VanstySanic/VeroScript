# VeroScriptGuiCEF の保守

## ソース所有権とモジュール境界

本 GUI 拡張は `FCefViewWidget`（[`Public/VeroScriptGuiCef.h`](../../../../Public/VeroScriptGuiCef.h)）、動的モジュール（`Private/VeroScriptGuiCefModule.cpp`、`PackageName = "vs-gui-cef"`）、スクリプト宣言（`Resources/Scripts/GuiCEF/VeroScriptGuiCEF.vs`）、およびメタデータ（`Resources/Metadata/bindings.json`）を所有します。生の CEF ヘッダーには依存せず `VeroScript::CEF` の公開契約のみを利用します。

## ビルド・ターゲット・検証

`VEROSCRIPT_BUILD_GUI_CEF=OFF`（`VEROSCRIPT_BUILD_GUI=ON` 必須）で制御され、`VeroScriptGuiCEF`（`VeroScript::GuiCEF`）と `VeroScriptGuiCEFModule`（`VeroScript::GuiCEFModule`）をビルドします。コンポーネント `VeroScriptGuiCEF` でインストールされ、テストは [`Resources/Tests/GuiCefTests.cpp`](../../../Tests/GuiCefTests.cpp)（`VeroScriptGuiCefTests`）にあります。

共通のプロバイダー境界、再ビルド要件、検証、および法的リソースの扱いは [マルチメディア保守ガイド](../../../../../../../Resources/Docs/Developer/ja-JP/multimedia.md) で管理されています。

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [ユーザーガイド](../../User/ja-JP/index.md)
- [規約](../../../../../../../Resources/Docs/Standards/ja-JP/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/Developer/ja-JP/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
