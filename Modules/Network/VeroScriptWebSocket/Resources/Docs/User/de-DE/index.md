# WebSocket

Gemeinsame Regeln zur Frontend-Installation und Backend-Auswahl sind in [Network](../../../../../VeroScriptNetwork/Resources/Docs/User/de-DE/index.md#backend-selection) festgelegt.

`vs-websocket` · `VeroScript::WebSocket`

- [Abschluss und Programmlebensdauer](Reference/completion.md)
- [Diagnosen und Lokalisierung](Reference/diagnostics.md)
- [JSON-Adapter](Reference/json-adapters.md)
- [Netzwerkreferenz](Reference/README.md)
- [TLS-Konfiguration](Reference/tls.md)
- [WebSocket-Kompression](Reference/websocket-compression.md)
- [WebSocket-CONNECT-Proxy](Reference/websocket-proxy.md)
- [Begrenzte WebSocket-Wiederverbindung](Reference/websocket-reconnect.md)
- [WebSocket-Nachrichten und Steuerframes](Reference/websocket.md)

[Network](../../../../../VeroScriptNetwork/Resources/Docs/User/de-DE/index.md)

[Boost](../../../../../Backend/VeroScriptBoost/Resources/Docs/User/de-DE/index.md) · [Curl](../../../../../Backend/VeroScriptCurl/Resources/Docs/User/de-DE/index.md)

Seit 0.6.1 (`NET-01`) lösen Skriptaufrufe für WebSocket-Client, Upgrade und Wiederverbindung, die `set_backend("auto")` verwenden, `"auto"` in der Optionskopie pro Aufruf zur tatsächlichen Deskriptor-ID des ausgewählten Providers auf, während expliziter ID-Abgleich und die Deaktivierungssemantik von `"none"` erhalten bleiben.

<!-- docs-navigation -->

---

[en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
