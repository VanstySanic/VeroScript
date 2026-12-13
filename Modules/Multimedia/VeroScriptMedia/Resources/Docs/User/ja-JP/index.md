# Media

## サービスの利用

`VeroScript::Media` はバックエンド非依存のメディア再生サービス契約（`media` / `veroscript.media` / `0.1.0`）を定義します。アプリケーションは `Media::GetGlobalProviderRegistry()` からプロバイダー（例: `gstreamer`）を取得し、`FSessionOptions` を指定して `ISession` を生成します。

セッションは `Load`、`Play`、`Pause`、`Seek`、`SetVolume`、`SetMuted`、`Close` を提供し、`MaxFrameWidth` / `MaxFrameHeight`（16,384）および `MaxFrameBytes`（128 MiB）を上限とする所有型ストレートアルファ RGBA8 の `FVideoFrame` を配信します。各フレームは `MediaPositionNanoseconds` と `PresentationTimestampNanoseconds` を分離して保持し、`FSessionDeliveryGuard` が有界キュー（`MaxQueuedFrames` は 1..32）と `SegmentGeneration` による古いセグメント排除を保証します。必要に応じて `IAudioOutputSink`（`bUseHostAudioSink = true`）と `FAudioClockReading` を接続し、ホスト側 PCM 音声出力と A/V クロック同期を行えます。

## SDK と統合

```cmake
find_package(VeroScriptMedia 0.7.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::Media)
```

パッケージ名: `vs-media`。ルートビルドでは `-DVEROSCRIPT_BUILD_MEDIA=ON` で有効化します（既定は `OFF`、`VEROSCRIPT_BUILD_MEDIA_GSTREAMER=ON` または `VEROSCRIPT_BUILD_GUI_MEDIA=ON` で自動有効化）。ネイティブ C++17 静的 SDK は Core や外部メディアバックエンドに依存せず単体で利用できます。

- [Media GStreamer](../../../../../Backend/VeroScriptMediaGStreamer/Resources/Docs/User/ja-JP/index.md) · [GUI Media](../../../../../VeroScriptGuiMedia/Resources/Docs/User/ja-JP/index.md)
- [Audio](../../../../../VeroScriptAudio/Resources/Docs/User/ja-JP/index.md) · [GUI](../../../../../VeroScriptGui/Resources/Docs/User/ja-JP/index.md)

## 対応プラットフォームとライセンス

Windows、macOS、Linux の各 C++17 デスクトップ環境で契約および配信ガードライブラリとして動作します。実際のコンテナ・コーデックのデコードには `VeroScriptMediaGStreamer` などの登録済みプロバイダーが必要です。MIT ライセンス（`LICENSE`）で提供され、サードパーティ製コーデックやパイプラインのライセンス義務は選択したプロバイダーに従います。

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/ja-JP/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
