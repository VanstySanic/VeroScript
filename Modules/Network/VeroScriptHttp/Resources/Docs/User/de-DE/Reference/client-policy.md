# HTTP-Client-Richtlinie

`FClient(Context, Service, FClientOptions)` friert die Pool- und Cookie-Richtlinie ein; Cookies und automatische Wiederholungsversuche sind standardmäßig deaktiviert. `MaxConnections=0` verwendet das Kontextlimit; Pro-Host-Limits, Anzahl/Alter im Idle-Cache und `MaxPendingRequests` gelten. Ausstehende Anfragen umfassen Verbindungswarteschlangen und Wartezeiten vor Wiederholungsversuchen und werden auf die ursprüngliche Frist angerechnet; eine Überschreitung ergibt `QueueFull`. Die Vererbung von Proxy-Umgebungsvariablen ist deaktiviert, sofern `bInheritProxyEnvironment=true` nicht gesetzt ist, und ein nicht-leerer Anfrage-`Proxy` hat Vorrang. Die Prozessumgebung wird nicht verändert.

`Send` puffert die vollständige Antwort: `MaxBodyBytes` muss sowohl in das Pufferbudget des Kontexts als auch in `Network::FBytes::max_size()` der Plattform passen; andernfalls schlägt die Einreichung mit `InvalidArgument` fehl. `SendStream` behält ein 64-Bit-Gesamtlimit für den Body bei und begrenzt den gepufferten Speicher separat über `BufferBytes`.

Cookies sind pro Client isoliert. `MaxCookieBytes` reserviert ein konservatives Datensatzkontingent im Kontext; eine Überschreitung meldet `Limit` und leert den Speicher, stellt jedoch kein physisches Heap-Limit des Backends dar. `Cookies()`/`ClearCookies()`/`ImportCookies` verwenden Netscape-Datensätze, validieren Importe und liefern Momentaufnahme bzw. Anzahl zurück. Persistenz ist explizit, es gibt keine Cookie-Datei im aktuellen Arbeitsverzeichnis. Eine nicht behebbare Backend-Allokation während des Imports muss bereits angewendete Aktualisierungen nicht zurückrollen.

Wiederholungsversuche beginnen mit einem Versuch und sind auf höchstens 32 begrenzt. Weitere Versuche erfordern `bAllowReplay`; unsichere Methoden zusätzlich `bAllowUnsafeMethods`. Einmalige Uploads können nicht erneut abgespielt werden. Eine native `UploadFactory` liefert für jeden Versuch bzw. jedes Redirect-Rewind sofort auf dem E/A-Executor eine frische Quelle/Länge ohne Skript- oder blockierende Arbeit. Null-, verbrauchte, werfende oder inkonsistente Rewind-Quellen schlagen fehl. Wiederholungsbedingungen für Status/Transport, exponentiell begrenzte Verzögerung und `Retry-After` teilen sich eine einzige Einreichungsfrist; Schließen/Abbrechen entfernt Timer. `Resolve`/`Connect`/`Read`/`Write`/`TimedOut`/`Allocation` bilden curl-Fehler ab, andere Protokollfehler auf `Protocol`; `SystemCode` behält den curl-Code bei und bestehende Quellfehler bleiben erhalten. Eine Stream-Antwort kann nur wiederholt werden, bevor Header oder Body veröffentlicht wurden.

Antwort-`Attempts` und eine optionale `FAttemptHistory` bewahren unveränderliche Versuche, Fehler sowie `bFinal`/`bTruncated` auf; `bFinal` bedeutet nicht, dass alle nativen Ressourcen bereits freigegeben sind. Verwenden Sie eine History nicht nebenläufig. Eine Wiederverwendung nach `bFinal` startet einen neuen Datensatz, ohne alte Momentaufnahmen zu verändern. History, Ergebnisse und Momentaufnahmen behalten Eigentümer und Kontingente bei; unvollständige Diagnosen setzen `bTruncated`, ohne den Operationsfehler zu ändern.

Limits akkumulieren über Wiederholungsversuche und Weiterleitungen hinweg: `MaxTotalBodyBytes` ist der dekodierte ausgelieferte Body einschließlich Weiterleitungen; `MaxTotalHeaderBytes` sind Header; `MaxTotalUploadBytes` ist die Quell-Nutzlast ohne Multipart-Framing. Gepufferte/Multipart-Eingaben werden vor jeder Einreichung/Wiederholung konservativ belastet, Streaming-Eingaben bei Annahme. `MaxBodyBytes`/`MaxUploadBytes` gelten zusätzlich. Das reservierte Upload-Kontingent entspricht nicht den übertragenen Wire-Statistiken. `set_redirect_limit(0)` deaktiviert das Folgen von Weiterleitungen. Im Skript stellen `make_client_options`/`make_retry_options`, `create_client_with_options`, `request.set_retry_options` und die `total_*_limit`-Setter diese Richtlinien bereit; Cookie-Methoden geben typisierte Operationen zurück, und `make_attempt_history`/`set_attempt_history`/`snapshot` legen Diagnosen offen.

## Beispiele

```VeroScript
VS::Http::client_options options = VS::Http::make_client_options();
options.set_cookies(true);
options.set_max_cookie_bytes(8192);
VS::Http::client client = VS::Http::create_client_with_options(context, options);

VS::Http::retry_options retry = VS::Http::make_retry_options();
retry.set_max_attempts(3);
retry.set_allow_replay(true);
retry.set_delay_ms(100);
request.set_retry_options(retry);
```

## Standardwerte

| API | Wert |
| --- | --- |
| `MaxConnectionsPerHost / MaxIdleConnections / MaxPendingRequests` | `8 / 64 / 128` |
| `MaxConnectionIdleTime / MaxCookieBytes` | `120 s / 1 MiB` |
| `FRetryOptions::Delay / MaxDelay` | `100 ms / 30000 ms` |
| `bHonorRetryAfter / bRetryTransportErrors` | `true / true` |
| `Statuses` | `408, 429, 500, 502, 503, 504` |

<!-- docs-navigation -->

---

[Http](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/de-DE/index.md)

[en-US](../../en-US/Reference/client-policy.md) · [de-DE](client-policy.md) · [es-ES](../../es-ES/Reference/client-policy.md) · [fr-FR](../../fr-FR/Reference/client-policy.md) · [it-IT](../../it-IT/Reference/client-policy.md) · [ja-JP](../../ja-JP/Reference/client-policy.md) · [ko-KR](../../ko-KR/Reference/client-policy.md) · [pt-BR](../../pt-BR/Reference/client-policy.md) · [ru-RU](../../ru-RU/Reference/client-policy.md) · [zh-CN](../../zh-CN/Reference/client-policy.md) · [zh-TW](../../zh-TW/Reference/client-policy.md)
