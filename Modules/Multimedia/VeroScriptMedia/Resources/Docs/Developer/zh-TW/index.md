# 維護 VeroScriptMedia

## 原始碼歸屬與模組邊界

本模組維護後端無關的媒體播放契約（`IService`、`ISession`、`FVideoFrame`、`IAudioOutputSink`、`FSessionDeliveryGuard` 與 `FProviderRegistry`）。公開介面宣告於 [`Public/VeroScriptMedia.h`](../../../../Public/VeroScriptMedia.h)，不得引入 GStreamer、FFmpeg、GUI 或 Core 相依性，以確保提供者與介面擴充保持解耦。

## 建置、目標與驗證

建置為靜態函式庫 `VeroScriptMedia`（`VeroScript::Media`），透過 `VEROSCRIPT_BUILD_MEDIA` 開關控制（預設 `OFF`，啟用 `VEROSCRIPT_BUILD_MEDIA_GSTREAMER` 或 `VEROSCRIPT_BUILD_GUI_MEDIA` 時自動加入）。安裝元件為 `VeroScriptMedia`，匯出精確版本 `VeroScriptMediaConfig.cmake`。契約測試位於 [`Resources/Tests/MediaContractTests.cpp`](../../../Tests/MediaContractTests.cpp)（`VeroScriptMediaContractTests`）。

共用的提供者邊界、重建需求、驗證流程與法務資源處理均在 [多媒體維護指南](../../../../../../../Resources/Docs/Developer/zh-TW/multimedia.md) 中維護。

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [使用者文件](../../User/zh-TW/index.md)
- [開發規範](../../../../../../../Resources/Docs/Standards/zh-TW/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/Developer/zh-TW/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](index.md)
