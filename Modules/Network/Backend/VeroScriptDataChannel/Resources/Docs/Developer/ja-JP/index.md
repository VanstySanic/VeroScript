# DataChannel バックエンドの保守

`VeroScriptDataChannel` は WebRTC トランスポートと、[P2P コントラクト](../../../../../../VeroScriptP2P/Resources/Docs/Developer/ja-JP/index.md)の `datachannel` プロバイダー登録を担当します。プロバイダーの寿命はピアやチャネルの寿命とは別に管理します。コールバックや終了処理を変更する際は、チャネル、シグナル、受信キューの上限を維持してください。ICE の設定はピアごとのオプションから読み取ります。

`VEROSCRIPT_BUILD_DATACHANNEL` を有効にするとネイティブ共有ライブラリと P2P および Network をビルドします。ビルドには固定リビジョンの libdatachannel と OpenSSL 3.0 以上を使い、libdatachannel のメディアと WebSocket は無効にします。ソース一覧、パッチ、依存ライセンスをパッケージに保持します。スクリプトバインディングにはビルドの一致する Core で CMake の `Bindings` コンポーネントを使用します。

`VeroScriptP2PDirectTests` と `VeroScriptP2PTurnTests` はループバックとローカルリレーを検証します。リリース確認には SDK 利用とインストール済みパッケージの検証も含め、実際のローダーと依存ライブラリの配置を確認します。

<!-- docs-navigation -->

---

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
