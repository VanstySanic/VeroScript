# VeroScriptGuiWebView の保守

## ソース所有権とモジュール境界

本 GUI 拡張は `FWebViewWidget`（[`Public/VeroScriptGuiWebView.h`](../../../../Public/VeroScriptGuiWebView.h)）、動的モジュール（`Private/VeroScriptGuiWebViewModule.cpp`、`PackageName = "vs-gui-webview"`）、スクリプト宣言（`Resources/Scripts/GuiWebView/VeroScriptGuiWebView.vs`）、およびメタデータ（`Resources/Metadata/bindings.json`）を所有します。`VeroScriptWebViewBackend` や各 OS WebView SDK にはリンク依存してはなりません。

## ビルド・ターゲット・検証

`VEROSCRIPT_BUILD_GUI_WEBVIEW=OFF`（`VEROSCRIPT_BUILD_GUI=ON` 必須）で制御され、`VeroScriptGuiWebView`（`VeroScript::GuiWebView`）と `VeroScriptGuiWebViewModule`（`VeroScript::GuiWebViewModule`）をビルドします。コンポーネント `VeroScriptGuiWebView` でインストールされ、テストは [`Resources/Tests/GuiWebViewTests.cpp`](../../../Tests/GuiWebViewTests.cpp)（`VeroScriptGuiWebViewTests`）と [`Resources/Tests/GuiExtensionsCombinedTests.cpp`](../../../Tests/GuiExtensionsCombinedTests.cpp)（`VeroScriptGuiExtensionsCombinedTests`）にあります。

共通のプロバイダー境界、再ビルド要件、検証、および法的リソースの扱いは [マルチメディア保守ガイド](../../../../../../../Resources/Docs/Developer/ja-JP/multimedia.md) で管理されています。

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [ユーザーガイド](../../User/ja-JP/index.md)
- [規約](../../../../../../../Resources/Docs/Standards/ja-JP/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/Developer/ja-JP/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
