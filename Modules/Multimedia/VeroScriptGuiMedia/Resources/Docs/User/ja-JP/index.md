# GUI Media

## サービスの利用

`VeroScript::Gui::MediaExt` は、ビデオサーフェス（`FExternalTextureSurface` + `FPaintContext::DrawTexture`、`RequestFrame()` 起床）、再生/一時停止ボタン、シークバー、時間表示、およびプロバイダー未登録時の診断表示を備えた `FMediaPlayerWidget`（`MediaPlayer`）を提供します。

`FMediaPlayerWidget::Create(Host, Options, Error)` で生成し、`BindGraphicsDevice` でグラフィックスデバイスを関連付けて所有スレッドから `Synchronize` を呼び出します。`Load`、`Play`、`Pause`、`TogglePlayPause`、`Seek`、`SeekNormalized`、`SetAspectRatioMode`（`Contain`、`Cover`、`Stretch`）で制御できます。`AttachExternalSession` で接続したアプリ所有の `Media::ISession` は、ウィジェットのアンバインド後も再生を継続します。スクリプト（`VeroScriptGuiMedia.vs`）では `VS::Gui::Media::MediaPlayer` と `VS::Gui::Media::AspectRatioMode` を利用できます。

## SDK と統合

```cmake
find_package(VeroScriptGuiMedia 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::GuiMedia)
```

パッケージ名: `vs-gui-media`。`-DVEROSCRIPT_BUILD_GUI=ON -DVEROSCRIPT_BUILD_GUI_MEDIA=ON`（既定 `OFF`）で有効化します。`VeroScript::Gui`、`VeroScript::Media`、`VeroScript::Graphics` に依存し、`VeroScriptMediaGStreamer` 等の具体的プロバイダーとはリンク非依存です。`FGuiExtensionRegistry` 向けに `veroscript_gui_extension_query` を公開する動的拡張 `VeroScriptGuiMediaModule`（`VeroScript::GuiMediaModule`）も併せてビルドされます。

- [Media](../../../../../VeroScriptMedia/Resources/Docs/User/ja-JP/index.md) · [Media GStreamer](../../../../../Backend/VeroScriptMediaGStreamer/Resources/Docs/User/ja-JP/index.md)
- [GUI](../../../../../VeroScriptGui/Resources/Docs/User/ja-JP/index.md)

## 対応プラットフォームとライセンス

`VeroScriptGui` と `VeroScriptMedia` が有効なデスクトップ環境（Windows、macOS、Linux）に対応します。再生には登録済みまたは注入済みの `Media::IService` プロバイダーが必要で、未設定時は診断プレースホルダーが表示されます。MIT ライセンス（`LICENSE`）で提供されます。

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/ja-JP/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
