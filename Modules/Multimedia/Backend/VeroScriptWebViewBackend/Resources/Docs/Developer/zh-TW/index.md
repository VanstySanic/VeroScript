# 維護 VeroScriptWebViewBackend

## 原始碼歸屬與模組邊界

本後端模組維護各平台原生 WebView 實作：`Private/VeroScriptWebViewWin32.cpp`（WebView2）、`Private/VeroScriptWebViewMacOS.mm`（WKWebView，Objective-C++17 ARC）與 `Private/VeroScriptWebViewLinux.cpp`（WebKitGTK）。公開介面宣告於 [`Public/VeroScriptWebViewBackend.h`](../../../../Public/VeroScriptWebViewBackend.h)，所有平台標頭檔皆私有隔離。

## 建置、目標與驗證

由 `VEROSCRIPT_BUILD_WEBVIEW_BACKEND=OFF` 控制，建置靜態函式庫 `VeroScriptWebViewBackend`（`VeroScript::WebViewBackend`，連結 `VeroScript::WebView`）。Windows 探測 `VEROSCRIPT_WEBVIEW2_ROOT`（依架構選擇 `WebView2LoaderStatic.lib`），Linux 透過 `pkg-config` 探測 `webkit2gtk-4.1` 與 `gtk+-3.0`，缺失時皆平滑回退。安裝元件 `VeroScriptWebViewBackend` 同時安裝 `NOTICE.WebView2.txt` 與 `NOTICE.WebKitGTK.txt`；測試位於 [`Resources/Tests/WebViewBackendTests.cpp`](../../../Tests/WebViewBackendTests.cpp)（`VeroScriptWebViewBackendTests`）。

共用的提供者邊界、重建需求、驗證流程與法務資源處理均在 [多媒體維護指南](../../../../../../../../Resources/Docs/Developer/zh-TW/multimedia.md) 中維護。

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [使用者文件](../../User/zh-TW/index.md)
- [開發規範](../../../../../../../../Resources/Docs/Standards/zh-TW/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/Developer/zh-TW/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](index.md)
