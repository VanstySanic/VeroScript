# Media

## 使用服務

`VeroScript::Media` 定義了與後端無關的媒體播放服務契約（`media` / `veroscript.media` / `0.1.0`）。應用程式透過 `Media::GetGlobalProviderRegistry()` 取得提供者（例如 `gstreamer`），並以 `FSessionOptions` 建立 `ISession` 工作階段。

工作階段管理 `Load`、`Play`、`Pause`、`Seek`、`SetVolume`、`SetMuted` 與 `Close` 生命週期，交付受 `MaxFrameWidth` / `MaxFrameHeight`（16,384）與 `MaxFrameBytes`（128 MiB）限制的自持有直通 Alpha RGBA8 `FVideoFrame`。每張影格將 `MediaPositionNanoseconds` 與 `PresentationTimestampNanoseconds` 分離，並由 `FSessionDeliveryGuard` 在有界影格佇列（`MaxQueuedFrames` 範圍 1..32）中執行 `SegmentGeneration` 世代隔離與關閉後回呼抑制。宿主亦可依需求掛載 `IAudioOutputSink`（`bUseHostAudioSink = true`）與 `FAudioClockReading`，實現外部 PCM 音訊輸出與影音時鐘同步。

## SDK 與整合

```cmake
find_package(VeroScriptMedia 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::Media)
```

套件名稱：`vs-media`。在根建置中透過 `-DVEROSCRIPT_BUILD_MEDIA=ON` 啟用（預設 `OFF`；啟用 `VEROSCRIPT_BUILD_MEDIA_GSTREAMER=ON` 或 `VEROSCRIPT_BUILD_GUI_MEDIA=ON` 時自動開啟）。此原生 C++17 靜態 SDK 不相依於 Core 或任何第三方媒體後端，可獨立整合。

- [Media GStreamer](../../../../../Backend/VeroScriptMediaGStreamer/Resources/Docs/User/zh-TW/index.md) · [GUI Media](../../../../../VeroScriptGuiMedia/Resources/Docs/User/zh-TW/index.md)
- [Audio](../../../../../VeroScriptAudio/Resources/Docs/User/zh-TW/index.md) · [GUI](../../../../../VeroScriptGui/Resources/Docs/User/zh-TW/index.md)

## 平台支援與授權

作為純契約與交付守衛函式庫，支援 Windows、macOS 與 Linux 等桌面 C++17 平台。實際封裝與編解碼需搭配已註冊的提供者（如 `VeroScriptMediaGStreamer`）。本模組採用 MIT 授權（`LICENSE`）；第三方編解碼器或管線授權義務由所選提供者決定。

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/zh-TW/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](index.md)
