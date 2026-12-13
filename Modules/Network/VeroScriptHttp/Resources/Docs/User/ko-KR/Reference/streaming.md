# 유한 바이트 스트림

SendStream 은 Operation/Body/TryHead 를 반환하며 pending 은 false/오류 없음, head 는 불변이고 response.Body 중복 없이 끝에 BodyBytes/trailers 입니다. 버퍼는 ≥16 KiB 및 context 이하, 총 본문은 별도입니다. 완료 대기 전 전송 중 비웁니다. curl 블록 pause/replay 중복 없이 방향 독립, 다른 연결은 진행합니다. reader 취소/해제는 요청 취소이며 기존 바이트를 읽고 종결 오류를 얻습니다. 전체 TLS/curl/HTTP2/OS 메모리 cap 은 아닙니다.

업로드 리더는 한 소비자가 읽습니다. `UploadLength`를 지정하지 않으면 백엔드가 HTTP/1.1 프레이밍을 선택합니다. `MaxUploadBytes`의 기본값은 64 MiB입니다. 지정한 길이에 도달하기 전에 입력이 끝나면 실패합니다. `WouldBlock`이면 새 데이터를 쓰거나 쓰기 완료를 알릴 때까지 전송을 일시 정지합니다. 요청 전체에 한 번만 읽을 수 있는 업로드 소스를 사용하면 재사용, 버퍼 또는 멀티파트 본문과의 결합, `HEAD` 요청, 자동 리디렉션을 사용할 수 없습니다. 네이티브 `UploadFactory`를 사용하면 명시적으로 재전송할 수 있습니다. 멀티파트 본문에는 버퍼에 담긴 부분과 스트림 부분을 함께 넣을 수 있습니다. 백엔드가 `Content-Length`와 `Transfer-Encoding`을 설정하고 충돌하는 값을 거부합니다. 스크립트에서 `request.set_upload(reader, length)`를 호출할 때 두 인자를 모두 전달합니다. 길이를 모르면 `-1`을 사용합니다. `request.set_upload_limit(bytes)`로 업로드 한도를 지정합니다. `send_stream`이 반환하는 작업은 `operation()`, `body()`, `head_ready()`, `head()`를 제공하며 최종 응답은 `body_bytes()`를 제공합니다. VM 작업량은 제한되어 있습니다. `WouldBlock`이면 실행을 양보하고 `HostDriven` 모드에서는 I/O 처리를 계속합니다.

ReplyStream 은 헤더/고정 trailer 를 고정하고 BodySource 와 비어 있지 않은 Body 는 배타적입니다. 상태 0 Uncommitted/1 HeadersSent/2 BodyStreaming/3 Finished/4 Aborted, BodyBytes 는 완전 기록 블록입니다. 완료는 로컬 수락이며 원격 처리/보낸 바이트 rollback 이 아닙니다. HTTP1.1 미지 길이/trailer 는 chunked, 아니면 길이, 1.0 미지 길이는 close/trailer 불가입니다. HEAD 는 헤더, 204/304 는 본문 없음/소스 취소입니다. 길이 Protocol/상한 Limit, framing 재구성, trailer 에 framing/connection/routing 불가입니다. precommit 인수 오류는 exchange 미소비, 블록≤16 KiB 와 파이프 별도 계산, 실패/취소/기한은 close 입니다. ResponseTimeout 은 idle, options.Timeout 은 total 이며 SSE 는 total 만 해제할 수 있습니다. script reply_stream 길이/total -1, 같은 context, operation/state/body_bytes, trailer 는 제출 전입니다.

bStreamRequests 기본 false, true 는 헤더 뒤 Accept/빈 Request.Body/단일 BodyStream/Operation, 최종 body_bytes/trailers 와 불변 초기 head, 100-continue 후 읽기입니다. 기본 버퍼 64 KiB/총량 MaxStreamBodyBytes/블록≤16 KiB/용량입니다. 소비하거나 취소하고 본문과 응답 모두 종료 후 다음 요청, 이전 exchange 재사용은 불가입니다. 입출력 독립, 옵션 stream/buffer/body/header/pending/time/TLS 는 값 복사, 버퍼 모드의 stream 접근은 오류입니다.

Shutdown 은 신규 연결/요청/Accept 를 멈추고 미전달/idle 을 닫으며 전달한 exchange 는 grace 내 완료, 다음 요청 없음입니다. 만료 강제 bForced, ClosedConnections 는 시작 시 active 수로 물리 해제가 아닙니다. grace0–365 일과 total 기한, 취소/기한/Close 는 원래 오류, 동시 shutdown State, 이미 닫힘은 성공/0 입니다. 핸들을 유지하며 파괴는 Close 입니다. script shutdown/forced/connections 와 대소문자 무시 header/trailer 는 형식 결과 규칙을 따릅니다.

## 예제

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

[Http](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/ko-KR/index.md)

[en-US](../../en-US/Reference/streaming.md) · [de-DE](../../de-DE/Reference/streaming.md) · [es-ES](../../es-ES/Reference/streaming.md) · [fr-FR](../../fr-FR/Reference/streaming.md) · [it-IT](../../it-IT/Reference/streaming.md) · [ja-JP](../../ja-JP/Reference/streaming.md) · [ko-KR](streaming.md) · [pt-BR](../../pt-BR/Reference/streaming.md) · [ru-RU](../../ru-RU/Reference/streaming.md) · [zh-CN](../../zh-CN/Reference/streaming.md) · [zh-TW](../../zh-TW/Reference/streaming.md)
