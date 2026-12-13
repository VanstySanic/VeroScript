# 維護 VeroScriptMediaGStreamer

## 原始碼歸屬與模組邊界

本後端模組維護 `VeroScript::Media` 的 `gstreamer` 實作。公開介面宣告於 [`Public/VeroScriptMediaGStreamer.h`](../../../../Public/VeroScriptMediaGStreamer.h)，所有 GStreamer 標頭檔與函式庫皆私有隔離於 `Private/VeroScriptMediaGStreamer.cpp`。SDK 探測依序檢查 `VEROSCRIPT_GSTREAMER_ROOT`、Windows `GSTREAMER_1_0_ROOT_MSVC_{X86_64,ARM64,X86}`、`pkg-config` 以及 macOS Framework / Homebrew 前綴。

## 建置、目標與驗證

由 `VEROSCRIPT_BUILD_MEDIA_GSTREAMER=OFF` 控制，建置靜態函式庫 `VeroScriptMediaGStreamer`（`VeroScript::MediaGStreamer`，連結 `VeroScript::Media`），同時相容 SDK 模式（`VEROSCRIPT_GSTREAMER_HAS_SDK=1`）與診斷回退模式（`0`）。安裝元件為 `VeroScriptMediaGStreamer`，同時安裝 `Resources/Licenses/NOTICE.txt`（至 `licenses/GStreamer`）。測試位於 [`Resources/Tests/MediaGStreamerTests.cpp`](../../../Tests/MediaGStreamerTests.cpp)（`VeroScriptMediaGStreamerTests`）。

共用的提供者邊界、重建需求、驗證流程與法務資源處理均在 [多媒體維護指南](../../../../../../../../Resources/Docs/Developer/zh-TW/multimedia.md) 中維護。

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [使用者文件](../../User/zh-TW/index.md)
- [開發規範](../../../../../../../../Resources/Docs/Standards/zh-TW/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/Developer/zh-TW/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](index.md)
