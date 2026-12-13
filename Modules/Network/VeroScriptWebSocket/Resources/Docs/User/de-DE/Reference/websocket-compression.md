# WebSocket-Kompression

`CompressionSupported(service)` meldet die Build-Fähigkeit, `bCompression` fordert die Aushandlung an (standardmäßig `false`), `CompressionInfo()` meldet das tatsächliche unveränderliche Ergebnis; ein Peer darf ablehnen, und gewöhnliche Nachrichten laufen weiter. Das Ergebnis überlebt das Schließen von Verbindung und Kontext. Kompressionsfenster sind in beiden Richtungen standardmäßig 15, konfigurierbarer Bereich 9–15; `no-context-takeover`-Flags sind standardmäßig `false`, `Level=8` (0–9), `MemoryLevel=4` (1–9). Die Präfixe `client`/`server` beziehen sich auf die Protokollrichtung, nicht auf lokal/remote. Nicht ausgehandelte Informationen sind deaktiviert mit Fenstern gleich null.

Ein 8-Bit-Kompressorfenster wird nicht unterstützt und niemals stillschweigend auf 9 geändert. Der Server überspringt Angebote, die seine eigene 8-Bit-Ausgabe erfordern; der Client lehnt solche Auswahlen ab. Ungültige lokale Konfiguration ergibt `InvalidArgument`. Vor der Codec-Allokation prüft die Aushandlung Namen, Grammatik, Duplikate, Werte, Angebotsbedingungen und Fähigkeiten; unbekannte, doppelte, fehlende oder nicht unterstützte Auswahlen ergeben `Protocol`. Der Server wählt das erste unterstützte Angebot in Reihenfolge des Eintreffens, einschließlich kommagetrennter Listen, mehrerer Felder und in Anführungszeichen gesetzter Zahlen.

Limits für Nutzlast, Nachrichten und Warteschlangen gelten für Anwendungsbytes, dekomprimiert beim Empfang; eine winzige komprimierte Eingabe kann sie nicht umgehen. Überschreitung ergibt `Limit`, fehlerhaftes DEFLATE/Frame ergibt `Protocol`, sauberes Schließen ergibt `Closed`, natives Lesen ergibt `Read`, Leerlauf ergibt `TimedOut`. Der erste Endgrund bleibt erhalten, nachdem vollständig eingereihte Nachrichten geleert wurden. Jede verhandelnde Verbindung reserviert vor der Codec-Allokation 1 MiB Kontextkontingent; bei abgelehnter Aushandlung wird es freigegeben, andernfalls über die tatsächliche Codec-Lebensdauer beibehalten. Dies ist eine konservative verwaltete Reservierung, kein exakter Prozess-Spitzenwert.

Ist die Kompression herauskompiliert, ist `compression_supported` gleich `false` und das Aktivieren gibt `Unsupported` zurück; gewöhnliches `ws`/`wss` bleibt bestehen. Der installierte Abhängigkeitsdeskriptor meldet `websocketCompression`. Im Skript stellt `make_compression_options` die Getter/Setter `client`/`server_window_bits`, `level`, `memory_level` und `no_context_takeover` bereit; `options.set_compression_options` übernimmt sie als Momentaufnahme. `connection.compression` legt die Ergebnisse `enabled`/`window`/`takeover` offen. Kompression ändert weder die Semantik von Text, Binär, leeren Nachrichten, Fragmenten noch von Steuerframes.

## Beispiele

```VeroScript
VS::WebSocket::compression_options compression = VS::WebSocket::make_compression_options();
compression.set_server_window_bits(12);
compression.set_client_no_context_takeover(true);
VS::WebSocket::options options = VS::WebSocket::make_options();
options.set_compression(true);
options.set_compression_options(compression);
// Query after a successful connection.
VS::WebSocket::compression_info actual = connection.compression();
```

<!-- docs-navigation -->

---

[WebSocket](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/de-DE/index.md)

[en-US](../../en-US/Reference/websocket-compression.md) · [de-DE](websocket-compression.md) · [es-ES](../../es-ES/Reference/websocket-compression.md) · [fr-FR](../../fr-FR/Reference/websocket-compression.md) · [it-IT](../../it-IT/Reference/websocket-compression.md) · [ja-JP](../../ja-JP/Reference/websocket-compression.md) · [ko-KR](../../ko-KR/Reference/websocket-compression.md) · [pt-BR](../../pt-BR/Reference/websocket-compression.md) · [ru-RU](../../ru-RU/Reference/websocket-compression.md) · [zh-CN](../../zh-CN/Reference/websocket-compression.md) · [zh-TW](../../zh-TW/Reference/websocket-compression.md)
