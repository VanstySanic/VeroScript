# P2P フロントエンドの保守

`VeroScriptP2P.h` はプロバイダーに依存しない C++ コントラクトを定義します。`p2p` サービスは `veroscript.p2p.data-transport` の `0.1.1` を使用します。モジュールのバージョンとは別に扱います。`CreatePeer` はプロバイダーを保持し、ピアの操作を直列化します。返されたチャネルも独自にプロバイダーを保持します。再始動では新しいトランスポートを構築してから古いものを閉じます。

`VEROSCRIPT_BUILD_P2P` でフロントエンドを有効にします。[DataChannel プロバイダー](../../../../../Backend/VeroScriptDataChannel/Resources/Docs/Developer/ja-JP/index.md)は依存関係としてこれを有効にし、トランスポートを別途登録します。`VEROSCRIPT_NETWORK_BUILD_BINDINGS` を有効にする場合、ビルドの一致する Core で CMake の `Bindings` コンポーネントを使用します。`Resources/Localization` のすべての言語で `p2p.binding` と引数 `{0}` を維持します。

モジュールパッケージと SDK 利用側の検証は `Resources/Tests/PeerExchange.vs` を使い、自動および明示的なバックエンド選択、テキストとバイナリの交換、チャネルのクローズを確認します。共通の登録とリソースは [Network の保守ガイド](../../../../../VeroScriptNetwork/Resources/Docs/Developer/ja-JP/index.md)を参照してください。

<!-- docs-navigation -->

---

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
