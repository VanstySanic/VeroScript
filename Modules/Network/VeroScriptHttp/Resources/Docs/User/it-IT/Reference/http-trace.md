# Catene di risposte HTTP e statistiche

`FAttemptDetails` è immutabile. Una risposta riuscita condivide i dettagli del proprio tentativo finale; `FAttemptHistory` espone anche le intestazioni completate dopo un errore di trasporto, un annullamento, un timeout o una chiusura. Gli snapshot conservano dati e codice anche dopo la chiusura del contesto; le copie condividono i dettagli, ma l'archiviazione di nuove cronologie o catene rimane addebitata alla quota.

`Responses` registra le intestazioni informative, di reindirizzamento e finali complete in ordine di arrivo, escludendo le intestazioni parziali e quelle dei proxy `CONNECT`. `Status`, `Url` e `Method` descrivono la risposta effettiva; `Locations` preserva duplicati, valori vuoti e ordine. `bRedirectFollowed` indica che il backend ha effettivamente seguito il reindirizzamento, `RedirectUrl` il target risolto; `RedirectMethod` è noto solo quando una successiva intestazione completa lo conferma, altrimenti è vuoto. I reindirizzamenti sono disabilitati per impostazione predefinita. `301`/`302` possono cambiare `POST` in `GET`, `303` in `GET` tranne per `HEAD`, mentre `307`/`308` preservano metodo e corpo. I flussi richiedono factory di replay; tutti gli hop condividono la scadenza e i limiti cumulativi. Un reindirizzamento seguito senza successo è un errore di trasporto visibile nella cronologia, non un successo fittizio.

Gli header di richiesta personalizzati seguono le regole di inoltro fissate di curl, inclusi gli header ordinari tra destinazioni diverse; `Authorization`, `Cookie` e `Host` usano i comportamenti predefiniti speciali di curl. Questa API di tracciamento non controlla l'inoltro. L'intestazione anticipata di `SendStream` ha dettagli indipendenti con `Statistics.bFinal=false`; non cambia mai all'arrivo del corpo successivo o dei dettagli finali.

Le statistiche native opzionali `uint64` del backend vengono mappate a `int64` negli script, con `-1` per non disponibile; l'overflow genera un errore, mentre lo zero rimane valido. I tempi sono espressi in microsecondi: `TotalTimeUs` riguarda solo il tentativo corrente, `QueueTimeUs` l'attesa in curl dopo l'ammissione del modulo, `NameLookup`, `Connect`, `AppConnect`, `PreTransfer` e `StartTransfer` sono traguardi cumulativi, e `RedirectTimeUs` totalizza i reindirizzamenti prima del trasferimento finale. `AppConnect` può essere zero per connessioni riutilizzate o non TLS. I traguardi dei reindirizzamenti non vanno trattati come fasi di connessione isolate. `NewConnections` e `FollowedRedirects` contano gli eventi effettivi.

`LastTransferDownloadedBytes` e `UploadedBytes` rappresentano il payload finale di curl senza header, con il download misurato prima della decodifica del contenuto. `ReceivedHeaderBytes` include tutte le righe di intestazione recapitate, comprese risposte informative e trailer, escludendo i `CONNECT` soppressi. `AcceptedBodyBytes` include il corpo dei reindirizzamenti recapitato, ma non eventuali replay duplicati dopo una pausa. Nel tentativo, `DownloadedBytes` è il corpo accettato e `UploadedBytes` è il payload finale del backend; i limiti di upload prepagati non sono misurazioni del traffico. Non vengono riportati ritrasmissioni TCP, framing TLS, buffer completi del backend o totali fisici sul cavo. Negli script, `response.details` e `attempt.details` espongono `response_count`, `response` e `statistics`, l'intestazione espone `status`, `url`, `method`, `location_count`, `location`, `redirect_followed`, `redirect_url` e `redirect_method`, le statistiche in `snake_case` e `is_final`. Le risposte costruite manualmente non dispongono di dettagli client.

## Esempi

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

[Http](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/it-IT/index.md)

[en-US](../../en-US/Reference/http-trace.md) · [de-DE](../../de-DE/Reference/http-trace.md) · [es-ES](../../es-ES/Reference/http-trace.md) · [fr-FR](../../fr-FR/Reference/http-trace.md) · [it-IT](http-trace.md) · [ja-JP](../../ja-JP/Reference/http-trace.md) · [ko-KR](../../ko-KR/Reference/http-trace.md) · [pt-BR](../../pt-BR/Reference/http-trace.md) · [ru-RU](../../ru-RU/Reference/http-trace.md) · [zh-CN](../../zh-CN/Reference/http-trace.md) · [zh-TW](../../zh-TW/Reference/http-trace.md)
