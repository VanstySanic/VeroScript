# Media GStreamer

## 使用服務

`VeroScript::Media::GStreamer` 基於 `playbin3` 管線、訊息匯流排與 `videoconvert ! video/x-raw,format=RGBA ! appsink`，為 `VeroScript::Media` 提供 `gstreamer` 媒體提供者。

可呼叫 `ProbeRuntime()` 取得 `FRuntimeDiagnostics`（檢查 SDK 編譯狀態、已初始化的 GStreamer 版本與缺少的外掛程式），透過 `CreateService(Options, Error)` 直接建立服務，或呼叫 `RegisterProvider()` 註冊至 `Media::GetGlobalProviderRegistry()`。`FProviderOptions` 支援設定 `AudioSinkElementName`、`AppSinkMaxBuffers`（預設 3）與 `bSyncVideoToClock`（預設 `true`）。當工作階段提供 `IAudioOutputSink` 時，解碼後的 PCM 音訊會路由至宿主音訊接收端。

## SDK 與整合

```cmake
find_package(VeroScriptMediaGStreamer 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::MediaGStreamer)
```

套件名稱：`vs-media-gstreamer`。透過 `-DVEROSCRIPT_BUILD_MEDIA_GSTREAMER=ON`（預設 `OFF`）啟用，並可透過 `-DVEROSCRIPT_GSTREAMER_ROOT=<path>` 指定隔離的 GStreamer SDK（Linux/macOS 亦支援 `pkg-config` 與系統框架探測）。設定時未找到 GStreamer SDK 時，模組會以執行期診斷回退模式建置（`VEROSCRIPT_GSTREAMER_HAS_SDK=0`），在不破壞建置的前提下回傳清晰的缺失診斷。

- [Media](../../../../../../VeroScriptMedia/Resources/Docs/User/zh-TW/index.md) · [GUI Media](../../../../../../VeroScriptGuiMedia/Resources/Docs/User/zh-TW/index.md)
- [Audio](../../../../../../VeroScriptAudio/Resources/Docs/User/zh-TW/index.md) · [GUI](../../../../../../VeroScriptGui/Resources/Docs/User/zh-TW/index.md)

## 平台支援與授權

支援 Windows（透過 `VEROSCRIPT_GSTREAMER_ROOT` 或 `GSTREAMER_1_0_ROOT_MSVC_*` 對應 MSVC `x86_64` / `arm64` / `x86`）、Linux（`pkg-config`）與 macOS（`pkg-config`、`/Library/Frameworks/GStreamer.framework`、Homebrew 或 `VEROSCRIPT_GSTREAMER_ROOT`）。VeroScript 封裝程式碼採用 MIT 授權（`LICENSE`）。GStreamer 核心與外掛程式主要採用 LGPL-2.1-or-later（部分可選外掛程式集適用其他開源授權）；隨應用程式分發 GStreamer 二進位檔時須遵守所選 GStreamer 發行版的授權條款（詳見 [`NOTICE.txt`](../../../../Resources/Licenses/NOTICE.txt)）。

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/User/zh-TW/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](index.md)
