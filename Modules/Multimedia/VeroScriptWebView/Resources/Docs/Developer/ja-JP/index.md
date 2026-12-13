# VeroScriptWebView の保守

## ソース所有権とモジュール境界

本モジュールはバックエンド非依存の WebView 契約（`FNativeParentHost`、`FBounds`、`FCapabilities`、`FSessionEventGuard`、`ISession`、`IService`、`FProviderRegistry`）を所有します。公開 API は [`Public/VeroScriptWebView.h`](../../../../Public/VeroScriptWebView.h) で宣言され、WebView2・WebKit・GTK・GUI・Core にリンクしてはなりません。

## ビルド・ターゲット・検証

`VEROSCRIPT_BUILD_WEBVIEW=OFF`（`VEROSCRIPT_BUILD_WEBVIEW_BACKEND` または `VEROSCRIPT_BUILD_GUI_WEBVIEW` で自動有効化）の静的ライブラリ `VeroScriptWebView`（`VeroScript::WebView`）としてビルドされます。インストールコンポーネント `VeroScriptWebView` と厳密バージョン `VeroScriptWebViewConfig.cmake` を提供し、契約テストは [`Resources/Tests/WebViewContractTests.cpp`](../../../Tests/WebViewContractTests.cpp)（`VeroScriptWebViewContractTests`）にあります。

共通のプロバイダー境界、再ビルド要件、検証、および法的リソースの扱いは [マルチメディア保守ガイド](../../../../../../../Resources/Docs/Developer/ja-JP/multimedia.md) で管理されています。

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [ユーザーガイド](../../User/ja-JP/index.md)
- [規約](../../../../../../../Resources/Docs/Standards/ja-JP/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/Developer/ja-JP/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
