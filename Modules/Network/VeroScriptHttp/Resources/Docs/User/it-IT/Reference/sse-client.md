# Client SSE

`FSseClient` legge gli eventi da un flusso di corpo HTTP delimitato. Usa `Poll`, gli accessor e `Close` da un unico chiamante logico, senza chiamate concorrenti sullo stesso client. Un contesto in background usa i propri thread I/O esistenti. Con un contesto `HostDriven`, l'host deve comunque chiamare `PollIo`. Il client SSE non aggiunge alcun thread per connessione e non esegue script su un thread I/O.

## Richiesta ed eventi

`FSseClient::Connect(context, options, error)` avvia la richiesta iniziale verso `options.Request.Url`. Accetta una richiesta `GET` senza corpo. Lascia non impostati corpo, lettore di upload, factory di upload, lunghezza di upload e dati multipart. Il client imposta `Accept: text/event-stream` e gestisce `Last-Event-ID` tra le riconnessioni. La richiesta conserva i propri CA, proxy e altri limiti espliciti.

Per impostazione predefinita la richiesta non ha timeout totale né limite di byte sul corpo. Il timeout di inattività è di 60 secondi e copre l'attesa degli header di risposta e dei dati del corpo. Sostituire esplicitamente `Request` utilizza i timeout e i limiti di byte di tale richiesta. I valori predefiniti sono un buffer circolare da 256 KiB, 64 KiB per riga, 1 MiB per evento e 64 KiB di parsing per chiamata `Poll`. Il contesto contabilizza lo storage della pipe e del parser. Il chiamante possiede le copie degli eventi che riceve.

Il callback opzionale `FSseWork` viene preso in prestito per una singola chiamata `Poll`. Verifica l'annullamento con zero unità all'ingresso e prima di elaborare ciascun blocco di input, quindi addebita solo i byte consumati, in blocchi di al massimo 8 KiB. I byte non consumati vengono addebitati quando una chiamata successiva li legge. Restituire `false` segnala `Cancelled`. Le normali eccezioni del callback segnalano `Callback`. L'annullamento dello script e l'esaurimento del budget si propagano come errori di chiamata VM.

| Risultato di `Poll` | Significato |
| --- | --- |
| `0 / Pending` | In attesa di I/O o del successivo budget di parsing. |
| `1 / EventReady` | È disponibile un evento completo e `Out` è stato aggiornato. |
| `2 / Reconnecting` | In attesa prima della riconnessione. |
| `3 / Closed` | Chiuso esplicitamente, dal contesto, da HTTP 204 o da EOF senza ulteriori tentativi. |
| `4 / Failed` | È disponibile un errore terminale tramite `Error`. |

Solo `EventReady` aggiorna `Out`. Il server deve restituire HTTP 200 con media type `text/event-stream`. HTTP 204 interrompe la riconnessione. In caso di stato o media type non valido, `ResponseHead` conserva gli header e lo stato della risposta ricevuta. EOF non completa un evento incompiuto.

## Riconnessione

Il ritardo iniziale di ripetizione è di 3 secondi e il massimo è di 60 secondi per impostazione predefinita. `MaxReconnects` conta i tentativi durante il ciclo di vita del client, ha valore predefinito `UINT32_MAX` e disabilita la riconnessione automatica se impostato a `0`. EOF ed errori di risoluzione nomi, connessione, lettura, scrittura e timeout possono innescare una ripetizione. Gli errori di protocollo, configurazione, limiti di parsing e allocazione sono terminali. Esauriti i tentativi, un normale EOF diventa `Closed` e un errore di rete diventa `Failed`.

Il ritardo `retry` del server persiste tra le riconnessioni ed è limitato da `MaxReconnectDelay`. Un separatore completo di riga vuota conferma l'ID dell'evento, incluso un aggiornamento contenente solo un ID. Gli eventi successivi privi di un nuovo ID lo ereditano. Le richieste di riconnessione vengono avviate dentro `Poll` trascorso il ritardo. `Close` è idempotente. Alla connessione successiva il client invia l'ultimo ID evento non vuoto. È il server a determinare quali eventi inviare.

## API script

Crea `VS::Http::sse_options` con `VS::Http::make_sse_options()`. I relativi setter sono `set_limits(line_bytes, event_bytes, buffer_bytes, poll_bytes)`, `set_reconnect(initial_ms, maximum_ms, maximum_reconnects)`, `set_idle_timeout(milliseconds)` (`-1` disabilita il timeout di inattività), `set_request(request)` e `set_backend(id)`.

`VS::Http::connect_sse(context, url)` e `VS::Http::connect_sse_with_options(context, url, options)` restituiscono un `VS::Http::sse_client`. L'argomento URL sovrascrive l'URL presente nella richiesta fornita. Usa `poll()` per farlo avanzare e `close()` per arrestarlo. Leggi `event_data()`, `event_type()` ed `event_id()` dopo che `poll()` ha restituito `1`. Gli altri accessor sono `last_event_id()`, `response_status()`, `reconnect_count()`, `reconnect_remaining()` (millisecondi), `error_code()`, `error()` e l'identificatore diagnostico `message_id()`.

Per una risposta SSE continua lato server, usa [`reply_stream`](streaming.md) con `text/event-stream`. Per una risposta bufferizzata, usa `create_response` e `reply_response`.

<!-- docs-navigation -->

---

[Http](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/it-IT/index.md)

[en-US](../../en-US/Reference/sse-client.md) · [de-DE](../../de-DE/Reference/sse-client.md) · [es-ES](../../es-ES/Reference/sse-client.md) · [fr-FR](../../fr-FR/Reference/sse-client.md) · [it-IT](sse-client.md) · [ja-JP](../../ja-JP/Reference/sse-client.md) · [ko-KR](../../ko-KR/Reference/sse-client.md) · [pt-BR](../../pt-BR/Reference/sse-client.md) · [ru-RU](../../ru-RU/Reference/sse-client.md) · [zh-CN](../../zh-CN/Reference/sse-client.md) · [zh-TW](../../zh-TW/Reference/sse-client.md)
