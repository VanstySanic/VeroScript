# Http

Shared frontend installation and backend-selection rules are specified in [Network](../../../../../VeroScriptNetwork/Resources/Docs/User/en-US/index.md#backend-selection).

`vs-http` · `VeroScript::Http`

- [HTTP client policy](Reference/client-policy.md)
- [Completion and program lifetime](Reference/completion.md)
- [Diagnostics and localization](Reference/diagnostics.md)
- [Files and atomic output](Reference/files.md)
- [HTTP response chains and statistics](Reference/http-trace.md)
- [JSON adapters](Reference/json-adapters.md)
- [Multipart upload and parsing](Reference/multipart.md)
- [Network reference](Reference/README.md)
- [HTTP routing](Reference/routing.md)
- [SSE client](Reference/sse-client.md)
- [Bounded byte streams](Reference/streaming.md)
- [TLS configuration](Reference/tls.md)
- [HTTP to WebSocket upgrade](Reference/upgrade.md)

[Network](../../../../../VeroScriptNetwork/Resources/Docs/User/en-US/index.md)

[Boost](../../../../../Backend/VeroScriptBoost/Resources/Docs/User/en-US/index.md) · [Curl](../../../../../Backend/VeroScriptCurl/Resources/Docs/User/en-US/index.md)

In 0.6.1 (`NET-01`), script HTTP server, HTTP client, and SSE calls using `set_backend("auto")` resolve `"auto"` to the selected provider's actual descriptor ID on the per-call options copy while preserving explicit ID matching and `"none"` disable semantics.

<!-- docs-navigation -->

---

[en-US](index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
