# Network — Netzwerkreferenz

Gemeinsame Regeln zur Frontend-Installation und Backend-Auswahl sind in [Network](../index.md#backend-selection) festgelegt.

`vs-network` stellt Kontexte, Operationen, URLs, DNS, TCP/UDP, Byte-Pipes, Dateiausführung und gemeinsames TLS bereit; Http und WebSocket bleiben eigenständige Module. Die native Registrierungs-ID ist `network`, der Skript-Namensraum `VS::Network`, das CMake-Target `VeroScript::Network`. Bindings erfordern das passende Core; ein natives SDK erfordert kein Core. Http und WebSocket pinnen das passende Network-Paket; deklarieren Sie für eine Offline-Installation dessen lokales Archiv explizit.

`FUrl::TryResolve` folgt RFC 3986 Abschnitt 5 für authority-basierte Netzwerk-URLs. Nur wörtliche Punktsegmente im Pfad werden normalisiert; wiederholte Schrägstriche, Prozent-Escapes sowie Punkte in Query/Fragment bleiben erhalten. Eine leere Query unterscheidet sich von einer fehlenden Query; eine leere Referenz erbt die Query und entfernt das alte Fragment. Eine Authority mit leerem Pfad wird zu `/`; opake URIs wie `g:h` werden abgelehnt. Ein Fehlschlag bewahrt die Ausgabe. Prozentkodierung erfolgt einmal pro Byte; der Formularmodus bildet Plus/Leerzeichen explizit ab, und Zeichenketten bewahren NUL.

Der Hintergrundmodus betreibt einen nativen E/A-Thread pro Kontext; `HostDriven` erfordert begrenztes `PollIo` auf dem Ersteller-Thread. `PollIo` ruft niemals Callbacks auf und kann nicht rekursieren. `Dispatch` führt Callbacks auf dem Ersteller-Thread in stabilen Batches aus; genau eine Abschlussregistrierung und ein Dispatch pro Operation. Die Veröffentlichung des Endzustands kann der Einfügung in die Warteschlange vorausgehen, treiben Sie also weiterhin E/A und Dispatch an. Eine fehlgeschlagene Abschlussregistrierung kann wiederholt werden, wenn die Warteschlangenallokation fehlschlug. Ein Allokationsfehler im Dispatch bewahrt Warteschlange und Kontingent und meldet `0`/`Allocation`. Callback-Fehler behalten auch bei fehlgeschlagener Textallokation einen strukturierten Code bei.

`Wait` beobachtet lediglich: `0 Completed`, `1 WaitTimedOut` (kein Abbruch), `2 RequiresPoll` für unvollendete `HostDriven`-Arbeit. Timeouts sind Millisekunden, `-1` unbegrenzt, `0` sofort; Operationsfristen umfassen die Wartezeit in der Warteschlange ab Einreichung. Abbruch und Abschluss veröffentlichen genau einen Endzustand. `Result<T>` muss zum abgeschlossenen Ergebnis passen; Zugriffe bei ausstehender, fehlgeschlagener oder typfremder Operation schlagen fehl. `Shutdown` bricht Arbeit ab und schließt registrierte Ressourcen; beibehaltene Ergebnisse und Code-Owner können den öffentlichen Kontext überleben, aber keine E/A fortsetzen.

`MaxRetainedBytes` beträgt standardmäßig 256 MiB für verwaltete Anwendungspuffer, Pipes, Warteschlangen, Protokoll-Bodys und beibehaltene Ergebnisse. Logischer Abschluss oder `Shutdown` gibt extern gehaltene Daten nicht vorzeitig frei. `MemoryUsage` stellt `retained`/`peak`/`limit` bereit (im Skript `retained_bytes`/`peak_retained_bytes`/`memory_limit`). Es ist kein hartes Limit für RSS, Betriebssystem, Backend, Allokator, Aufruferkopien oder temporäre Reallokationen. Ein `Allocation`- oder `Internal`-Fehler des Executors schließt den Kontext und weckt Arbeit auf; fahren Sie dennoch normal mit `Shutdown` herunter und zerstören Sie ihn. Die Bereinigung erfolgt ohne neue Operationsliste oder Fehlerstring-Allokation. Native DNS- und Dateiaufrufe können einen logischen Abbruch überleben und das physische Herunterfahren verzögern; verzögertes Schließen innerhalb von `PollIo` kann auf native Arbeit warten.

TCP erlaubt ein aktives Lesen sowie eine begrenzte serielle Schreibwarteschlange; `MaxQueuedWrites` und `MaxBufferBytes` begrenzen Anzahl und Bytes. Das Abbrechen eines eingereihten Schreibvorgangs entfernt nur diesen, das Abbrechen eines aktiven System-Lese-/-Schreibvorgangs schließt den Socket und weitere Arbeit. `FTcpListener` unterstützt asynchrones `Accept` und idempotentes `Close`. UDP bewahrt leere Datagramme; `Receive` meldet kopierte und ursprüngliche Größen sowie Kürzung. `SetBroadcast` und `JoinMulticast`/`LeaveMulticast` wählen Schnittstellen explizit; die tatsächliche Zustellung hängt von Plattform und Netzwerk ab.

Skript: `parse_url`/`resolve_url` liefern `scheme`/`host`/`port`/`path`/`query`/`fragment`/`has_query`/`has_fragment`/`explicit_port`/`ipv6`/`authority`/`target`/`to_string`/`without_fragment`. `percent_encode`/`decode` akzeptieren einen expliziten Formularmodus. `create_context(host_driven)`, `resolve`, `connect`, `listen`, `bind_udp` liefern typisierte Handles/Operationen; Sockets bieten asynchrones `send`/`receive`/`accept` und `close`. `operation` bietet `done`/`state`/`cancel`/`error`/`error_code`/`message_id`/`wait` sowie typisierte Ergebnisse; Zähler sind geprüfte `int64`. Alle Handles halten Kontext und Code über die tatsächliche Ressourcenlebensdauer hinweg am Leben. `RetainCodeOwner` dedupliziert gemeinsame Eigentümerschaft (einschließlich Null-Alias-Handles), nicht rohe Adressen; nackte Zeiger ohne Kontrollblock sind ungültige Owner.

Laden Sie Network vor den gewählten Protokollmodulen und deklarieren Sie deren Paketabhängigkeiten. Deployen Sie die passende `VeroScriptBoostRuntime` mit Boost-Providern, neben Windows-Hosts oder im Native-Module-Layout. iOS nutzt statische Registrierung im selben Host-Image. Diese nativen APIs stellen keinen Browser-/Node-Transport und kein sprachliches `await`/`future` bereit.

- [Abschluss und Programmlebensdauer](completion.md)
- [Diagnosen und Lokalisierung](diagnostics.md)
- [Dateien und atomare Ausgabe](files.md)
- [Begrenzte Byte-Streams](streaming.md)
- [TLS-Konfiguration](tls.md)

## Standardwerte

| API | Wert |
| --- | --- |
| `FContextOptions::MaxOperations` | `1024` |
| `MaxCallbacks` | `1024` |
| `MaxConnections` | `256` |
| `MaxQueuedWrites` | `64` |
| `MaxBufferBytes` | `16 MiB` |
| `MaxRetainedBytes` | `256 MiB` |

<!-- docs-navigation -->

---

[Network](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/de-DE/index.md)

[en-US](../../en-US/Reference/README.md) · [de-DE](README.md) · [es-ES](../../es-ES/Reference/README.md) · [fr-FR](../../fr-FR/Reference/README.md) · [it-IT](../../it-IT/Reference/README.md) · [ja-JP](../../ja-JP/Reference/README.md) · [ko-KR](../../ko-KR/Reference/README.md) · [pt-BR](../../pt-BR/Reference/README.md) · [ru-RU](../../ru-RU/Reference/README.md) · [zh-CN](../../zh-CN/Reference/README.md) · [zh-TW](../../zh-TW/Reference/README.md)
