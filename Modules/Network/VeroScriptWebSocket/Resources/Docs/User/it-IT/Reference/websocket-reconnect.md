# Riconnessione WebSocket delimitata

`ConnectWithRetry` crea un singolo ciclo esplicito e delimitato di tentativi di connessione, restituendo lo stesso normale tipo di connessione di `Connect`. Non sostituisce un vecchio handle né invia o ripete automaticamente i dati applicativi. Richiamalo dopo la chiusura di una connessione precedente se necessario. `MaxAttempts=1` per impostazione predefinita, massimo 32 incluso il primo handshake. `Delay≥0`, `MaxDelay≥Delay`, backoff esponenziale per impostazione predefinita. Un `MaxElapsed` positivo delimita invio, accodamento, proxy, TLS, handshake e backoff, con impostazioni temporali ≤un anno. `options.Operation.Timeout` per singolo tentativo viene tagliato al tempo residuo del ciclo e non lo reimposta mai; il timeout dell'osservatore `Wait` non lo modifica.

`Resolve`, `Connect`, `Read`, `Write`, `Closed` e `TimedOut` possono innescare un nuovo tentativo; `Protocol` solo se `bRetryProtocolErrors=true`. `InvalidArgument`, `Unsupported`, `QueueFull`, `Limit`, `Allocation` e `Cancelled` non vengono ritentati. I timer asincroni richiedono la prosecuzione di `PollIo` in modalità `HostDriven`, ma non il dispatch dei completamenti script. Un ciclo riserva uno slot di operazione totale e al massimo uno slot per il tentativo corrente, oltre alle connessioni effettive. `Cancel` arresta i tentativi correnti, in attesa e futuri, ma non può garantire che il lato remoto non abbia ricevuto alcuna richiesta. La pulizia fisica segue `Shutdown`. Gli ID di generazione e tentativo rifiutano i completamenti tardivi di cicli precedenti. Le applicazioni gestiscono conferme di ricezione, sequenziamento e deduplicazione.

`TrySnapshot` restituisce una copia per valore di proprietà; `Snapshot` restituisce uno snapshot condiviso immutabile addebitato finché resta trattenuto. Campi: `Generation`, `Attempts`, `bFinal`, `Error`; ciascun tentativo ha `Number`, `bComplete`, `bConnected`, `Error`. I codici stabili e di sistema sopravvivono al troncamento diagnostico; il testo è limitato a ≤4 KiB su un confine UTF-8 con `bMessageTruncated`. Gli errori precedenti all'ammissione possono non avere cronologia: ispeziona prima `Operation.Error`. Gli snapshot non cambiano mai, possono essere copiati dopo la chiusura del contesto nel rispetto delle quote e non avviano I/O né trattengono servizi VM presi in prestito.

Negli script, `make_reconnect_policy`, `set_limits`, `set_backoff`, `set_retry_protocol_errors` e `connect_with_retry(context, url, options, policy)` utilizzano copie per valore. `task.operation`/`snapshot` espone `generation`, `is_final`, `size`, `at`, `error_code`, `system_code`, `error` e `message_truncated`; il singolo tentativo aggiunge `number`, `complete` e `connected`. Un tentativo trattiene il proprio snapshot anche dopo il rilascio del report. L'esempio `reconnect.vs` invia esplicitamente una volta sulla connessione risultante e mostra l'uso di proxy, CA opzionale e proprietà del report.

## Esempi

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

[WebSocket](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/it-IT/index.md)

[en-US](../../en-US/Reference/websocket-reconnect.md) · [de-DE](../../de-DE/Reference/websocket-reconnect.md) · [es-ES](../../es-ES/Reference/websocket-reconnect.md) · [fr-FR](../../fr-FR/Reference/websocket-reconnect.md) · [it-IT](websocket-reconnect.md) · [ja-JP](../../ja-JP/Reference/websocket-reconnect.md) · [ko-KR](../../ko-KR/Reference/websocket-reconnect.md) · [pt-BR](../../pt-BR/Reference/websocket-reconnect.md) · [ru-RU](../../ru-RU/Reference/websocket-reconnect.md) · [zh-CN](../../zh-CN/Reference/websocket-reconnect.md) · [zh-TW](../../zh-TW/Reference/websocket-reconnect.md)
