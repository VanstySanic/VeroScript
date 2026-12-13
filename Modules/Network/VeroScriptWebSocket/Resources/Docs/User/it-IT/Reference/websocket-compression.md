# Compressione WebSocket

`CompressionSupported(service)` segnala la capacità di compilazione, `bCompression` richiede la negoziazione (valore predefinito `false`), `CompressionInfo()` riporta il risultato effettivo immutabile; un peer può rifiutare e i normali messaggi proseguono. Il risultato sopravvive alla chiusura della connessione o del contesto. Le finestre di compressione hanno valore predefinito 15 in entrambe le direzioni, con intervallo configurabile 9–15; i flag `no-context-takeover` sono `false` per impostazione predefinita, `Level=8` (0–9), `MemoryLevel=4` (1–9). I prefissi client/server si riferiscono alla direzione del protocollo, non a locale/remoto. Le informazioni non negoziate risultano disabilitate con finestre a zero.

Una finestra di compressione a 8 bit non è supportata e non viene mai convertita silenziosamente in 9. Il server salta le offerte che richiedono un proprio output a 8 bit, mentre il client rifiuta tali selezioni. Una configurazione locale non valida produce `InvalidArgument`. Prima dell'allocazione del codec, la negoziazione verifica nomi, grammatica, duplicati, valori, vincoli dell'offerta e capacità; scelte sconosciute, duplicate, mancanti o non supportate producono `Protocol`. Il server sceglie la prima offerta supportata in ordine di arrivo, inclusi elenchi separati da virgola, campi multipli e numeri tra virgolette.

I limiti di payload, messaggi e code utilizzano byte applicativi, decompressi in ricezione; un input compresso minuscolo non può aggirarli. Il superamento produce `Limit`, DEFLATE o frame non validi producono `Protocol`, una chiusura pulita `Closed`, un errore di lettura nativo `Read`, il timeout di inattività `TimedOut`. Il primo motivo terminale viene conservato dopo il drenaggio dei messaggi completi in coda. Ciascuna connessione in negoziazione riserva 1 MiB di quota del contesto prima dell'allocazione del codec; la riserva viene rilasciata se la negoziazione è rifiutata, altrimenti viene trattenuta per l'intero ciclo di vita effettivo del codec. Si tratta di una riserva gestita conservativa, non del picco esatto di memoria del processo.

Quando la compressione è esclusa in compilazione, `compression_supported` è `false` e abilitarla restituisce `Unsupported`; il normale supporto `ws`/`wss` rimane disponibile. Il descrittore delle dipendenze installato riporta `websocketCompression`. Negli script, `make_compression_options` espone getter e setter per `client_window_bits`, `server_window_bits`, `level`, `memory_level` e `no_context_takeover`; `options.set_compression_options` ne acquisisce uno snapshot. `connection.compression` espone i risultati `enabled`, `window` e `takeover`. La compressione non modifica la semantica di messaggi di testo, binari, vuoti, frammenti o frame di controllo.

## Esempi

```VeroScript
VS::WebSocket::compression_options compression = VS::WebSocket::make_compression_options();
compression.set_server_window_bits(12);
compression.set_client_no_context_takeover(true);
VS::WebSocket::options options = VS::WebSocket::make_options();
options.set_compression(true);
options.set_compression_options(compression);
// Query after a successful connection.
VS::WebSocket::compression_info actual = connection.compression();
```

<!-- docs-navigation -->

---

[WebSocket](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/it-IT/index.md)

[en-US](../../en-US/Reference/websocket-compression.md) · [de-DE](../../de-DE/Reference/websocket-compression.md) · [es-ES](../../es-ES/Reference/websocket-compression.md) · [fr-FR](../../fr-FR/Reference/websocket-compression.md) · [it-IT](websocket-compression.md) · [ja-JP](../../ja-JP/Reference/websocket-compression.md) · [ko-KR](../../ko-KR/Reference/websocket-compression.md) · [pt-BR](../../pt-BR/Reference/websocket-compression.md) · [ru-RU](../../ru-RU/Reference/websocket-compression.md) · [zh-CN](../../zh-CN/Reference/websocket-compression.md) · [zh-TW](../../zh-TW/Reference/websocket-compression.md)
