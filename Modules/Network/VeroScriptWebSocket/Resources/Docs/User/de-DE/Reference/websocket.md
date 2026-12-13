# WebSocket-Nachrichten und Steuerframes

`Send(FMessage)` ist eine vollständige Nachricht und erfordert `bFinal=true`. `SendFragment` startet oder setzt eine Nachricht fort; das erste Fragment legt Text/Binär fest und das letzte markiert den Abschluss. Während einer Fragmentierung schlägt eine weitere vollständige Geschäftsnachricht mit `State` fehl; Ping und Close bleiben möglich. Das Abbrechen eines eingereihten Fragments verändert den Nachrichtenzustand nicht; das Abbrechen eines aktiven Schreibvorgangs schließt die Verbindung. Die UTF-8-Validierung erstreckt sich über die gesamte Textnachricht und kann Fragmentgrenzen überschreiten; alle Fragmente teilen sich `MaxMessageBytes`. Ein abgelehntes Fragment verbraucht keinen abgeschlossenen Fragmentzustand.

`Receive` liefert standardmäßig vollständige Nachrichten zurück. `bReceiveFragments` liefert begrenzte Byte-Chunks mit `bFirst`/`bFinal`, ohne garantierte Frame- oder UTF-8-Grenzen. Ein Chunk ist nur dann eine vollständige Nachricht, wenn BEIDE Flags `true` sind; parsen Sie den letzten Chunk niemals allein als JSON. Unveränderliche Ergebnismomentaufnahmen behalten das Nutzlastkontingent bei, solange Operation oder Ergebnisse leben.

Ping erlaubt ≤125 Bytes über die serielle Schreibwarteschlange; das Backend übernimmt automatisches Pong. `TryTakeControl` ist nicht-blockierend, bewahrt die Ausgabe bei fehlendem Ereignis, und die begrenzte Warteschlange muss geleert werden. Ein Überlauf schließt mit `Limit`; eingereihte vollständige Nachrichten bleiben lesbar, spätere `Receive`-Aufrufe melden `Limit`, während bereits abgebrochene `Receive`-Aufrufe `Cancelled` bleiben. `IdleTimeout` beträgt standardmäßig 60 s, `bKeepAlivePings` ist `true`; `nullopt` deaktiviert das Leerlauf-Timeout. Keepalive ersetzt keine Gesamtfristen pro Operation.

Subprotokolle sind geordnete Client-Angebote bzw. Server-Präferenzen, groß-/kleinschreibungssensitive nicht-leere HTTP-Tokens ohne Duplikate, ≤128 Einträge und ≤16 KiB serialisiert. Der Server wählt die erste bevorzugte Übereinstimmung; `bRequireSubprotocol` ist standardmäßig `false`, `true` erfordert ein konfiguriertes ausgehandeltes Protokoll. Clients lehnen doppelte, mehrfache oder nicht angebotene Auswahlen ab. `Subprotocol()` ist unveränderlich. Vorab gelesene Server-Bytes überleben den Handshake, mit einer konservativen 64-KiB-Handshake-Reservierung bei Verwendung von Protokollpräferenzen. `Close` bricht Timer ab, auch wenn Handles weiterhin gehalten werden.

Im Skript unterstützt `make_options` die Methoden `set_receive_fragments`/`set_compression`/`set_limits`/`set_timeout`/`set_idle_timeout`/`set_tls` sowie kopierte Konfiguration. `send_text_fragment`/`send_binary_fragment`/`ping`/`try_control` legen Daten offen; die Empfangsoperation bietet `is_text`/`is_first`/`is_final`/`data`, Control bietet `has_value`/`is_ping`/`payload`. `add_subprotocol`/`clear_subprotocols`/`set_require_subprotocol` und `connection.subprotocol` legen die Aushandlung offen. Kein Steuerereignis bedeutet leere Nutzlast mit `has_value=false`.

## Standardwerte

| API | Wert |
| --- | --- |
| `FOptions::MaxMessageBytes` | `16 MiB` |
| `MaxQueuedBytes / MaxQueuedMessages` | `32 MiB / 128` |
| `Close(Code)` | `1000` |

<!-- docs-navigation -->

---

[WebSocket](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/de-DE/index.md)

[en-US](../../en-US/Reference/websocket.md) · [de-DE](websocket.md) · [es-ES](../../es-ES/Reference/websocket.md) · [fr-FR](../../fr-FR/Reference/websocket.md) · [it-IT](../../it-IT/Reference/websocket.md) · [ja-JP](../../ja-JP/Reference/websocket.md) · [ko-KR](../../ko-KR/Reference/websocket.md) · [pt-BR](../../pt-BR/Reference/websocket.md) · [ru-RU](../../ru-RU/Reference/websocket.md) · [zh-CN](../../zh-CN/Reference/websocket.md) · [zh-TW](../../zh-TW/Reference/websocket.md)
