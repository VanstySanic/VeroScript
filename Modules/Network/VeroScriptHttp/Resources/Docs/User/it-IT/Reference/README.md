# Http — Riferimento di rete

Le regole condivise per l'installazione dei frontend e la selezione dei backend sono specificate in [Network](../../../../../../VeroScriptNetwork/Resources/Docs/User/it-IT/index.md#backend-selection).

`vs-http` dipende dalla versione corrispondente di `vs-network`, non da WebSocket o JSON. L'ID di registrazione nativo è `http`, il namespace script è `VS::Http`, il target CMake è `VeroScript::Http`; il componente opzionale `Bindings` fornisce `VeroScript::HttpBindings` con il Core corrispondente. Carica prima `network`, poi `http`, e dichiara le dipendenze visibili. Gli header pubblici nativi non espongono alcun tipo di curl o Boost.

L'API fornisce client e server bufferizzati e in streaming, route, multipart, SSE e file. I punti di ingresso script includono `create_client`, `create_request`, `listen`, `create_response` e l'accesso tipizzato ai risultati delle operazioni. Le stringhe preservano i byte NUL binari. Le opzioni sono copie per valore e vengono acquisite come snapshot al momento dell'invio. Le scadenze delle operazioni, il dispatch dei completamenti sul thread creatore, il conteggio della memoria trattenuta e l'annullamento seguono le regole di Network. Uno stato HTTP 4xx o 5xx non costituisce di per sé un errore di trasporto.

I form e i normali setter del corpo sostituiscono le modalità di corpo in conflitto. I form URL-encoded utilizzano esplicitamente la codifica percentuale per form, inclusa la gestione di `+` e spazi; il formato multipart preserva i campi ripetuti e i byte binari. Le risposte server bufferizzate utilizzano `response_builder` e `exchange.reply_response`; `add_header` e `set_header` preservano la rispettiva semantica documentata di duplicazione e sostituzione. Il lettore e il codificatore SSE operano sui dati degli eventi senza aggiungere un ciclo di riconnessione; consulta l'argomento sul client SSE per la riconnessione. La composizione JSON C++ opzionale richiede `COMPONENTS Json` e non forza l'inclusione di JSON nel pacchetto di base.

- [Policy del client HTTP](client-policy.md)
- [Completamento e ciclo di vita del programma](completion.md)
- [Diagnostica e localizzazione](diagnostics.md)
- [File e output atomico](files.md)
- [Catene di risposte HTTP e statistiche](http-trace.md)
- [Adattatori JSON](json-adapters.md)
- [Upload e parsing multipart](multipart.md)
- [Routing HTTP](routing.md)
- [Client SSE](sse-client.md)
- [Flussi di byte delimitati](streaming.md)
- [Configurazione TLS](tls.md)
- [Upgrade da HTTP a WebSocket](upgrade.md)

<!-- docs-navigation -->

---

[Http](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/it-IT/index.md)

[en-US](../../en-US/Reference/README.md) · [de-DE](../../de-DE/Reference/README.md) · [es-ES](../../es-ES/Reference/README.md) · [fr-FR](../../fr-FR/Reference/README.md) · [it-IT](README.md) · [ja-JP](../../ja-JP/Reference/README.md) · [ko-KR](../../ko-KR/Reference/README.md) · [pt-BR](../../pt-BR/Reference/README.md) · [ru-RU](../../ru-RU/Reference/README.md) · [zh-CN](../../zh-CN/Reference/README.md) · [zh-TW](../../zh-TW/Reference/README.md)
