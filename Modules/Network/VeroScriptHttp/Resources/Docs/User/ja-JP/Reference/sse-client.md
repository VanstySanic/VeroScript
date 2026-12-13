# SSE クライアント

`FSseClient` は容量制限のある HTTP 本文ストリームからイベントを読み取ります。`Poll`、アクセサー、`Close` は、同じクライアントについて単一の論理的な呼び出し元から順に呼び出します。バックグラウンドコンテキストは既存の I/O スレッドを使います。`HostDriven` コンテキストではホストが引き続き `PollIo` を呼び出します。接続ごとのスレッドは追加されず、I/O スレッド上でスクリプトを実行することもありません。

## リクエストとイベント

`FSseClient::Connect(context, options, error)` は `options.Request.Url` への最初のリクエストを開始します。本文のない `GET` を指定します。本文、アップロード用リーダー、再送用ファクトリー、アップロード長、マルチパートデータは指定できません。クライアントが `Accept: text/event-stream` を設定し、再接続をまたいで `Last-Event-ID` を管理します。CA、プロキシ、明示的に指定したその他の制限は元のリクエストから引き継ぎます。

既定ではリクエスト全体のタイムアウトと本文の総バイト数に上限はありません。応答ヘッダーや本文データを待つ間のアイドルタイムアウトは 60 秒です。`Request` を明示的に置き換えると、そのリクエストのタイムアウトとバイト数制限を使います。既定値はリングバッファーが 256 KiB、1 行が 64 KiB、1 イベントが 1 MiB、`Poll` 1 回あたりの解析が 64 KiB です。パイプとパーサーのメモリーはコンテキストが計上し、受け取ったイベントのコピーは呼び出し元が管理します。

任意の `FSseWork` コールバックは `Poll` 1 回の間だけ借用されます。開始時と各入力ブロックの解析前に消費量 0 でキャンセルを確認し、その後は最大 8 KiB のブロックごとに実際に消費したバイト数だけを計上します。未消費のバイトは後続の呼び出しで読み取ったときに計上します。戻り値が `false` なら `Cancelled`、通常のコールバック例外なら `Callback` になります。スクリプトでのキャンセルや予算の枯渇は VM 呼び出しの失敗として伝わります。

| `Poll` の結果 | 意味 |
| --- | --- |
| `0 / Pending` | I/O または次回の解析を待っています。 |
| `1 / EventReady` | 完全なイベントを受信し、`Out` が更新されました。 |
| `2 / Reconnecting` | 再接続の待機中です。 |
| `3 / Closed` | 明示的な終了、コンテキストの終了、HTTP 204、または再試行のない EOF で終了しました。 |
| `4 / Failed` | 回復不能なエラーです。`Error` から取得できます。 |

`Out` は `EventReady` の場合だけ更新されます。サーバーには HTTP 200 とメディアタイプ `text/event-stream` が必要です。HTTP 204 を受け取ると再接続を終了します。ステータスやメディアタイプが無効な場合も、`ResponseHead` に受信済みのステータスとヘッダーが残ります。EOF で未完のイベントが補完されることはありません。

## 再接続

再試行までの既定の待ち時間は初回が 3 秒、最大が 60 秒です。`MaxReconnects` はクライアントの使用期間を通じた再接続回数の上限です。既定値は `UINT32_MAX` で、`0` にすると自動再接続が無効になります。EOF、名前解決、接続、読み書き、タイムアウトは再試行の対象です。プロトコル、設定、解析上限、メモリー割り当てのエラーは再試行しません。再試行回数を使い切ると、正常な EOF は `Closed`、ネットワークエラーは `Failed` になります。

サーバーの `retry` の待ち時間は再接続後も保持され、`MaxReconnectDelay` を上限とします。完全な空行区切りを読み取った時点でイベント ID が確定します。ID だけの更新も対象で、新しい ID を持たない後続のイベントは確定済みの ID を引き継ぎます。再接続リクエストは待ち時間が過ぎた後の `Poll` で開始します。`Close` は繰り返し呼び出せます。再接続時は最後のイベント ID が空でなければ送信します。その後に送るイベントはサーバーが決定します。

## スクリプト API

`VS::Http::make_sse_options()` で `VS::Http::sse_options` を作成します。設定メソッドは `set_limits(line_bytes, event_bytes, buffer_bytes, poll_bytes)`、`set_reconnect(initial_ms, maximum_ms, maximum_reconnects)`、`set_idle_timeout(milliseconds)`（`-1` で無効化）、`set_request(request)`、`set_backend(id)` です。

`VS::Http::connect_sse(context, url)` と `VS::Http::connect_sse_with_options(context, url, options)` は `VS::Http::sse_client` を返します。URL 引数は設定したリクエストの URL より優先されます。`poll()` で処理を進め、`close()` で終了します。`event_data()`、`event_type()`、`event_id()` は `poll()` が `1` を返した直後に読み取ります。ほかに `last_event_id()`、`response_status()`、`reconnect_count()`、`reconnect_remaining()`（ミリ秒）、`error_code()`、`error()`、診断 ID を返す `message_id()` が使えます。

サーバーから SSE を継続して送るには、`text/event-stream` を設定して [`reply_stream`](streaming.md) を使います。バッファーにまとめた応答には `create_response` と `reply_response` を使います。

<!-- docs-navigation -->

---

[Http](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/ja-JP/index.md)

[en-US](../../en-US/Reference/sse-client.md) · [de-DE](../../de-DE/Reference/sse-client.md) · [es-ES](../../es-ES/Reference/sse-client.md) · [fr-FR](../../fr-FR/Reference/sse-client.md) · [it-IT](../../it-IT/Reference/sse-client.md) · [ja-JP](sse-client.md) · [ko-KR](../../ko-KR/Reference/sse-client.md) · [pt-BR](../../pt-BR/Reference/sse-client.md) · [ru-RU](../../ru-RU/Reference/sse-client.md) · [zh-CN](../../zh-CN/Reference/sse-client.md) · [zh-TW](../../zh-TW/Reference/sse-client.md)
