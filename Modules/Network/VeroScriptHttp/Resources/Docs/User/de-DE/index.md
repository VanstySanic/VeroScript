# Http

Gemeinsame Regeln zur Frontend-Installation und Backend-Auswahl sind in [Network](../../../../../VeroScriptNetwork/Resources/Docs/User/de-DE/index.md#backend-selection) festgelegt.

`vs-http` · `VeroScript::Http`

- [HTTP-Client-Richtlinie](Reference/client-policy.md)
- [Abschluss und Programmlebensdauer](Reference/completion.md)
- [Diagnosen und Lokalisierung](Reference/diagnostics.md)
- [Dateien und atomare Ausgabe](Reference/files.md)
- [HTTP-Antwortketten und Statistiken](Reference/http-trace.md)
- [JSON-Adapter](Reference/json-adapters.md)
- [Multipart-Upload und -Parsing](Reference/multipart.md)
- [Netzwerkreferenz](Reference/README.md)
- [HTTP-Routing](Reference/routing.md)
- [SSE-Client](Reference/sse-client.md)
- [Begrenzte Byte-Streams](Reference/streaming.md)
- [TLS-Konfiguration](Reference/tls.md)
- [HTTP-zu-WebSocket-Upgrade](Reference/upgrade.md)

[Network](../../../../../VeroScriptNetwork/Resources/Docs/User/de-DE/index.md)

[Boost](../../../../../Backend/VeroScriptBoost/Resources/Docs/User/de-DE/index.md) · [Curl](../../../../../Backend/VeroScriptCurl/Resources/Docs/User/de-DE/index.md)

Seit 0.6.1 (`NET-01`) lösen Skriptaufrufe für HTTP-Server, HTTP-Client und SSE, die `set_backend("auto")` verwenden, `"auto"` in der Optionskopie pro Aufruf zur tatsächlichen Deskriptor-ID des ausgewählten Providers auf, während expliziter ID-Abgleich und die Deaktivierungssemantik von `"none"` erhalten bleiben.

<!-- docs-navigation -->

---

[en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
