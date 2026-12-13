# Messaggi e frame di controllo WebSocket

`Send(FMessage)` invia un messaggio completo e richiede `bFinal=true`. `SendFragment` avvia o continua un messaggio: il primo frammento fissa il tipo testo o binario e quello finale segna il completamento. Finché è in corso una trasmissione frammentata, un altro messaggio applicativo completo fallisce con `State`; `Ping` e chiusura restano possibili. L'annullamento di un frammento in coda non altera lo stato del messaggio; l'annullamento di una scrittura attiva chiude la connessione. La validazione UTF-8 copre l'intero messaggio di testo e può attraversare i confini dei frammenti; tutti i frammenti condividono `MaxMessageBytes`. Un frammento rifiutato non consuma lo stato dei frammenti già completati.

`Receive` restituisce messaggi interi per impostazione predefinita. `bReceiveFragments` restituisce chunk di byte delimitati con `bFirst`/`bFinal`, senza garanzia di coincidenza con i confini di frame o UTF-8. Un chunk è un messaggio completo solo se ENTRAMBI i flag sono `true`; non eseguire il parsing del solo chunk finale come JSON. Gli snapshot immutabili dei risultati trattengono la quota del payload finché operazioni o risultati restano in vita.

`Ping` ammette ≤125 byte attraverso la coda seriale di scrittura; il backend gestisce il `Pong` automatico. `TryTakeControl` è non bloccante, preserva l'output in assenza di eventi e la coda delimitata deve essere drenata. L'overflow chiude la connessione con `Limit`; i messaggi completi già in coda restano leggibili, le ricezioni successive segnalano `Limit`, mentre le ricezioni già annullate restano `Cancelled`. `IdleTimeout` ha valore predefinito di 60 s e `bKeepAlivePings` è `true`; `nullopt` disabilita il timeout di inattività. Il keepalive non sostituisce le scadenze totali per singola operazione.

I subprotocolli sono offerte ordinate del client e preferenze del server, token HTTP non vuoti sensibili alle maiuscole senza duplicati, con ≤128 voci e ≤16 KiB serializzati. Il server sceglie la prima intersezione preferita; `bRequireSubprotocol` è `false` per impostazione predefinita, mentre `true` richiede un protocollo negoziato configurato. I client rifiutano selezioni duplicate, multiple o non offerte. `Subprotocol()` è immutabile. I byte preletti dal server sopravvivono all'handshake, con una riserva conservativa di 64 KiB per l'handshake quando vengono usate preferenze di protocollo. `Close` annulla i timer anche se gli handle restano trattenuti.

Negli script, `make_options` supporta `set_receive_fragments`, `set_compression`, `set_limits`, `set_timeout`, `set_idle_timeout`, `set_tls` e configurazione copiata. `send_text_fragment`, `send_binary_fragment`, `ping` e `try_control` espongono i dati; l'operazione di ricezione dispone di `is_text`, `is_first`, `is_final` e `data`, mentre il controllo dispone di `has_value`, `is_ping` e `payload`. `add_subprotocol`, `clear_subprotocols`, `set_require_subprotocol` e `connection.subprotocol` espongono la negoziazione. L'assenza di eventi di controllo produce un payload vuoto con `has_value=false`.

## Valori predefiniti

| API | Valore |
| --- | --- |
| `FOptions::MaxMessageBytes` | `16 MiB` |
| `MaxQueuedBytes / MaxQueuedMessages` | `32 MiB / 128` |
| `Close(Code)` | `1000` |

<!-- docs-navigation -->

---

[WebSocket](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/it-IT/index.md)

[en-US](../../en-US/Reference/websocket.md) · [de-DE](../../de-DE/Reference/websocket.md) · [es-ES](../../es-ES/Reference/websocket.md) · [fr-FR](../../fr-FR/Reference/websocket.md) · [it-IT](websocket.md) · [ja-JP](../../ja-JP/Reference/websocket.md) · [ko-KR](../../ko-KR/Reference/websocket.md) · [pt-BR](../../pt-BR/Reference/websocket.md) · [ru-RU](../../ru-RU/Reference/websocket.md) · [zh-CN](../../zh-CN/Reference/websocket.md) · [zh-TW](../../zh-TW/Reference/websocket.md)
