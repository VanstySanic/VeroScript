# SSE 用戶端

`FSseClient` 從有容量上限的 HTTP 本文串流讀取事件。由同一個邏輯呼叫端依序使用 `Poll`、存取方法及 `Close`，同一個用戶端不能同時接受多個呼叫。背景模式的網路上下文使用既有的 I/O 執行緒。使用 `HostDriven` 時，主程式仍需呼叫 `PollIo`。SSE 用戶端不為各連線新增執行緒，也不會在 I/O 執行緒上執行指令碼。

## 請求與事件

`FSseClient::Connect(context, options, error)` 向 `options.Request.Url` 發出初始請求。使用不含本文的 `GET`，並保留本文、上傳讀取端、重播工廠、上傳長度及多部分資料為未設定。用戶端設定 `Accept: text/event-stream` 並在重新連線時管理 `Last-Event-ID`。請求的 CA、Proxy 設定 和其他明確設定的限制仍然有效。

預設不限制請求總時間與本文總位元組數。等待回應標頭或本文資料時，閒置逾時為 60 秒。明確替換 `Request` 時，使用該請求的逾時與位元組限制。環形緩衝區預設為 256 KiB，每行 64 KiB，每個事件 1 MiB，每次 `Poll` 最多剖析 64 KiB。管線和剖析器的記憶體計入網路上下文的限制，取出的事件複本由呼叫端管理。

選用的 `FSseWork` 回呼只在單次 `Poll` 呼叫期間借用。它在開始時與每個輸入區塊處理前，以零成本檢查是否取消。之後只計入實際耗用的位元組，每個區塊最多 8 KiB。未耗用的位元組會在之後讀取時計入。回傳 `false` 時回報 `Cancelled`，一般回呼例外回報 `Callback`。指令碼取消或預算耗盡會以 VM 呼叫失敗傳回。

| `Poll` 結果 | 意義 |
| --- | --- |
| `0 / Pending` | 正在等待 I/O，或等待下次呼叫繼續剖析。 |
| `1 / EventReady` | 已收到完整的事件並更新 `Out`。 |
| `2 / Reconnecting` | 等待重新連線。 |
| `3 / Closed` | 明確關閉、網路上下文關閉、HTTP 204，或正常結束且不再重試。 |
| `4 / Failed` | 發生終止性錯誤，可透過 `Error` 取得。 |

只有 `EventReady` 會更新 `Out`。伺服器須回傳 HTTP 200 與 `text/event-stream` 媒體類型。HTTP 204 會停止重新連線。狀態碼或媒體類型無效時，`ResponseHead` 仍保留收到的狀態碼和回應標頭。EOF 不會補齊未完成的事件。

## 重新連線

預設首次重試間隔為 3 秒，最長 60 秒。`MaxReconnects` 是用戶端整個使用期間的重新連線次數上限，預設為 `UINT32_MAX`，設為 `0` 可停用自動重新連線。EOF、名稱解析、連線、讀取、寫入或逾時錯誤可觸發重試。通訊協定、設定、剖析上限和配置記憶體的錯誤會終止處理。重試次數用盡時，正常 EOF 傳回 `Closed`，網路錯誤則傳回 `Failed`。

伺服器的 `retry` 延遲會跨連線保留並受 `MaxReconnectDelay` 限制。讀到完整的空行分隔符號才會確定事件 ID，僅更新 ID 的情況也適用。沒有新 ID 的後續事件沿用上一個已確定的 ID。等待時間結束後，`Poll` 會發出重新連線請求。`Close` 可重複呼叫。重新連線時用戶端會傳送最近一次確定的事件 ID（若非空），後續傳送的事件由伺服器決定。

## 指令碼 API

使用 `VS::Http::make_sse_options()` 建立 `VS::Http::sse_options`。可呼叫 `set_limits(line_bytes, event_bytes, buffer_bytes, poll_bytes)`、`set_reconnect(initial_ms, maximum_ms, maximum_reconnects)`、`set_idle_timeout(milliseconds)`（`-1` 停用閒置逾時）、`set_request(request)` 和 `set_backend(id)`。

`VS::Http::connect_sse(context, url)` 與 `VS::Http::connect_sse_with_options(context, url, options)` 傳回 `VS::Http::sse_client`。URL 引數優先於選項中請求的 URL。以 `poll()` 推進處理，並以 `close()` 關閉。`poll()` 傳回 `1` 後可讀取 `event_data()`、`event_type()` 與 `event_id()`。其他存取方法包括 `last_event_id()`、`response_status()`、`reconnect_count()`、`reconnect_remaining()`（毫秒）、`error_code()`、`error()` 與傳回診斷 ID 的 `message_id()`。

伺服器若要持續傳送 SSE，請設定 `text/event-stream` 並使用 [`reply_stream`](streaming.md)。緩衝回應則使用 `create_response` 和 `reply_response`。

<!-- docs-navigation -->

---

[Http](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/zh-TW/index.md)

[en-US](../../en-US/Reference/sse-client.md) · [de-DE](../../de-DE/Reference/sse-client.md) · [es-ES](../../es-ES/Reference/sse-client.md) · [fr-FR](../../fr-FR/Reference/sse-client.md) · [it-IT](../../it-IT/Reference/sse-client.md) · [ja-JP](../../ja-JP/Reference/sse-client.md) · [ko-KR](../../ko-KR/Reference/sse-client.md) · [pt-BR](../../pt-BR/Reference/sse-client.md) · [ru-RU](../../ru-RU/Reference/sse-client.md) · [zh-CN](../../zh-CN/Reference/sse-client.md) · [zh-TW](sse-client.md)
