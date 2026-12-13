# Http — Netzwerkreferenz

Gemeinsame Regeln zur Frontend-Installation und Backend-Auswahl sind in [Network](../../../../../../VeroScriptNetwork/Resources/Docs/User/de-DE/index.md#backend-selection) festgelegt.

`vs-http` hängt vom passenden `vs-network` ab, nicht von WebSocket oder JSON. Die native Registrierungs-ID ist `http`, der Skript-Namensraum `VS::Http`, das CMake-Target `VeroScript::Http`; die optionale Komponente `Bindings` liefert `VeroScript::HttpBindings` mit dem passenden Core. Laden Sie zuerst `network`, dann `http` und deklarieren Sie sichtbare Abhängigkeiten. Öffentliche native Header legen keine curl- oder Boost-Typen offen.

Die API stellt gepufferte und gestreamte Clients und Server, Routen, Multipart, SSE und Dateien bereit. Zu den Skript-Einstiegspunkten gehören `create_client`, `create_request`, `listen`, `create_response` und typisierter Zugriff auf Operationsergebnisse. Zeichenketten bewahren binäre NUL-Bytes. Optionen sind Wertekopien und werden beim Absenden als Momentaufnahme übernommen. Operationsfristen, Abschluss-Dispatch auf dem Ersteller-Thread, Abrechnung des belegten Speichers und Abbruch folgen Network. Ein HTTP-Status 4xx/5xx ist für sich genommen kein Transportfehler.

Formulare und reguläre Body-Setter ersetzen widersprüchliche Body-Modi. URL-kodierte Formulare verwenden explizit Formular-Prozentkodierung einschließlich Plus/Leerzeichen; Multipart bewahrt wiederholte Felder und Binärbytes. Gepufferte Serverantworten nutzen `response_builder` und `exchange.reply_response`; `add_header`/`set_header` bewahren ihre dokumentierte Duplikat-/Ersetzungssemantik. SSE-Reader und -Encoder arbeiten auf Ereignisdaten, ohne eine Wiederverbindungsschleife hinzuzufügen; verwenden Sie für Wiederverbindungen das Thema SSE-Client. Optionale C++-JSON-Komposition erfordert `COMPONENTS Json` und zwingt JSON nicht in das Basispaket.

- [HTTP-Client-Richtlinie](client-policy.md)
- [Abschluss und Programmlebensdauer](completion.md)
- [Diagnosen und Lokalisierung](diagnostics.md)
- [Dateien und atomare Ausgabe](files.md)
- [HTTP-Antwortketten und Statistiken](http-trace.md)
- [JSON-Adapter](json-adapters.md)
- [Multipart-Upload und -Parsing](multipart.md)
- [HTTP-Routing](routing.md)
- [SSE-Client](sse-client.md)
- [Begrenzte Byte-Streams](streaming.md)
- [TLS-Konfiguration](tls.md)
- [HTTP-zu-WebSocket-Upgrade](upgrade.md)

<!-- docs-navigation -->

---

[Http](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/de-DE/index.md)

[en-US](../../en-US/Reference/README.md) · [de-DE](README.md) · [es-ES](../../es-ES/Reference/README.md) · [fr-FR](../../fr-FR/Reference/README.md) · [it-IT](../../it-IT/Reference/README.md) · [ja-JP](../../ja-JP/Reference/README.md) · [ko-KR](../../ko-KR/Reference/README.md) · [pt-BR](../../pt-BR/Reference/README.md) · [ru-RU](../../ru-RU/Reference/README.md) · [zh-CN](../../zh-CN/Reference/README.md) · [zh-TW](../../zh-TW/Reference/README.md)
