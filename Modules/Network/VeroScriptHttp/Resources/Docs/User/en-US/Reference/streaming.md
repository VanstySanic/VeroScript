# Bounded byte streams

SendStream(request,buffer_bytes) returns an operation, Body and TryHead: pending head returns false without error, a ready head is immutable, and Body is not duplicated in response.Body. Final success includes BodyBytes/trailers. Queue capacity is at least 16 KiB and at most the context single-buffer cap; body limits are independent. Drain during transfer, not after waiting, to avoid backpressure deadlock. Full curl chunks pause/replay without double counting; upload/download pause independently, other connections progress. Reader cancellation/release cancels the request; queued bytes drain before a later terminal error. Quotas do not cap all TLS/curl/HTTP2/OS storage.

An upload reader has one consumer. When `UploadLength` is unspecified, the backend chooses the HTTP/1.1 framing. `MaxUploadBytes` defaults to 64 MiB. If the source ends before the specified length, the upload fails. `WouldBlock` pauses the transfer until the source receives more data or is finished. A top-level one-shot upload cannot be reused, combined with a buffered or multipart body, sent with `HEAD` or redirected automatically. Native `UploadFactory` enables explicit replay. A multipart body can contain both buffered parts and stream parts. The backend sets `Content-Length` and `Transfer-Encoding` and rejects conflicts. In scripts, call `request.set_upload(reader, length)` with both arguments and pass `-1` for an unknown length. Use `request.set_upload_limit(bytes)` to set the upload limit. `send_stream` exposes `operation()`, `body()`, `head_ready()` and `head()` on the returned stream operation. The final response exposes `body_bytes()`. VM work remains bounded. Yield on `WouldBlock` and continue driving I/O in `HostDriven` mode.

ReplyStream snapshots response headers/fixed trailers and consumes one BodySource; nonempty response.Body conflicts with a reader. States 0 Uncommitted, 1 HeadersSent, 2 BodyStreaming, 3 Finished, 4 Aborted. BodyBytes counts fully written blocks. Completion means local acceptance, not remote application processing; sent bytes cannot roll back. HTTP/1.1 uses chunked for unknown length/trailers, otherwise Content-Length; HTTP/1.0 unknown length closes, no trailers. HEAD sends representation headers only, 204/304 no body and cancels input. Wrong length is Protocol, excess MaxStreamBodyBytes Limit. Framing/Trailer headers are rebuilt; trailers cannot carry framing/connection/routing fields. Invalid precommit arguments do not consume the exchange. Transfer chunks are at most 16 KiB, separately charged from pipe capacity. Failure/cancel/timeout/source close ends the connection. ResponseTimeout is idle, options.Timeout total from submission; long SSE can explicitly disable total but still obey byte limits. Script reply_stream(response,reader,length,total_timeout) uses -1 for unknown/unlimited, same-context pipe, operation/state/body_bytes; add_trailer/set_trailer precede submission.

Server bStreamRequests defaults false. Enabled Accept returns after headers, with empty Request.Body, single-reader BodyStream and BodyOperation; final request_body_result supplies body_bytes and trailers, without mutating early headers. Expect:100-continue precedes reading. RequestStreamBufferBytes defaults 64 KiB; MaxStreamBodyBytes limits totals, chunks at most 16 KiB/capacity. Drain or cancel the reader. Next requests wait for both body and response; old exchanges cannot reply to later requests. Input/output streams progress independently. Script server_options controls stream_requests/request_stream_buffer_bytes/max_stream_body_bytes, normal body/header/pending/time limits and TLS by value. Buffered exchanges reject body-stream access; strings preserve NUL.

server.Shutdown(grace,operation_options) stops new connections/requests and pending Accepts, closes unaccepted/idle work, and lets delivered exchanges drain within grace without another request. Expiry forces close (bForced); ClosedConnections counts active connections at shutdown start, not physical resource release. Grace is 0–365 days; operation total deadline also applies. Cancel/timeout/Close ends work with its original error. Concurrent shutdown reports State; already closed repeats successfully with 0 connections. Retain the server handle; destruction is Close. Script shutdown(grace_ms,total_timeout_ms), shutdown_forced/shutdown_connections and case-insensitive header/trailer queries follow typed-result rules.

## Examples

```VeroScript
VS::Network::byte_pipe output = VS::Network::create_byte_pipe(context, 65536);
VS::Http::response_builder response = VS::Http::create_response(200, "");
response.set_header("Content-Type", "text/event-stream");
VS::Http::response_stream_operation sending = exchange.reply_stream(response, output.reader(), -1, -1);
VS::Network::writable_stream writer = output.writer();
writer.write(VS::Http::encode_sse("hello", "", ""));
// On WouldBlock yield; retry the unaccepted suffix on a later tick.
writer.finish();
```

<!-- docs-navigation -->

---

[Http](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/en-US/index.md)

[en-US](streaming.md) · [de-DE](../../de-DE/Reference/streaming.md) · [es-ES](../../es-ES/Reference/streaming.md) · [fr-FR](../../fr-FR/Reference/streaming.md) · [it-IT](../../it-IT/Reference/streaming.md) · [ja-JP](../../ja-JP/Reference/streaming.md) · [ko-KR](../../ko-KR/Reference/streaming.md) · [pt-BR](../../pt-BR/Reference/streaming.md) · [ru-RU](../../ru-RU/Reference/streaming.md) · [zh-CN](../../zh-CN/Reference/streaming.md) · [zh-TW](../../zh-TW/Reference/streaming.md)
