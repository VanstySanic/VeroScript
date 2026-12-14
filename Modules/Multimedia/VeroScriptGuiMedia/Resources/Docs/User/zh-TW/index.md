# GUI Media

## 使用服務

`VeroScript::Gui::MediaExt` 提供 `FMediaPlayerWidget`（`MediaPlayer`），整合視訊繪製表面（`FExternalTextureSurface` + `FPaintContext::DrawTexture` 與 `RequestFrame()` 喚醒）、播放/暫停按鈕、進度條、時間顯示與缺少提供者診斷預留位置。

透過 `FMediaPlayerWidget::Create(Host, Options, Error)` 建立執行個體，呼叫 `BindGraphicsDevice` 繫結圖形裝置並於所屬執行緒呼叫 `Synchronize`，支援 `Load`、`Play`、`Pause`、`TogglePlayPause`、`Seek`、`SeekNormalized` 與 `SetAspectRatioMode`（`Contain`、`Cover`、`Stretch`）。透過 `AttachExternalSession` 掛載的應用程式自有 `Media::ISession` 在控制項解除繫結或卸載後仍會獨立執行。在腳本（`VeroScriptGuiMedia.vs`）中可使用 `VS::Gui::Media::MediaPlayer` 與 `VS::Gui::Media::AspectRatioMode`。

## SDK 與整合

```cmake
find_package(VeroScriptGuiMedia 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::GuiMedia)
```

套件名稱：`vs-gui-media`。透過 `-DVEROSCRIPT_BUILD_GUI=ON -DVEROSCRIPT_BUILD_GUI_MEDIA=ON`（預設 `OFF`）啟用。僅相依於 `VeroScript::Gui`、`VeroScript::Media` 與 `VeroScript::Graphics`，在連結期與具體媒體提供者（如 `VeroScriptMediaGStreamer`）完全解耦。同時建置動態 GUI 擴充 `VeroScriptGuiMediaModule`（`VeroScript::GuiMediaModule`），匯出 `veroscript_gui_extension_query` 供 `FGuiExtensionRegistry` 載入。

- [Media](../../../../../VeroScriptMedia/Resources/Docs/User/zh-TW/index.md) · [Media GStreamer](../../../../../Backend/VeroScriptMediaGStreamer/Resources/Docs/User/zh-TW/index.md)
- [GUI](../../../../../VeroScriptGui/Resources/Docs/User/zh-TW/index.md)

## 平台支援與授權

支援啟用 `VeroScriptGui` 與 `VeroScriptMedia` 的桌面平台（Windows、macOS、Linux）。實際播放相依於已註冊或注入的 `Media::IService` 提供者；無可用提供者時會安全顯示診斷狀態。本模組採用 MIT 授權（`LICENSE`）。

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/zh-TW/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](index.md)
