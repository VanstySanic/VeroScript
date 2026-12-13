# Policy del client HTTP

`FClient(Context, Service, FClientOptions)` congela la policy di pool e Cookie; i Cookie e i tentativi di ripetizione automatici sono disabilitati per impostazione predefinita. `MaxConnections=0` usa il limite del contesto; si applicano i limiti per host, il numero/età della cache idle e `MaxPendingRequests`. Le richieste in sospeso includono le code di connessione e le attese di ripetizione, conteggiate nella scadenza originale; l'eccesso produce `QueueFull`. L'ereditarietà delle variabili d'ambiente proxy è disabilitata a meno che `bInheritProxyEnvironment=true`, e un `Proxy` non vuoto sulla richiesta ha la precedenza. L'ambiente del processo non viene modificato.

`Send` bufferizza la risposta completa: `MaxBodyBytes` deve rientrare sia nel budget di buffer del contesto sia in `Network::FBytes::max_size()` della piattaforma; altrimenti l'invio fallisce con `InvalidArgument`. `SendStream` mantiene un limite totale del corpo a 64 bit e limita separatamente la memoria in coda tramite `BufferBytes`.

I Cookie sono isolati per singolo client. `MaxCookieBytes` riserva una quota conservativa dei record nel contesto; il superamento segnala `Limit` e svuota l'archivio, non costituendo un tetto fisico sull'heap del backend. `Cookies()`, `ClearCookies()` e `ImportCookies` utilizzano record in formato Netscape, convalidano le importazioni e restituiscono lo snapshot o il conteggio. La persistenza è esplicita, senza alcun file Cookie nella directory corrente. Un errore irreversibile di allocazione nel backend durante l'importazione non è tenuto a eseguire il rollback degli aggiornamenti già applicati.

La ripetizione parte da un tentativo, fino a un massimo di 32. Ulteriori tentativi richiedono `bAllowReplay`; i metodi non sicuri richiedono inoltre `bAllowUnsafeMethods`. Gli upload one-shot non possono essere ripetuti. La `UploadFactory` nativa fornisce una sorgente e una lunghezza nuove per ogni tentativo o riavvolgimento dovuto a reindirizzamento, immediatamente sull'esecutore I/O, senza eseguire codice script né operazioni bloccanti. Sorgenti nulle, già consumate, che lanciano eccezioni o con riavvolgimento incoerente causano un errore. Le condizioni di stato e trasporto per la ripetizione, il ritardo esponenziale con limite massimo e `Retry-After` condividono un'unica scadenza di invio; la chiusura o l'annullamento rimuove i timer. `Resolve`, `Connect`, `Read`, `Write`, `TimedOut` e `Allocation` mappano gli errori di curl, mentre gli altri errori di protocollo vengono mappati a `Protocol`; `SystemCode` conserva il codice di curl e gli errori preesistenti della sorgente vengono mantenuti. Una risposta in streaming può essere ripetuta solo prima della pubblicazione degli header o del corpo.

`Response.Attempts` e l'opzionale `FAttemptHistory` conservano i tentativi immutabili, l'errore e `bFinal`/`bTruncated`; lo stato finale non implica che tutte le risorse native siano già state liberate. Non usare la stessa cronologia in modo concorrente. Il riutilizzo dopo `bFinal` avvia un nuovo record senza alterare gli snapshot precedenti. Cronologia, risultati e snapshot mantengono i proprietari e la quota; una diagnostica incompleta imposta `bTruncated` senza modificare l'errore dell'operazione.

I limiti si accumulano tra tentativi di ripetizione e reindirizzamenti: `MaxTotalBodyBytes` è il corpo decodificato recapitato inclusi i reindirizzamenti; `MaxTotalHeaderBytes` riguarda gli header; `MaxTotalUploadBytes` riguarda il payload sorgente, escluso il framing multipart. Gli input bufferizzati e multipart vengono addebitati in modo conservativo prima di ogni invio o ripetizione; gli input in streaming al momento dell'accettazione. Si applicano anche `MaxBodyBytes` e `MaxUploadBytes`. La quota di upload riservata non rappresenta le statistiche effettive sul filo di rete. `set_redirect_limit(0)` disabilita il seguito dei reindirizzamenti. Gli API script `make_client_options`, `make_retry_options`, `create_client_with_options`, `request.set_retry_options` e i setter `total_*_limit` espongono queste policy; i metodi Cookie restituiscono operazioni tipizzate, mentre `make_attempt_history`, `set_attempt_history` e `snapshot` espongono la diagnostica.

## Esempi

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

## Valori predefiniti

| API | Valore |
| --- | --- |
| `MaxConnectionsPerHost / MaxIdleConnections / MaxPendingRequests` | `8 / 64 / 128` |
| `MaxConnectionIdleTime / MaxCookieBytes` | `120 s / 1 MiB` |
| `FRetryOptions::Delay / MaxDelay` | `100 ms / 30000 ms` |
| `bHonorRetryAfter / bRetryTransportErrors` | `true / true` |
| `Statuses` | `408, 429, 500, 502, 503, 504` |

<!-- docs-navigation -->

---

[Http](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/it-IT/index.md)

[en-US](../../en-US/Reference/client-policy.md) · [de-DE](../../de-DE/Reference/client-policy.md) · [es-ES](../../es-ES/Reference/client-policy.md) · [fr-FR](../../fr-FR/Reference/client-policy.md) · [it-IT](client-policy.md) · [ja-JP](../../ja-JP/Reference/client-policy.md) · [ko-KR](../../ko-KR/Reference/client-policy.md) · [pt-BR](../../pt-BR/Reference/client-policy.md) · [ru-RU](../../ru-RU/Reference/client-policy.md) · [zh-CN](../../zh-CN/Reference/client-policy.md) · [zh-TW](../../zh-TW/Reference/client-policy.md)
