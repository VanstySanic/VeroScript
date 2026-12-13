# 維護 VeroScriptGuiWebView

## 原始碼歸屬與模組邊界

本 GUI 擴充維護 `FWebViewWidget`（[`Public/VeroScriptGuiWebView.h`](../../../../Public/VeroScriptGuiWebView.h)）、動態模組進入點（`Private/VeroScriptGuiWebViewModule.cpp`，`PackageName = "vs-gui-webview"`）、腳本宣告（`Resources/Scripts/GuiWebView/VeroScriptGuiWebView.vs`）與繫結中繼資料（`Resources/Metadata/bindings.json`）。連結期必須與 `VeroScriptWebViewBackend` 及所有平台 WebView SDK 保持獨立。

## 建置、目標與驗證

由 `VEROSCRIPT_BUILD_GUI_WEBVIEW=OFF` 控制（要求 `VEROSCRIPT_BUILD_GUI=ON`），建置 `VeroScriptGuiWebView`（`VeroScript::GuiWebView`）與 `VeroScriptGuiWebViewModule`（`VeroScript::GuiWebViewModule`）。安裝元件為 `VeroScriptGuiWebView`，包含函式庫、標頭檔、腳本、中繼資料與精確版本 `VeroScriptGuiWebViewConfig.cmake`。測試位於 [`Resources/Tests/GuiWebViewTests.cpp`](../../../Tests/GuiWebViewTests.cpp)（`VeroScriptGuiWebViewTests`）與 [`Resources/Tests/GuiExtensionsCombinedTests.cpp`](../../../Tests/GuiExtensionsCombinedTests.cpp)（當三項 GUI 擴充同時啟用時執行 `VeroScriptGuiExtensionsCombinedTests`）。

共用的提供者邊界、重建需求、驗證流程與法務資源處理均在 [多媒體維護指南](../../../../../../../Resources/Docs/Developer/zh-TW/multimedia.md) 中維護。

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [使用者文件](../../User/zh-TW/index.md)
- [開發規範](../../../../../../../Resources/Docs/Standards/zh-TW/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/Developer/zh-TW/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](index.md)
