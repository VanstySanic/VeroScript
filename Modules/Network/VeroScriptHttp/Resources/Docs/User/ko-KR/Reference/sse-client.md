# SSE 클라이언트

`FSseClient`는 크기 제한이 있는 HTTP 본문 스트림에서 이벤트를 읽습니다. 한 논리적 호출자가 `Poll`, 접근자, `Close`를 사용하며 같은 클라이언트에서 동시에 호출하지 않습니다. 백그라운드 컨텍스트는 기존 I/O 스레드를 사용합니다. `HostDriven` 컨텍스트의 호스트는 계속 `PollIo`를 호출해야 합니다. 연결마다 스레드가 추가되지 않으며 I/O 스레드에서 스크립트를 실행하지 않습니다.

## 요청과 이벤트

`FSseClient::Connect(context, options, error)`는 `options.Request.Url`로 첫 요청을 시작합니다. 본문 없는 `GET`을 사용하고 본문, 업로드 리더, 재전송 팩터리, 업로드 길이 및 멀티파트 데이터는 지정하지 않습니다. 클라이언트가 `Accept: text/event-stream`을 설정하고 재연결 간에 `Last-Event-ID`를 관리합니다. 요청에 설정된 CA, 프록시와 그 밖의 명시적 제한은 유지됩니다.

기본적으로 요청 전체의 시간 제한과 총 본문 크기 제한은 없습니다. 응답 헤더나 본문 데이터를 기다리는 동안에는 60초의 유휴 시간 제한이 적용됩니다. `Request`를 명시적으로 바꾸면 해당 요청의 시간 및 바이트 제한을 사용합니다. 기본값은 링 버퍼 256 KiB, 줄당 64 KiB, 이벤트당 1 MiB, `Poll` 한 번당 처리량 64 KiB입니다. 파이프와 파서의 메모리는 컨텍스트 한도에 포함됩니다. 받은 이벤트 사본은 호출자가 관리합니다.

선택 사항인 `FSseWork` 콜백은 `Poll`이 한 번 실행되는 동안에만 빌려 씁니다. 시작할 때와 각 입력 블록을 처리하기 전에 비용 0으로 취소 여부를 확인하고, 이후 최대 8 KiB인 블록에서 실제로 소비한 바이트만 계산합니다. 남은 바이트는 나중에 읽을 때 계산합니다. `false`를 반환하면 `Cancelled`, 일반 콜백 예외가 발생하면 `Callback`으로 처리됩니다. 스크립트 취소와 예산 소진은 VM 호출 실패로 전달됩니다.

| `Poll` 결과 | 의미 |
| --- | --- |
| `0 / Pending` | I/O 또는 다음 호출의 처리 예산을 기다립니다. |
| `1 / EventReady` | 완전한 이벤트를 수신했고 `Out`이 갱신됩니다. |
| `2 / Reconnecting` | 재연결 대기 중입니다. |
| `3 / Closed` | 명시적 종료, 컨텍스트 종료, HTTP 204 또는 다시 시도하지 않는 EOF로 종료됐습니다. |
| `4 / Failed` | 최종 오류입니다. `Error`로 확인할 수 있습니다. |

`EventReady`일 때만 `Out`이 바뀝니다. 서버는 HTTP 200과 미디어 유형 `text/event-stream`을 반환해야 합니다. HTTP 204를 받으면 재연결을 중단합니다. 상태 코드나 미디어 유형이 잘못된 경우에도 `ResponseHead`에서 받은 상태와 헤더를 읽을 수 있습니다. EOF는 미완성 이벤트를 완료하지 않습니다.

## 재연결

기본 재시도 지연은 처음 3초, 최대 60초입니다. `MaxReconnects`는 클라이언트 수명 전체의 재연결 횟수 상한입니다. 기본값은 `UINT32_MAX`이며 `0`으로 자동 재연결을 끌 수 있습니다. EOF, 이름 확인, 연결, 읽기, 쓰기 또는 시간 초과로 재시도할 수 있습니다. 프로토콜, 구성, 파싱 한도, 메모리 할당 오류는 재시도하지 않습니다. 재시도 횟수가 소진되면 정상 EOF는 `Closed`, 네트워크 오류는 `Failed`가 됩니다.

서버의 `retry` 지연은 재연결 사이에 유지되며 `MaxReconnectDelay`를 넘지 않습니다. 완전한 빈 줄 구분자를 읽으면 이벤트 ID가 확정됩니다. ID만 갱신된 경우도 포함되며, 새 ID가 없는 후속 이벤트는 마지막 확정 ID를 사용합니다. 대기 시간이 지난 뒤 `Poll`에서 재연결 요청을 시작합니다. `Close`는 여러 번 호출해도 같은 효과를 냅니다. 재연결할 때 마지막 이벤트 ID가 비어 있지 않으면 전송합니다. 이후 전송할 이벤트는 서버가 결정합니다.

## 스크립트 API

`VS::Http::make_sse_options()`로 `VS::Http::sse_options`를 만듭니다. 설정 메서드는 `set_limits(line_bytes, event_bytes, buffer_bytes, poll_bytes)`, `set_reconnect(initial_ms, maximum_ms, maximum_reconnects)`, `set_idle_timeout(milliseconds)`(`-1`이면 비활성화), `set_request(request)`, `set_backend(id)`입니다.

`VS::Http::connect_sse(context, url)`과 `VS::Http::connect_sse_with_options(context, url, options)`는 `VS::Http::sse_client`를 반환합니다. URL 인자는 옵션에 담긴 요청의 URL보다 우선합니다. `poll()`로 처리를 진행하고 `close()`로 닫습니다. `poll()`이 `1`을 반환한 직후에 `event_data()`, `event_type()`, `event_id()`를 읽습니다. 다른 접근자로는 `last_event_id()`, `response_status()`, `reconnect_count()`, `reconnect_remaining()`(밀리초), `error_code()`, `error()`, 진단 ID를 반환하는 `message_id()`가 있습니다.

서버가 SSE 응답을 계속 전송하려면 `text/event-stream`을 설정하고 [`reply_stream`](streaming.md)을 사용합니다. 버퍼에 담긴 응답에는 `create_response`와 `reply_response`를 사용합니다.

<!-- docs-navigation -->

---

[Http](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/ko-KR/index.md)

[en-US](../../en-US/Reference/sse-client.md) · [de-DE](../../de-DE/Reference/sse-client.md) · [es-ES](../../es-ES/Reference/sse-client.md) · [fr-FR](../../fr-FR/Reference/sse-client.md) · [it-IT](../../it-IT/Reference/sse-client.md) · [ja-JP](../../ja-JP/Reference/sse-client.md) · [ko-KR](sse-client.md) · [pt-BR](../../pt-BR/Reference/sse-client.md) · [ru-RU](../../ru-RU/Reference/sse-client.md) · [zh-CN](../../zh-CN/Reference/sse-client.md) · [zh-TW](../../zh-TW/Reference/sse-client.md)
