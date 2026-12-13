# 維護 VeroScriptCEF

## 原始碼歸屬與模組邊界

本模組維護離屏 CEF 服務（`FBrowserService`、`IBrowserSession`、`FPaintFrame`）及子行程進入點（`Private/VeroScriptCefHelperMain.cpp`）。公開介面宣告於 [`Public/VeroScriptCef.h`](../../../../Public/VeroScriptCef.h)，所有 CEF 標頭檔與 `VeroScriptCefWrapper`（以 C++20 及與宿主一致的 CRT 編譯）皆保持私有。

## 建置、目標與驗證

由 `VEROSCRIPT_BUILD_CEF=OFF`（`VEROSCRIPT_BUILD_GUI_CEF=ON` 時自動啟用）與 `-DVEROSCRIPT_CEF_ROOT=<path>` 控制。安裝元件 `VeroScriptCEF` 包含 `VeroScriptCEF`、`VeroScriptCefHelper`、可選的 `VeroScriptCefWrapper`、CEF 執行期/資源與 `Resources/Licenses/NOTICE.txt`（至 `licenses/CEF`）。測試位於 [`Resources/Tests/CefTests.cpp`](../../../Tests/CefTests.cpp)（`VeroScriptCefTests`），同時涵蓋 SDK 與診斷回退建置。

共用的提供者邊界、重建需求、驗證流程與法務資源處理均在 [多媒體維護指南](../../../../../../../Resources/Docs/Developer/zh-TW/multimedia.md) 中維護。

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [使用者文件](../../User/zh-TW/index.md)
- [開發規範](../../../../../../../Resources/Docs/Standards/zh-TW/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/Developer/zh-TW/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](index.md)
