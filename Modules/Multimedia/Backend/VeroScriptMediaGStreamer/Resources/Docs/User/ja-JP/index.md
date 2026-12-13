# Media GStreamer

## サービスの利用

`VeroScript::Media::GStreamer` は、`playbin3` パイプライン、`videoconvert ! video/x-raw,format=RGBA ! appsink`、およびメッセージバスを用いて `VeroScript::Media` 向けの `gstreamer` プロバイダーを提供します。

`ProbeRuntime()` で `FRuntimeDiagnostics`（SDK の有無、GStreamer バージョン、不足プラグイン）を確認でき、`CreateService(Options, Error)` による直接生成や `RegisterProvider()` による `Media::GetGlobalProviderRegistry()` への登録が可能です。`FProviderOptions` で `AudioSinkElementName`、`AppSinkMaxBuffers`（既定 3）、`bSyncVideoToClock`（既定 `true`）を設定できます。セッションに `IAudioOutputSink` が設定されている場合、デコード済み PCM はホスト側の音声シンクへ送出されます。

## SDK と統合

```cmake
find_package(VeroScriptMediaGStreamer 0.7.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::MediaGStreamer)
```

パッケージ名: `vs-media-gstreamer`。`-DVEROSCRIPT_BUILD_MEDIA_GSTREAMER=ON`（既定 `OFF`）で有効化し、分離された GStreamer SDK を使う場合は `-DVEROSCRIPT_GSTREAMER_ROOT=<path>` を指定します（Linux/macOS では `pkg-config` やシステムフレームワークも自動検出されます）。構成時に SDK が見つからない場合は診断フォールバック（`VEROSCRIPT_GSTREAMER_HAS_SDK=0`）としてビルドされ、実行時に明確な診断メッセージを返します。

- [Media](../../../../../../VeroScriptMedia/Resources/Docs/User/ja-JP/index.md) · [GUI Media](../../../../../../VeroScriptGuiMedia/Resources/Docs/User/ja-JP/index.md)
- [Audio](../../../../../../VeroScriptAudio/Resources/Docs/User/ja-JP/index.md) · [GUI](../../../../../../VeroScriptGui/Resources/Docs/User/ja-JP/index.md)

## 対応プラットフォームとライセンス

Windows（`VEROSCRIPT_GSTREAMER_ROOT` または `GSTREAMER_1_0_ROOT_MSVC_*` による MSVC `x86_64` / `arm64` / `x86`）、Linux（`pkg-config`）、macOS（`pkg-config`、`/Library/Frameworks/GStreamer.framework`、Homebrew、`VEROSCRIPT_GSTREAMER_ROOT`）に対応します。VeroScript 側コードは MIT ライセンス（`LICENSE`）です。GStreamer 本体および主要プラグインは LGPL-2.1-or-later（一部プラグインは別のオープンソースライセンス）で提供されるため、GStreamer バイナリを同梱配布する場合は該当ディストリビューションのライセンス条件を遵守してください（[`NOTICE.txt`](../../../../Resources/Licenses/NOTICE.txt) 参照）。

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/User/ja-JP/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
