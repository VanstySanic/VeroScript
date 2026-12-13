# HTTP-Antwortketten und Statistiken

`FAttemptDetails` ist unveränderlich. Eine erfolgreiche Antwort teilt sich die Details ihres finalen Versuchs; `FAttemptHistory` legt abgeschlossene Köpfe auch nach Transportfehler, Abbruch, Zeitüberschreitung oder Schließen offen. Momentaufnahmen bewahren Daten und Codes über das Schließen des Kontexts hinaus; Kopien teilen Details, neuer History-/Kettenspeicher wird jedoch weiterhin angerechnet.

`Responses` zeichnet vollständige Informations-, Weiterleitungs- und Abschlussköpfe in der Reihenfolge ihres Eintreffens auf, ohne Teilköpfe und ohne `CONNECT`-Proxy-Köpfe. `Status`/`Url`/`Method` beschreiben die tatsächliche Antwort; `Locations` bewahrt Duplikate, leere Werte und Reihenfolge. `bRedirectFollowed` zeigt an, dass das Backend tatsächlich gefolgt ist, `RedirectUrl` das aufgelöste Ziel; `RedirectMethod` ist erst bekannt, sobald ein vollständiger nächster Kopf sie belegt, andernfalls leer. Weiterleitungen sind standardmäßig deaktiviert. 301/302 können `POST` in `GET` ändern, 303 in `GET` außer bei `HEAD`, 307/308 bewahren Methode und Body. Streams benötigen Replay-Factories; alle Hops teilen sich Frist und kumulative Limits. Ein fehlgeschlagenes Folgen ist ein in der History sichtbarer Transportfehler, kein vorgetäuschter Erfolg.

Benutzerdefinierte Anfrage-Header folgen den gepinnten curl-Weiterleitungsregeln, einschließlich regulärer Header über verschiedene Ziele hinweg; `Authorization`/`Cookie`/`Host` nutzen die speziellen curl-Standardwerte. Diese Trace-API steuert die Weiterleitung nicht. Der frühe Kopf von `SendStream` hat unabhängige Details mit `Statistics.bFinal=false`; er ändert sich nicht, wenn später Body- oder Abschlussdetails eintreffen.

Optionale native `uint64`-Backend-Statistiken werden im Skript auf `int64` abgebildet, `-1` bedeutet nicht verfügbar; ein Überlauf schlägt fehl, null bleibt gültig. Zeiten sind Mikrosekunden: `TotalTimeUs` gilt nur für diesen Versuch, `QueueTimeUs` ist die Wartezeit in curl nach Aufnahme durch das Modul, `NameLookup`/`Connect`/`AppConnect`/`PreTransfer`/`StartTransfer` sind kumulative Meilensteine, `RedirectTimeUs` summiert Weiterleitungen vor der finalen Übertragung. Bei wiederverwendeten oder Nicht-TLS-Verbindungen kann `AppConnect` null sein. Weitergeleitete Meilensteine dürfen nicht als isolierte Verbindungsphasen behandelt werden. `NewConnections`/`FollowedRedirects` zählen tatsächliche Ereignisse.

`LastTransferDownloadedBytes`/`UploadedBytes` sind die finale curl-Nutzlast ohne Header, beim Download vor der Inhaltsdekodierung. `ReceivedHeaderBytes` umfasst alle gelieferten Kopfzeilen sowie Informationsantworten/Trailer, jedoch ohne unterdrücktes `CONNECT`. `AcceptedBodyBytes` enthält gelieferte Weiterleitungs-Bodys, nicht aber doppelt pausiertes Replay. `DownloadedBytes` des Versuchs ist der akzeptierte Body und `UploadedBytes` die finale Backend-Nutzlast; vorab belastete Upload-Limits sind keine Verkehrsmesswerte. Es werden weder TCP-Neuübertragungen, TLS-Framing, vollständige Backend-Puffer noch physische Wire-Gesamtsummen gemeldet. Im Skript legen `response`/`attempt.details` die Zugriffe `response_count`/`response`/`statistics`, Kopf-`status`/`url`/`method`/`location_count`/`location`/`redirect_followed`/`redirect_url`/`redirect_method`, `snake_case`-Statistiken und `is_final` offen. Manuell konstruierte Antworten haben keine Client-Details.

## Beispiele

```cpp
request.follow_redirects(true);
request.set_redirect_limit(4);
VS::Http::transfer_details details = response.details();
VS::Http::response_head first = details.response(0);
VS::Http::transfer_statistics stats = details.statistics();
print(first.url());
print(to_string(stats.total_time_us()));
```

<!-- docs-navigation -->

---

[Http](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/de-DE/index.md)

[en-US](../../en-US/Reference/http-trace.md) · [de-DE](http-trace.md) · [es-ES](../../es-ES/Reference/http-trace.md) · [fr-FR](../../fr-FR/Reference/http-trace.md) · [it-IT](../../it-IT/Reference/http-trace.md) · [ja-JP](../../ja-JP/Reference/http-trace.md) · [ko-KR](../../ko-KR/Reference/http-trace.md) · [pt-BR](../../pt-BR/Reference/http-trace.md) · [ru-RU](../../ru-RU/Reference/http-trace.md) · [zh-CN](../../zh-CN/Reference/http-trace.md) · [zh-TW](../../zh-TW/Reference/http-trace.md)
