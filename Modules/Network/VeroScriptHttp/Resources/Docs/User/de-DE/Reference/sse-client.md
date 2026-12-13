# SSE-Client

`FSseClient` liest Ereignisse aus einem begrenzten HTTP-Body-Stream. Verwenden Sie `Poll`, die Zugriffsmethoden und `Close` aus einem einzelnen logischen Aufrufer ohne nebenläufige Aufrufe auf demselben Client. Ein Hintergrundkontext nutzt seine bestehenden E/A-Threads. Bei einem `HostDriven`-Kontext ruft der Host weiterhin `PollIo` auf. Der SSE-Client fügt keinen Thread pro Verbindung hinzu und führt keinen Skriptcode auf einem E/A-Thread aus.

## Anfrage und Ereignisse

`FSseClient::Connect(context, options, error)` startet die initiale Anfrage an `options.Request.Url`. Akzeptiert wird ein `GET` ohne Body. Lassen Sie Body, Upload-Reader, Upload-Factory, Upload-Länge und Multipart-Daten ungesetzt. Der Client setzt `Accept: text/event-stream` und verwaltet `Last-Event-ID` über Wiederverbindungen hinweg. Die Anfrage behält ihre CA-, Proxy- und sonstigen expliziten Limits.

Standardmäßig hat die Anfrage weder ein Gesamt-Timeout noch ein Body-Byte-Limit. Das Leerlauf-Timeout beträgt 60 Sekunden und deckt Wartezeiten auf Antwort-Header und Body-Daten ab. Das explizite Ersetzen von `Request` verwendet das eigene Timeout und die eigenen Byte-Limits dieser Anfrage. Die Standardwerte sind ein 256-KiB-Ringpuffer, 64 KiB pro Zeile, 1 MiB pro Ereignis und 64 KiB Parsing pro `Poll`. Der Kontext rechnet Pipe- und Parser-Speicher ab. Der Aufrufer besitzt die erhaltenen Ereigniskopien.

Der optionale `FSseWork`-Callback wird für einen einzelnen `Poll`-Aufruf entliehen. Er prüft Abbruch mit null Einheiten beim Eintritt und vor der Verarbeitung jedes Eingabeblocks und belastet anschließend nur verbrauchte Bytes in Blöcken von höchstens 8 KiB. Unverbrauchte Bytes werden belastet, wenn ein späterer Aufruf sie liest. Die Rückgabe von `false` meldet `Cancelled`. Gewöhnliche Callback-Ausnahmen melden `Callback`. Skriptabbruch und Budgeterschöpfung werden als VM-Aufruffehler weitergereicht.

| `Poll`-Ergebnis | Bedeutung |
| --- | --- |
| `0 / Pending` | Warten auf E/A oder das nächste Parsing-Budget. |
| `1 / EventReady` | Ein vollständiges Ereignis ist verfügbar und `Out` wurde aktualisiert. |
| `2 / Reconnecting` | Warten vor dem erneuten Verbinden. |
| `3 / Closed` | Explizit, durch den Kontext, durch HTTP 204 oder durch EOF ohne weiteren Wiederholungsversuch geschlossen. |
| `4 / Failed` | Ein endgültiger Fehler ist über `Error` verfügbar. |

Nur `EventReady` aktualisiert `Out`. Der Server muss HTTP 200 mit dem Medientyp `text/event-stream` zurückgeben. HTTP 204 beendet Wiederverbindungen. Bei ungültigem Status oder Medientyp behält `ResponseHead` die empfangenen Antwort-Header und den Status. EOF schließt kein unvollständiges Ereignis ab.

## Wiederverbindung

Die anfängliche Wiederholungsverzögerung beträgt standardmäßig 3 Sekunden und das Maximum 60 Sekunden. `MaxReconnects` zählt Versuche über die Lebensdauer des Clients, ist standardmäßig `UINT32_MAX` und deaktiviert automatische Wiederverbindungen bei `0`. EOF, Namensauflösung, Verbindung, Lesen, Schreiben und Zeitüberschreitungen können eine Wiederholung auslösen. Protokoll-, Konfigurations-, Parsing-Limit- und Allokationsfehler sind endgültig. Sind die Wiederholungsversuche erschöpft, wird ein normales EOF zu `Closed` und ein Netzwerkfehler zu `Failed`.

Die `retry`-Verzögerung des Servers bleibt über Wiederverbindungen hinweg erhalten und wird durch `MaxReconnectDelay` begrenzt. Eine vollständige Leerzeile als Trenner übernimmt die Ereignis-ID, einschließlich einer Aktualisierung nur mit ID. Spätere Ereignisse ohne neue ID erben sie. Wiederverbindungsanfragen starten nach Ablauf der Verzögerung in `Poll`. `Close` ist idempotent. Der Client sendet bei der nächsten Verbindung die letzte nicht-leere Ereignis-ID. Der Server bestimmt, welche Ereignisse gesendet werden.

## Skript-API

Erstellen Sie `VS::Http::sse_options` mit `VS::Http::make_sse_options()`. Die Setter sind `set_limits(line_bytes, event_bytes, buffer_bytes, poll_bytes)`, `set_reconnect(initial_ms, maximum_ms, maximum_reconnects)`, `set_idle_timeout(milliseconds)` (`-1` deaktiviert das Leerlauf-Timeout), `set_request(request)` und `set_backend(id)`.

`VS::Http::connect_sse(context, url)` und `VS::Http::connect_sse_with_options(context, url, options)` liefern einen `VS::Http::sse_client` zurück. Das URL-Argument überschreibt die URL in der übergebenen Anfrage. Verwenden Sie `poll()` zum Fortschreiten und `close()` zum Beenden. Lesen Sie `event_data()`, `event_type()` und `event_id()`, nachdem `poll()` den Wert `1` zurückgegeben hat. Die übrigen Zugriffsmethoden sind `last_event_id()`, `response_status()`, `reconnect_count()`, `reconnect_remaining()` (Millisekunden), `error_code()`, `error()` sowie der Diagnosebezeichner `message_id()`.

Für eine fortlaufende SSE-Antwort auf dem Server verwenden Sie [`reply_stream`](streaming.md) mit `text/event-stream`. Für eine gepufferte Antwort verwenden Sie `create_response` und `reply_response`.

<!-- docs-navigation -->

---

[Http](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/de-DE/index.md)

[en-US](../../en-US/Reference/sse-client.md) · [de-DE](sse-client.md) · [es-ES](../../es-ES/Reference/sse-client.md) · [fr-FR](../../fr-FR/Reference/sse-client.md) · [it-IT](../../it-IT/Reference/sse-client.md) · [ja-JP](../../ja-JP/Reference/sse-client.md) · [ko-KR](../../ko-KR/Reference/sse-client.md) · [pt-BR](../../pt-BR/Reference/sse-client.md) · [ru-RU](../../ru-RU/Reference/sse-client.md) · [zh-CN](../../zh-CN/Reference/sse-client.md) · [zh-TW](../../zh-TW/Reference/sse-client.md)
