# WebSocket

Shared frontend installation and backend-selection rules are specified in [Network](../../../../../VeroScriptNetwork/Resources/Docs/User/en-US/index.md#backend-selection).

`vs-websocket` · `VeroScript::WebSocket`

- [Completion and program lifetime](Reference/completion.md)
- [Diagnostics and localization](Reference/diagnostics.md)
- [JSON adapters](Reference/json-adapters.md)
- [Network reference](Reference/README.md)
- [TLS configuration](Reference/tls.md)
- [WebSocket compression](Reference/websocket-compression.md)
- [WebSocket CONNECT proxy](Reference/websocket-proxy.md)
- [Bounded WebSocket reconnect](Reference/websocket-reconnect.md)
- [WebSocket messages and control frames](Reference/websocket.md)

[Network](../../../../../VeroScriptNetwork/Resources/Docs/User/en-US/index.md)

[Boost](../../../../../Backend/VeroScriptBoost/Resources/Docs/User/en-US/index.md) · [Curl](../../../../../Backend/VeroScriptCurl/Resources/Docs/User/en-US/index.md)

In 0.6.1 (`NET-01`), script WebSocket client, upgrade, and reconnect calls using `set_backend("auto")` resolve `"auto"` to the selected provider's actual descriptor ID on the per-call options copy while preserving explicit ID matching and `"none"` disable semantics.

<!-- docs-navigation -->

---

[en-US](index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
