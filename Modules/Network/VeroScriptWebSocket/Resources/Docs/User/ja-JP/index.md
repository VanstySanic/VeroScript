# WebSocket

フロントエンドの導入とバックエンド選択の共通ルールは [Network](../../../../../VeroScriptNetwork/Resources/Docs/User/ja-JP/index.md#backend-selection) で定義します。

`vs-websocket` · `VeroScript::WebSocket`

- [完了通知とプログラムの寿命](Reference/completion.md)
- [診断とローカライズ](Reference/diagnostics.md)
- [JSON アダプター](Reference/json-adapters.md)
- [ネットワークリファレンス](Reference/README.md)
- [TLS 設定](Reference/tls.md)
- [WebSocket 圧縮](Reference/websocket-compression.md)
- [WebSocket CONNECT プロキシ](Reference/websocket-proxy.md)
- [有界 WebSocket 再接続](Reference/websocket-reconnect.md)
- [WebSocket メッセージと制御](Reference/websocket.md)

[Network](../../../../../VeroScriptNetwork/Resources/Docs/User/ja-JP/index.md)

[Boost](../../../../../Backend/VeroScriptBoost/Resources/Docs/User/ja-JP/index.md) · [Curl](../../../../../Backend/VeroScriptCurl/Resources/Docs/User/ja-JP/index.md)

0.6.1（`NET-01`）では、`set_backend("auto")` を指定したスクリプトの WebSocket クライアント／アップグレード／再接続呼び出しが、呼び出し用オプションコピー上で `"auto"` を選択済みプロバイダーの実際の記述子 ID へ解決します。明示 ID の一致判定と `"none"` 無効化は従来どおりです。

<!-- docs-navigation -->

---

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
