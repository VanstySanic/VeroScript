# Begrenzte WebSocket-Wiederverbindung

`ConnectWithRetry` erzeugt eine explizite, begrenzte Verbindungsrunde und liefert denselben regulären Verbindungstyp wie `Connect` zurück. Es ersetzt weder ein altes Handle noch sendet oder wiederholt es automatisch Geschäftsdaten. Rufen Sie es bei Bedarf erneut auf, nachdem eine alte Verbindung geschlossen wurde. Standardmäßig ist `MaxAttempts=1`, maximal 32 einschließlich des ersten Handshakes. `Delay≥0`, `MaxDelay≥Delay`, standardmäßig mit exponentiellem Backoff. Ein positives `MaxElapsed` begrenzt Einreichung, Warteschlange, Proxy, TLS, Handshake und Backoff; Zeiteinstellungen sind ≤ ein Jahr. Das Einzelversuchs-`options.Operation.Timeout` wird auf die verbleibende Rundenzeit gekürzt und setzt sie niemals zurück; ein Beobachter-`Wait`-Timeout ändert sie nicht.

`Resolve`/`Connect`/`Read`/`Write`/`Closed`/`TimedOut` dürfen wiederholt werden; `Protocol` nur bei `bRetryProtocolErrors=true`. `InvalidArgument`/`Unsupported`/`QueueFull`/`Limit`/`Allocation`/`Cancelled` werden nicht wiederholt. Asynchrone Timer erfordern fortgesetztes `HostDriven`-`PollIo`, aber keinen Skript-Abschluss-Dispatch. Eine Runde reserviert einen Gesamt-Operationsslot und höchstens einen Slot für den aktuellen Versuch zuzüglich tatsächlicher Verbindungen. Ein Abbruch stoppt laufende, wartende und künftige Versuche, kann aber nicht beweisen, dass die Gegenseite keine Anfrage erhalten hat. Die physische Bereinigung folgt `Shutdown`. Generations- und Versuchs-IDs lehnen verspätete Abschlüsse früherer Runden ab. Anwendungen verantworten Bestätigungen, Sequenzierung und Deduplizierung selbst.

`TrySnapshot` liefert eine besessene Wertekopie, `Snapshot` eine gemeinsam genutzte unveränderliche Kopie, die angerechnet wird, solange sie gehalten wird. Felder: `Generation`/`Attempts`/`bFinal`/`Error`; pro Versuch `Number`/`bComplete`/`bConnected`/`Error`. Stabile und Systemcodes überleben eine Diagnosekürzung, Text ≤4 KiB an UTF-8-Grenze mit `bMessageTruncated`. Fehler vor der Aufnahme haben möglicherweise keine History: prüfen Sie zuerst `Operation.Error`. Momentaufnahmen ändern sich niemals, können nach dem Schließen des Kontexts unter Kontingenten kopiert werden, starten keine E/A und halten keine entliehenen VM-Dienste fest.

Im Skript verwenden `make_reconnect_policy`/`set_limits`/`set_backoff`/`set_retry_protocol_errors` und `connect_with_retry(context, url, options, policy)` Wertekopien. `task.operation`/`snapshot` legen `generation`/`is_final`/`size`/`at`/`error_code`/`system_code`/`error`/`message_truncated` offen; `attempt` ergänzt `number`/`complete`/`connected`. Ein Versuch behält seine Momentaufnahme nach der Freigabe des Berichts bei. Das Beispiel `reconnect.vs` sendet explizit einmal auf der resultierenden Verbindung und demonstriert Proxy, optionale CA und Berichtseigentümerschaft.

## Beispiele

```cpp
WebSocket::FReconnectPolicy policy;
policy.MaxAttempts = 3;
policy.Delay = std::chrono::milliseconds(100);
policy.MaxDelay = std::chrono::seconds(2);
policy.MaxElapsed = std::chrono::seconds(15);
auto task = WebSocket::ConnectWithRetry(context, url, policy, options);
auto operation = task.Operation();
```

```VeroScript
VS::WebSocket::reconnect_policy policy=VS::WebSocket::make_reconnect_policy();
policy.set_limits(3,15000);
policy.set_backoff(100,2000,true);
VS::WebSocket::reconnect_task task=VS::WebSocket::connect_with_retry(context,url,options,policy);
VS::WebSocket::operation opening=task.operation();
```

<!-- docs-navigation -->

---

[WebSocket](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/de-DE/index.md)

[en-US](../../en-US/Reference/websocket-reconnect.md) · [de-DE](websocket-reconnect.md) · [es-ES](../../es-ES/Reference/websocket-reconnect.md) · [fr-FR](../../fr-FR/Reference/websocket-reconnect.md) · [it-IT](../../it-IT/Reference/websocket-reconnect.md) · [ja-JP](../../ja-JP/Reference/websocket-reconnect.md) · [ko-KR](../../ko-KR/Reference/websocket-reconnect.md) · [pt-BR](../../pt-BR/Reference/websocket-reconnect.md) · [ru-RU](../../ru-RU/Reference/websocket-reconnect.md) · [zh-CN](../../zh-CN/Reference/websocket-reconnect.md) · [zh-TW](../../zh-TW/Reference/websocket-reconnect.md)
