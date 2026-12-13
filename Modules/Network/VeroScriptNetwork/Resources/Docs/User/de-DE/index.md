# Network

Installieren Sie die Frontend-Pakete für die von Ihnen genutzten APIs sowie die ausgewählten nativen Backends. `vs-boost` liefert `network` sowie die aktivierten HTTP-Server- und WebSocket-Dienste; `vs-curl` liefert `http-client`. Die Installation eines Frontends allein stellt keinen Transport bereit. Fehlende oder inkompatible Dienste melden einen Fehler.

<a id="backend-selection"></a>

In Skripten wählt `VS::Network::create_context_with_backend("boost", false)` den Executor explizit aus. Optionen für HTTP-Client/-Server, SSE und WebSocket nutzen `set_backend`, um den Umgebungsstandard zu überschreiben. Eine leere Anfrage erbt `services.<service>.backend`; fehlt dieser Wert, probiert `auto` aktivierte Provider in Reihenfolge ihrer Backend-ID aus. Explizites `auto` überschreibt einen konfigurierten Standard; `none` oder ein explizit leerer Konfigurationswert deaktiviert den Dienst. Fehlende erforderliche Dienste schlagen klar fehl; Laufzeitfehler wiederholen Operationen nicht auf einem anderen Backend. `boost` und `curl` sind Provider-IDs, keine festen Standards. C++-Konsumenten übergeben typisierte Dienstinstanzen; diese Skript-Auswahltokens ersetzen nicht den Instanz-Abgleichsvertrag der C++-Optionen.

`vs-network` · `VeroScript::Network`

- [Abschluss und Programmlebensdauer](Reference/completion.md)
- [Diagnosen und Lokalisierung](Reference/diagnostics.md)
- [Dateien und atomare Ausgabe](Reference/files.md)
- [Netzwerkreferenz](Reference/README.md)
- [Begrenzte Byte-Streams](Reference/streaming.md)
- [TLS-Konfiguration](Reference/tls.md)

[Boost](../../../../../Backend/VeroScriptBoost/Resources/Docs/User/de-DE/index.md) · [Curl](../../../../../Backend/VeroScriptCurl/Resources/Docs/User/de-DE/index.md) · [P2P](../../../../../VeroScriptP2P/Resources/Docs/User/de-DE/index.md) · [DataChannel](../../../../../Backend/VeroScriptDataChannel/Resources/Docs/User/de-DE/index.md)

## Auflösung von `"auto"`-Backends im Skript (0.6.1)

Wenn Skriptaufrufe für HTTP-Client/-Server, SSE oder WebSocket `set_backend("auto")` anfordern, wird die tatsächliche Deskriptor-ID des aufgelösten Providers vor der nativen Konstruktion in die Optionskopie pro Aufruf geschrieben (`NET-01`), wodurch wörtliche `"auto"`-Backend-Konfliktfehler vermieden werden, während expliziter Backend-ID-Abgleich und die Deaktivierungssemantik von `"none"` erhalten bleiben.

<!-- docs-navigation -->

---

[en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
