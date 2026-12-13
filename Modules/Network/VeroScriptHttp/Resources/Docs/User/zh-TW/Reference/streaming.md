# 有界位元組串流

SendStream 提供 Operation/Body/TryHead，pending 是 false/無錯，頭不變，正文不另聚合 response.Body；終態有 BodyBytes/trailers。buffer 至少16 KiB、不超 context，總量另限；須邊傳邊排空再等待。curl 整塊 pause/replay 不重複、上下獨立、其他連線繼續。reader 取消/丟棄取消請求，先讀保有資料再報終錯，不限制完整 TLS/curl/HTTP2/OS 儲存。

上傳讀取端只允許一個讀取者。未指定 `UploadLength` 時，由後端選擇 HTTP/1.1 的分幀方式。`MaxUploadBytes` 預設為 64 MiB。若輸入在指定長度前結束，上傳會失敗。`WouldBlock` 會暫停傳輸，直到有新資料寫入或寫入端通知完成。用於整個請求的一次性上傳來源不得重複使用，也不能與緩衝本文、多部分本文、`HEAD` 或自動重新導向併用。原生 `UploadFactory` 可明確啟用重送。多部分本文可以同時包含緩衝與串流部分。後端負責設定 `Content-Length` 與 `Transfer-Encoding`，並拒絕衝突。在指令碼中，呼叫 `request.set_upload(reader, length)` 時須提供兩個引數，長度未知時傳入 `-1`。以 `request.set_upload_limit(bytes)` 設定上傳上限。`send_stream` 傳回的作業提供 `operation()`、`body()`、`head_ready()` 與 `head()`，最終回應提供 `body_bytes()`。VM 工作量受限。遇到 `WouldBlock` 時讓出執行權，並在 `HostDriven` 模式下持續驅動 I/O。

ReplyStream 快照頭/固定 trailer，BodySource 與非空 Body 互斥。狀態0 Uncommitted/1 HeadersSent/2 BodyStreaming/3 Finished/4 Aborted，BodyBytes 算完整寫出塊；完成只代表本地接受、不代表對端業務，已送不可回復。HTTP1.1 未知長/trailer 用 chunked、其他 Content-Length；1.0 未知長關閉、不支援 trailer；HEAD 僅頭、204/304 無正文且取消來源。長錯 Protocol、總限 Limit，framing 重建、trailer 禁 framing/連線/路由欄位；提交前引數失敗不消耗 exchange。傳輸塊≤16 KiB、管道另計，錯/取消/期限關閉；ResponseTimeout 為 idle、options.Timeout 為 total，SSE 可關 total 但總量仍限。腳本 reply_stream 長/總期限 -1、同 context、operation/state/body_bytes，trailer 提交前固定。

bStreamRequests 預設false，開啟後頭完成即 Accept，Request.Body 空、單消費 BodyStream/Operation，最終結果 body_bytes/trailers，初始頭不變，讀前100-continue。預設buffer64 KiB、總 MaxStreamBodyBytes、塊≤16 KiB/容量。持續排空或取消，正文與回應皆完成才下一請求，舊 exchange 不能重用。入出獨立，server options 的 stream/buffer/body/header/pending/time/TLS 按值；緩衝模式流存取失敗。

Shutdown 停新連線/請求/Accept，關未交付/idle，已交付在 grace 內完成且無下請求。到期強制 bForced，ClosedConnections 是開始活躍數、不表物理回收。grace0–365天與總期限皆適用；取消/逾時/Close 保原錯，並行shutdown為State、已關再呼成功0。保有server，解構等Close。腳本 shutdown/forced/connections 及不分大小寫 header/trailer 依型別結果。

## 範例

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

[Http](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/zh-TW/index.md)

[en-US](../../en-US/Reference/streaming.md) · [de-DE](../../de-DE/Reference/streaming.md) · [es-ES](../../es-ES/Reference/streaming.md) · [fr-FR](../../fr-FR/Reference/streaming.md) · [it-IT](../../it-IT/Reference/streaming.md) · [ja-JP](../../ja-JP/Reference/streaming.md) · [ko-KR](../../ko-KR/Reference/streaming.md) · [pt-BR](../../pt-BR/Reference/streaming.md) · [ru-RU](../../ru-RU/Reference/streaming.md) · [zh-CN](../../zh-CN/Reference/streaming.md) · [zh-TW](streaming.md)
