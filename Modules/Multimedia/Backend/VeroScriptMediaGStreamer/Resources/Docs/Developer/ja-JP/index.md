# VeroScriptMediaGStreamer の保守

## ソース所有権とモジュール境界

本バックエンドモジュールは `VeroScript::Media` の `gstreamer` 実装を所有します。公開 API は [`Public/VeroScriptMediaGStreamer.h`](../../../../Public/VeroScriptMediaGStreamer.h) に限定され、GStreamer ヘッダーとライブラリは `Private/VeroScriptMediaGStreamer.cpp` 内部に閉じ込めます。SDK 検出は `VEROSCRIPT_GSTREAMER_ROOT`、Windows の `GSTREAMER_1_0_ROOT_MSVC_{X86_64,ARM64,X86}`、`pkg-config`、および macOS フレームワーク/Homebrew を探索します。

## ビルド・ターゲット・検証

`VEROSCRIPT_BUILD_MEDIA_GSTREAMER=OFF` で制御される静的ライブラリ `VeroScriptMediaGStreamer`（`VeroScript::MediaGStreamer`、`VeroScript::Media` をリンク）として、SDK あり（`VEROSCRIPT_GSTREAMER_HAS_SDK=1`）と診断フォールバック（`0`）の両方でビルドできます。インストールコンポーネント `VeroScriptMediaGStreamer` には `Resources/Licenses/NOTICE.txt`（`licenses/GStreamer`）が含まれます。テストは [`Resources/Tests/MediaGStreamerTests.cpp`](../../../Tests/MediaGStreamerTests.cpp)（`VeroScriptMediaGStreamerTests`）にあります。

共通のプロバイダー境界、再ビルド要件、検証、および法的リソースの扱いは [マルチメディア保守ガイド](../../../../../../../../Resources/Docs/Developer/ja-JP/multimedia.md) で管理されています。

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [ユーザーガイド](../../User/ja-JP/index.md)
- [規約](../../../../../../../../Resources/Docs/Standards/ja-JP/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/Developer/ja-JP/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
