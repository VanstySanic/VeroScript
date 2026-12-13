# VeroScriptMedia の保守

## ソース所有権とモジュール境界

本モジュールはバックエンド非依存のメディア再生契約（`IService`、`ISession`、`FVideoFrame`、`IAudioOutputSink`、`FSessionDeliveryGuard`、`FProviderRegistry`）を所有します。公開 API は [`Public/VeroScriptMedia.h`](../../../../Public/VeroScriptMedia.h) で宣言され、プロバイダーや GUI 拡張との疎結合を保つため GStreamer・FFmpeg・GUI・Core への依存を持ってはなりません。

## ビルド・ターゲット・検証

静的ライブラリ `VeroScriptMedia`（`VeroScript::Media`）としてビルドされ、`VEROSCRIPT_BUILD_MEDIA=OFF` が既定です（`VEROSCRIPT_BUILD_MEDIA_GSTREAMER` または `VEROSCRIPT_BUILD_GUI_MEDIA` で自動有効化）。インストールコンポーネントは `VeroScriptMedia` で、厳密バージョン一致の `VeroScriptMediaConfig.cmake` を出力します。契約テストは [`Resources/Tests/MediaContractTests.cpp`](../../../Tests/MediaContractTests.cpp)（`VeroScriptMediaContractTests`）にあります。

共通のプロバイダー境界、再ビルド要件、検証、および法的リソースの扱いは [マルチメディア保守ガイド](../../../../../../../Resources/Docs/Developer/ja-JP/multimedia.md) で管理されています。

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [ユーザーガイド](../../User/ja-JP/index.md)
- [規約](../../../../../../../Resources/Docs/Standards/ja-JP/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/Developer/ja-JP/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
