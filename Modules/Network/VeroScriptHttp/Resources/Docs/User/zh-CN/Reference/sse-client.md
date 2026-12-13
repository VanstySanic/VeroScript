# SSE 客户端

`VeroScriptHttpSseClient.h` 中的 `FSseClient` 从有界 HTTP 正文流读取事件。同一个逻辑调用方依次使用 `Poll`、访问器和 `Close`，同一客户端上的调用不能并发。后台上下文使用已有的 I/O 线程。使用 `HostDriven` 上下文时，宿主仍需调用 `PollIo`。SSE 客户端不会为每个连接创建线程，也不会在 I/O 线程上执行脚本。

## 请求与事件

`FSseClient::Connect(context, options, error)` 向 `options.Request.Url` 发起初始请求。使用无正文的 `GET`，不要设置正文、上传读取器、重放工厂、上传长度或多部分数据。客户端设置 `Accept: text/event-stream`，并在重连时管理 `Last-Event-ID`。请求的 CA、代理和其他显式限制保持有效。

默认不设请求总超时或正文总字节上限。空闲超时为 60 秒，适用于等待响应头和等待正文数据。显式替换 `Request` 时，使用所提供请求的超时和字节限制。默认环形缓冲区为 256 KiB，单行为 64 KiB，单个事件为 1 MiB，单次 `Poll` 最多解析 64 KiB。管道和解析器的内存计入上下文，取出的事件副本由调用方管理。

可选的 `FSseWork` 回调只在本次 `Poll` 调用中借用。调用开始及解析每块输入前以零开销检查取消，随后按实际消耗的字节数计费，每块最多 8 KiB。未消耗的尾部在之后读取时计费。回调返回 `false` 时报告 `Cancelled`，普通回调异常报告 `Callback`。脚本取消或预算耗尽会作为 VM 调用失败传播。

| `Poll` 结果 | 含义 |
| --- | --- |
| `0 / Pending` | 等待 I/O，或等到下次调用继续解析。 |
| `1 / EventReady` | 收到完整事件并更新 `Out`。 |
| `2 / Reconnecting` | 等待重连。 |
| `3 / Closed` | 显式关闭、上下文关闭、HTTP 204，或正常结束且不再重试。 |
| `4 / Failed` | 发生终止性错误，可通过 `Error` 查询。 |

只有 `EventReady` 更新 `Out`。服务器须返回 HTTP 200，并将媒体类型设为 `text/event-stream`。收到 HTTP 204 时停止重连。状态码或媒体类型无效时，`ResponseHead` 仍保留已收到的状态码和响应头。EOF 不会补全未完成的事件。

## 重连

默认初始间隔为 3 秒，最长间隔为 60 秒。`MaxReconnects` 是客户端生命周期内的重连次数上限，默认为 `UINT32_MAX`，设为 `0` 可关闭自动重连。正常 EOF、域名解析、连接、读写或超时错误可以触发重试。协议、配置、解析限额或分配失败会终止接收。重试用尽时，正常 EOF 返回 `Closed`，网络错误返回 `Failed`。

服务端的 `retry` 跨连接保留，并受 `MaxReconnectDelay` 限制。收到完整的空行分隔符时提交事件 ID，包括仅更新 ID 的情况。后续没有新 ID 的事件继承已提交的 ID。等待间隔结束后，重连请求由 `Poll` 发起。`Close` 可以重复调用。重连时客户端发送最近一个已提交的事件 ID（若非空），由服务端决定接下来发送哪些事件。

## 脚本

通过 `VS::Http::make_sse_options()` 创建 `VS::Http::sse_options`，可调用 `set_limits(line_bytes, event_bytes, buffer_bytes, poll_bytes)`、`set_reconnect(initial_ms, maximum_ms, maximum_reconnects)`、`set_idle_timeout(milliseconds)`（`-1` 关闭空闲超时）、`set_request(request)` 和 `set_backend(id)`。

`VS::Http::connect_sse(context, url)` 和 `VS::Http::connect_sse_with_options(context, url, options)` 返回 `VS::Http::sse_client`。URL 参数覆盖选项中请求的 URL。调用 `poll()` 推进处理，调用 `close()` 关闭。`poll()` 返回 `1` 后可读取 `event_data()`、`event_type()` 和 `event_id()`。其他访问器包括 `last_event_id()`、`response_status()`、`reconnect_count()`、`reconnect_remaining()`（毫秒）、`error_code()`、`error()` 和返回诊断 ID 的 `message_id()`。

服务端持续发送 SSE 时，使用 [`reply_stream`](streaming.md) 并设置 `text/event-stream`。缓冲响应使用 `create_response` 和 `reply_response`。

<!-- docs-navigation -->

---

[Http](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/zh-CN/index.md)

[en-US](../../en-US/Reference/sse-client.md) · [de-DE](../../de-DE/Reference/sse-client.md) · [es-ES](../../es-ES/Reference/sse-client.md) · [fr-FR](../../fr-FR/Reference/sse-client.md) · [it-IT](../../it-IT/Reference/sse-client.md) · [ja-JP](../../ja-JP/Reference/sse-client.md) · [ko-KR](../../ko-KR/Reference/sse-client.md) · [pt-BR](../../pt-BR/Reference/sse-client.md) · [ru-RU](../../ru-RU/Reference/sse-client.md) · [zh-CN](sse-client.md) · [zh-TW](../../zh-TW/Reference/sse-client.md)
