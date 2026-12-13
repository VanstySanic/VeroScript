# Network — Riferimento di rete

Le regole condivise per l'installazione dei frontend e la selezione dei backend sono specificate in [Network](../index.md#backend-selection).

`vs-network` fornisce contesti, operazioni, URL, DNS, TCP/UDP, byte pipe, esecuzione di file e TLS condiviso; Http e WebSocket rimangono moduli indipendenti. L'ID di registrazione nativo è `network`, il namespace script è `VS::Network`, il target CMake è `VeroScript::Network`. I binding richiedono il Core corrispondente; un SDK nativo non richiede Core. Http e WebSocket fissano il pacchetto Network corrispondente; per l'installazione offline dichiara esplicitamente il relativo archivio locale.

`FUrl::TryResolve` segue la sezione 5 di RFC 3986 per URL di rete basati su authority. Solo i segmenti letterali con punti nel percorso vengono normalizzati; gli slash ripetuti, gli escape percentuali e i punti in query o frammento vengono preservati. Una query vuota è distinta da una query assente; un riferimento vuoto eredita la query e rimuove il frammento precedente. Un'authority con percorso vuoto diventa `/`; gli URI opachi come `g:h` vengono rifiutati. Il fallimento preserva l'output. La codifica percentuale viene eseguita una volta per byte; la modalità form mappa esplicitamente `+` e spazio e le stringhe preservano i byte NUL.

La modalità Background gestisce un thread I/O nativo per contesto; `HostDriven` richiede chiamate delimitate a `PollIo` sul thread creatore. `PollIo` non esegue mai il dispatch dei callback e non può essere chiamato ricorsivamente. `Dispatch` esegue i callback sul thread creatore in batch stabili, con una registrazione e un dispatch di completamento per operazione. La pubblicazione terminale può precedere l'inserimento in coda, quindi continua a guidare I/O e dispatch. Una registrazione di completamento fallita può essere ritentata se l'allocazione della coda è fallita. Un errore di allocazione durante `Dispatch` preserva coda e quota e riporta `0`/`Allocation`. Gli errori nei callback conservano un codice strutturato anche se l'allocazione del testo fallisce.

`Wait` è puramente osservativo: `0 Completed`, `1 WaitTimedOut` (senza annullamento), `2 RequiresPoll` per lavoro `HostDriven` non terminato. I timeout sono in millisecondi, `-1` illimitato, `0` immediato; le scadenze delle operazioni includono l'accodamento a partire dall'invio. Annullamento e completamento pubblicano un solo stato terminale. `Result<T>` deve corrispondere al risultato completato; l'accesso in stato pendente, fallito o con tipo errato fallisce. `Shutdown` annulla il lavoro e chiude le risorse registrate; i risultati trattenuti e gli `Owner` del codice possono sopravvivere al contesto pubblico ma non possono riprendere l'I/O.

`MaxRetainedBytes` ha valore predefinito di 256 MiB per buffer applicativi gestiti, pipe, code, corpi di protocollo e risultati trattenuti. Il completamento logico o `Shutdown` non rilascia anticipatamente i dati trattenuti esternamente. `MemoryUsage` espone `retained`, `peak` e `limit` (negli script `retained_bytes`, `peak_retained_bytes`, `memory_limit`). Non rappresenta un tetto rigido su RSS, sistema operativo, backend, allocatore, copie del chiamante o riallocazioni temporanee. Un errore `Allocation` o `Internal` dell'esecutore chiude il contesto e risveglia le operazioni in attesa; esegui comunque `Shutdown` e distruzione normalmente. La pulizia termina senza richiedere una nuova lista di operazioni o l'allocazione di stringhe di errore. Le chiamate DNS e file native possono sopravvivere all'annullamento logico e ritardare lo shutdown fisico; una chiusura ritardata dentro `PollIo` può attendere il lavoro nativo.

TCP consente una lettura attiva più una coda seriale delimitata di scritture; `MaxQueuedWrites` e `MaxBufferBytes` ne limitano conteggio e byte. L'annullamento di una scrittura in coda rimuove solo quest'ultima; l'annullamento di una lettura o scrittura di sistema attiva chiude il socket e il resto del lavoro. `FTcpListener` supporta `accept` asincrono e chiusura idempotente. UDP preserva i datagrammi vuoti; la ricezione riporta dimensioni copiate e originali ed eventuale troncamento. `SetBroadcast` e `JoinMulticast`/`LeaveMulticast` selezionano esplicitamente le interfacce; il recapito effettivo dipende da piattaforma e rete.

Script: `parse_url`/`resolve_url` restituiscono `scheme`, `host`, `port`, `path`, `query`, `fragment`, `has_query`, `has_fragment`, `explicit_port`, `ipv6`, `authority`, `target`, `to_string` e `without_fragment`. `percent_encode`/`decode` accettano una modalità form esplicita. `create_context(host_driven)`, `resolve`, `connect`, `listen` e `bind_udp` restituiscono handle e operazioni tipizzati; i socket espongono `send`, `receive`, `accept` asincroni e `close`. `operation` fornisce `done`, `state`, `cancel`, `error`, `error_code`, `message_id`, `wait` e risultati tipizzati; il conteggio è un `int64` controllato. Tutti gli handle trattengono contesto e codice per l'intera durata effettiva della risorsa. `RetainCodeOwner` deduplica la proprietà condivisa (inclusi gli handle alias nulli), non l'indirizzo grezzo; puntatori nudi senza blocco di controllo non sono `Owner` validi.

Carica Network prima dei moduli di protocollo selezionati e dichiara le relative dipendenze di pacchetto. Distribuisci la libreria `VeroScriptBoostRuntime` corrispondente con i provider Boost, accanto agli host Windows o nel layout dei moduli nativi. iOS utilizza la registrazione statica nella stessa immagine host. Queste API native non forniscono un trasporto per browser o Node né `await`/`future` a livello di linguaggio.

- [Completamento e ciclo di vita del programma](completion.md)
- [Diagnostica e localizzazione](diagnostics.md)
- [File e output atomico](files.md)
- [Flussi di byte delimitati](streaming.md)
- [Configurazione TLS](tls.md)

## Valori predefiniti

| API | Valore |
| --- | --- |
| `FContextOptions::MaxOperations` | `1024` |
| `MaxCallbacks` | `1024` |
| `MaxConnections` | `256` |
| `MaxQueuedWrites` | `64` |
| `MaxBufferBytes` | `16 MiB` |
| `MaxRetainedBytes` | `256 MiB` |

<!-- docs-navigation -->

---

[Network](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/it-IT/index.md)

[en-US](../../en-US/Reference/README.md) · [de-DE](../../de-DE/Reference/README.md) · [es-ES](../../es-ES/Reference/README.md) · [fr-FR](../../fr-FR/Reference/README.md) · [it-IT](README.md) · [ja-JP](../../ja-JP/Reference/README.md) · [ko-KR](../../ko-KR/Reference/README.md) · [pt-BR](../../pt-BR/Reference/README.md) · [ru-RU](../../ru-RU/Reference/README.md) · [zh-CN](../../zh-CN/Reference/README.md) · [zh-TW](../../zh-TW/Reference/README.md)
