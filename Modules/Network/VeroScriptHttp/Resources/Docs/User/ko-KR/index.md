# Http

공통 프런트엔드 설치와 백엔드 선택 규칙은 [Network](../../../../../VeroScriptNetwork/Resources/Docs/User/ko-KR/index.md#backend-selection)에 정의합니다.

`vs-http` · `VeroScript::Http`

- [HTTP 클라이언트 정책](Reference/client-policy.md)
- [완료 알림과 프로그램 수명](Reference/completion.md)
- [진단과 현지화](Reference/diagnostics.md)
- [파일과 원자적 출력](Reference/files.md)
- [HTTP 응답 체인과 통계](Reference/http-trace.md)
- [JSON 어댑터](Reference/json-adapters.md)
- [multipart 전송과 파싱](Reference/multipart.md)
- [네트워크 참조](Reference/README.md)
- [HTTP 라우팅](Reference/routing.md)
- [SSE 클라이언트](Reference/sse-client.md)
- [유한 바이트 스트림](Reference/streaming.md)
- [TLS 구성](Reference/tls.md)
- [HTTP에서 WebSocket으로 전환](Reference/upgrade.md)

[Network](../../../../../VeroScriptNetwork/Resources/Docs/User/ko-KR/index.md)

[Boost](../../../../../Backend/VeroScriptBoost/Resources/Docs/User/ko-KR/index.md) · [Curl](../../../../../Backend/VeroScriptCurl/Resources/Docs/User/ko-KR/index.md)

0.6.1(`NET-01`)에서는 `set_backend("auto")`를 사용하는 스크립트 HTTP 서버/클라이언트 및 SSE 호출이 호출별 옵션 사본에서 `"auto"`를 선택된 공급자의 실제 디스크립터 ID로 해석하며, 명시적 ID 일치 검사와 `"none"` 비활성화 의미는 유지됩니다.

<!-- docs-navigation -->

---

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
