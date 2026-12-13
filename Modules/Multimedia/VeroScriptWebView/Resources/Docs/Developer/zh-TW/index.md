# 維護 VeroScriptWebView

## 原始碼歸屬與模組邊界

本模組維護後端無關的 WebView 契約（`FNativeParentHost`、`FBounds`、`FCapabilities`、`FSessionEventGuard`、`ISession`、`IService` 與 `FProviderRegistry`）。公開介面宣告於 [`Public/VeroScriptWebView.h`](../../../../Public/VeroScriptWebView.h)，絕不連結 WebView2、WebKit、GTK、GUI 或 Core。

## 建置、目標與驗證

由 `VEROSCRIPT_BUILD_WEBVIEW=OFF` 控制（啟用 `VEROSCRIPT_BUILD_WEBVIEW_BACKEND` 或 `VEROSCRIPT_BUILD_GUI_WEBVIEW` 時自動開啟），建置為靜態函式庫 `VeroScriptWebView`（`VeroScript::WebView`）。安裝元件為 `VeroScriptWebView`，匯出精確版本 `VeroScriptWebViewConfig.cmake`。契約測試位於 [`Resources/Tests/WebViewContractTests.cpp`](../../../Tests/WebViewContractTests.cpp)（`VeroScriptWebViewContractTests`）。

共用的提供者邊界、重建需求、驗證流程與法務資源處理均在 [多媒體維護指南](../../../../../../../Resources/Docs/Developer/zh-TW/multimedia.md) 中維護。

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [使用者文件](../../User/zh-TW/index.md)
- [開發規範](../../../../../../../Resources/Docs/Standards/zh-TW/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/Developer/zh-TW/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](index.md)
