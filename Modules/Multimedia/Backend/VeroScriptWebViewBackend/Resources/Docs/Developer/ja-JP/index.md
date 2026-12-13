# VeroScriptWebViewBackend の保守

## ソース所有権とモジュール境界

本バックエンドモジュールは `Private/VeroScriptWebViewWin32.cpp`（WebView2）、`Private/VeroScriptWebViewMacOS.mm`（WKWebView、Objective-C++17 ARC）、`Private/VeroScriptWebViewLinux.cpp`（WebKitGTK）を所有します。公開 API は [`Public/VeroScriptWebViewBackend.h`](../../../../Public/VeroScriptWebViewBackend.h) に限定され、プラットフォーム固有ヘッダーは内部に閉じ込めます。

## ビルド・ターゲット・検証

`VEROSCRIPT_BUILD_WEBVIEW_BACKEND=OFF` で制御され、静的ライブラリ `VeroScriptWebViewBackend`（`VeroScript::WebViewBackend`）をビルドします。Windows では `VEROSCRIPT_WEBVIEW2_ROOT`、Linux では `pkg-config`（`webkit2gtk-4.1`、`gtk+-3.0`）を探索し、未検出時は診断フォールバックで動作します。コンポーネント `VeroScriptWebViewBackend` として `NOTICE.WebView2.txt`・`NOTICE.WebKitGTK.txt` と共にインストールされ、テストは [`Resources/Tests/WebViewBackendTests.cpp`](../../../Tests/WebViewBackendTests.cpp)（`VeroScriptWebViewBackendTests`）にあります。

共通のプロバイダー境界、再ビルド要件、検証、および法的リソースの扱いは [マルチメディア保守ガイド](../../../../../../../../Resources/Docs/Developer/ja-JP/multimedia.md) で管理されています。

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [ユーザーガイド](../../User/ja-JP/index.md)
- [規約](../../../../../../../../Resources/Docs/Standards/ja-JP/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/Developer/ja-JP/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
