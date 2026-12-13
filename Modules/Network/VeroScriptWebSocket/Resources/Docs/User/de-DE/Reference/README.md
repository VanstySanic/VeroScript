# WebSocket — Netzwerkreferenz

Gemeinsame Regeln zur Frontend-Installation und Backend-Auswahl sind in [Network](../../../../../../VeroScriptNetwork/Resources/Docs/User/de-DE/index.md#backend-selection) festgelegt.

`vs-websocket` pinnt das passende `vs-network`; die native ID ist `websocket`, der Skript-Namensraum `VS::WebSocket`, das CMake-Target `VeroScript::WebSocket`, optional `VeroScript::WebSocketBindings` mit dem passenden Core. Laden Sie zuerst `network`, dann `websocket` und deklarieren Sie Abhängigkeiten. Eigenständiges WebSocket erfordert weder Http, curl noch Json. Optionale C++-JSON-Komposition verwendet `COMPONENTS Json`.

`FConnection` unterstützt `ws`/`wss`-Clients und -Server, Text/Binär, optionale Kompression, automatisches Pong und begrenzte Warteschlangen. Native Lesevorgänge laufen ohne ausstehendes Skript-`receive` weiter, sodass Ping und Close fortschreiten können. Die Kontextregeln für Operationen, Dispatch, Fristen, Lebensdauer und Kontingente gelten. Im Skript liefern `connect`/`listen` sowie die TLS-/`with_options`-Varianten protokollspezifische Operationen zurück; Zugriff mit falschem Ergebnistyp, bei unvollendeter oder fehlgeschlagener Operation schlägt fehl. Optionen sind Wert-Momentaufnahmen. Belassen Sie die gemeinsam genutzte `BoostRuntime` bei deployten nativen Providern; alle nativen Komponenten müssen zu Core, Build, Plattform und Toolchain passen.

- [Abschluss und Programmlebensdauer](completion.md)
- [Diagnosen und Lokalisierung](diagnostics.md)
- [JSON-Adapter](json-adapters.md)
- [TLS-Konfiguration](tls.md)
- [WebSocket-Kompression](websocket-compression.md)
- [WebSocket-CONNECT-Proxy](websocket-proxy.md)
- [Begrenzte WebSocket-Wiederverbindung](websocket-reconnect.md)
- [WebSocket-Nachrichten und Steuerframes](websocket.md)

<!-- docs-navigation -->

---

[WebSocket](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/de-DE/index.md)

[en-US](../../en-US/Reference/README.md) · [de-DE](README.md) · [es-ES](../../es-ES/Reference/README.md) · [fr-FR](../../fr-FR/Reference/README.md) · [it-IT](../../it-IT/Reference/README.md) · [ja-JP](../../ja-JP/Reference/README.md) · [ko-KR](../../ko-KR/Reference/README.md) · [pt-BR](../../pt-BR/Reference/README.md) · [ru-RU](../../ru-RU/Reference/README.md) · [zh-CN](../../zh-CN/Reference/README.md) · [zh-TW](../../zh-TW/Reference/README.md)
