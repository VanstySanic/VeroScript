# VeroScriptCEF の保守

## ソース所有権とモジュール境界

本モジュールはオフスクリーン CEF サービス（`FBrowserService`、`IBrowserSession`、`FPaintFrame`）およびサブプロセス（`Private/VeroScriptCefHelperMain.cpp`）を所有します。公開 API は [`Public/VeroScriptCef.h`](../../../../Public/VeroScriptCef.h) に限定され、CEF ヘッダーと `VeroScriptCefWrapper`（C++20・ホスト同一 CRT）は内部に閉じ込めます。

## ビルド・ターゲット・検証

`VEROSCRIPT_BUILD_CEF=OFF`（`VEROSCRIPT_BUILD_GUI_CEF=ON` で自動有効化）と `-DVEROSCRIPT_CEF_ROOT=<path>` で制御されます。コンポーネント `VeroScriptCEF` として `VeroScriptCEF`、`VeroScriptCefHelper`、`VeroScriptCefWrapper`、CEF ランタイム/リソース、`Resources/Licenses/NOTICE.txt`（`licenses/CEF`）をインストールします。テストは [`Resources/Tests/CefTests.cpp`](../../../Tests/CefTests.cpp)（`VeroScriptCefTests`）にあります。

共通のプロバイダー境界、再ビルド要件、検証、および法的リソースの扱いは [マルチメディア保守ガイド](../../../../../../../Resources/Docs/Developer/ja-JP/multimedia.md) で管理されています。

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [ユーザーガイド](../../User/ja-JP/index.md)
- [規約](../../../../../../../Resources/Docs/Standards/ja-JP/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/Developer/ja-JP/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
