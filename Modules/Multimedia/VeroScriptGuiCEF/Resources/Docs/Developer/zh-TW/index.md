# 維護 VeroScriptGuiCEF

## 原始碼歸屬與模組邊界

本 GUI 擴充維護 `FCefViewWidget`（[`Public/VeroScriptGuiCef.h`](../../../../Public/VeroScriptGuiCef.h)）、動態模組進入點（`Private/VeroScriptGuiCefModule.cpp`，`PackageName = "vs-gui-cef"`）、腳本宣告（`Resources/Scripts/GuiCEF/VeroScriptGuiCEF.vs`）與繫結中繼資料（`Resources/Metadata/bindings.json`）。僅透過 `VeroScript::CEF` 公開服務契約互動，不引入原始 CEF 標頭檔。

## 建置、目標與驗證

由 `VEROSCRIPT_BUILD_GUI_CEF=OFF` 控制（要求 `VEROSCRIPT_BUILD_GUI=ON`），建置 `VeroScriptGuiCEF`（`VeroScript::GuiCEF`）與 `VeroScriptGuiCEFModule`（`VeroScript::GuiCEFModule`）。安裝元件為 `VeroScriptGuiCEF`，包含函式庫、標頭檔、腳本、中繼資料與精確版本 `VeroScriptGuiCEFConfig.cmake`。測試位於 [`Resources/Tests/GuiCefTests.cpp`](../../../Tests/GuiCefTests.cpp)（`VeroScriptGuiCefTests`）。

共用的提供者邊界、重建需求、驗證流程與法務資源處理均在 [多媒體維護指南](../../../../../../../Resources/Docs/Developer/zh-TW/multimedia.md) 中維護。

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [使用者文件](../../User/zh-TW/index.md)
- [開發規範](../../../../../../../Resources/Docs/Standards/zh-TW/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/Developer/zh-TW/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](index.md)
