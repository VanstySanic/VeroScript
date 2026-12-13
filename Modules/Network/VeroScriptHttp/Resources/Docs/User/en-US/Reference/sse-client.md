# SSE client

`FSseClient` reads events from a bounded HTTP body stream. Use `Poll`, the accessors and `Close` from one logical caller, with no concurrent calls on the same client. A background context uses its existing I/O threads. With a `HostDriven` context, the host still calls `PollIo`. The SSE client adds no thread per connection and runs no script on an I/O thread.

## Request and events

`FSseClient::Connect(context, options, error)` starts the initial request to `options.Request.Url`. It accepts a bodyless `GET`. Leave the body, upload reader, upload factory, upload length and multipart data unset. The client sets `Accept: text/event-stream` and manages `Last-Event-ID` across reconnects. The request keeps its CA, proxy and other explicit limits.

By default the request has no total timeout or body-byte limit. The idle timeout is 60 seconds and covers waits for response headers and body data. Replacing `Request` explicitly uses that request's own timeout and byte limits. The defaults are a 256 KiB ring buffer, 64 KiB per line, 1 MiB per event and 64 KiB of parsing per `Poll`. The context accounts for pipe and parser storage. The caller owns the event copies it receives.

The optional `FSseWork` callback is borrowed for one `Poll` call. It checks cancellation with zero units at entry and before processing each input block, then charges only bytes consumed, in blocks of at most 8 KiB. Unconsumed bytes are charged when a later call reads them. Returning `false` reports `Cancelled`. Ordinary callback exceptions report `Callback`. Script cancellation and budget exhaustion propagate as VM call failures.

| `Poll` result | Meaning |
| --- | --- |
| `0 / Pending` | Waiting for I/O or the next parsing budget. |
| `1 / EventReady` | A complete event is available and `Out` is updated. |
| `2 / Reconnecting` | Waiting before reconnecting. |
| `3 / Closed` | Closed explicitly, by the context, by HTTP 204, or by EOF without another retry. |
| `4 / Failed` | A terminal failure is available through `Error`. |

Only `EventReady` updates `Out`. The server must return HTTP 200 with media type `text/event-stream`. HTTP 204 stops reconnecting. For an invalid status or media type, `ResponseHead` retains the received response headers and status. EOF does not complete an unfinished event.

## Reconnection

The initial retry delay is 3 seconds and the maximum is 60 seconds by default. `MaxReconnects` counts attempts over the client's lifetime, defaults to `UINT32_MAX` and disables automatic reconnect at `0`. EOF, name resolution, connection, read, write and timeout failures can trigger a retry. Protocol, configuration, parsing limit and allocation failures are terminal. With retries exhausted, a normal EOF becomes `Closed` and a network error becomes `Failed`.

The server's `retry` delay persists across reconnects and is capped by `MaxReconnectDelay`. A complete blank-line separator commits the event ID, including an update with only an ID. Later events without a new ID inherit it. Reconnection requests start in `Poll` after the delay. `Close` is idempotent. The client sends the last nonempty event ID on the next connection. The server determines which events to send.

## Script API

Create `VS::Http::sse_options` with `VS::Http::make_sse_options()`. Its setters are `set_limits(line_bytes, event_bytes, buffer_bytes, poll_bytes)`, `set_reconnect(initial_ms, maximum_ms, maximum_reconnects)`, `set_idle_timeout(milliseconds)` (`-1` disables the idle timeout), `set_request(request)` and `set_backend(id)`.

`VS::Http::connect_sse(context, url)` and `VS::Http::connect_sse_with_options(context, url, options)` return an `VS::Http::sse_client`. The URL argument overrides the URL in the supplied request. Use `poll()` to advance it and `close()` to stop. Read `event_data()`, `event_type()` and `event_id()` after `poll()` returns `1`. The other accessors are `last_event_id()`, `response_status()`, `reconnect_count()`, `reconnect_remaining()` (milliseconds), `error_code()`, `error()` and the diagnostic identifier `message_id()`.

For a continuous SSE response on the server, use [`reply_stream`](streaming.md) with `text/event-stream`. For a buffered response, use `create_response` and `reply_response`.

<!-- docs-navigation -->

---

[Http](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/en-US/index.md)

[en-US](sse-client.md) · [de-DE](../../de-DE/Reference/sse-client.md) · [es-ES](../../es-ES/Reference/sse-client.md) · [fr-FR](../../fr-FR/Reference/sse-client.md) · [it-IT](../../it-IT/Reference/sse-client.md) · [ja-JP](../../ja-JP/Reference/sse-client.md) · [ko-KR](../../ko-KR/Reference/sse-client.md) · [pt-BR](../../pt-BR/Reference/sse-client.md) · [ru-RU](../../ru-RU/Reference/sse-client.md) · [zh-CN](../../zh-CN/Reference/sse-client.md) · [zh-TW](../../zh-TW/Reference/sse-client.md)
