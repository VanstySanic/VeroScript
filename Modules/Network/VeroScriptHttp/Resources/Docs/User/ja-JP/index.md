# Http

フロントエンドの導入とバックエンド選択の共通ルールは [Network](../../../../../VeroScriptNetwork/Resources/Docs/User/ja-JP/index.md#backend-selection) で定義します。

`vs-http` · `VeroScript::Http`

- [HTTP クライアントポリシー](Reference/client-policy.md)
- [完了通知とプログラムの寿命](Reference/completion.md)
- [診断とローカライズ](Reference/diagnostics.md)
- [ファイルと原子的出力](Reference/files.md)
- [HTTP 応答チェーンと統計](Reference/http-trace.md)
- [JSON アダプター](Reference/json-adapters.md)
- [multipart の送信と解析](Reference/multipart.md)
- [ネットワークリファレンス](Reference/README.md)
- [HTTP ルーティング](Reference/routing.md)
- [SSE クライアント](Reference/sse-client.md)
- [有界バイトストリーム](Reference/streaming.md)
- [TLS 設定](Reference/tls.md)
- [HTTP から WebSocket への切り替え](Reference/upgrade.md)

[Network](../../../../../VeroScriptNetwork/Resources/Docs/User/ja-JP/index.md)

[Boost](../../../../../Backend/VeroScriptBoost/Resources/Docs/User/ja-JP/index.md) · [Curl](../../../../../Backend/VeroScriptCurl/Resources/Docs/User/ja-JP/index.md)

0.6.1（`NET-01`）では、`set_backend("auto")` を指定したスクリプトの HTTP サーバー／クライアントおよび SSE 呼び出しが、呼び出し用オプションコピー上で `"auto"` を選択済みプロバイダーの実際の記述子 ID へ解決します。明示 ID の一致判定と `"none"` 無効化は従来どおりです。

<!-- docs-navigation -->

---

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
