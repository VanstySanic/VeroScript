# Network

Installa i pacchetti frontend per le API che utilizzi insieme ai backend nativi selezionati. `vs-boost` fornisce `network` e i relativi servizi HTTP-server e WebSocket abilitati; `vs-curl` fornisce `http-client`. La sola installazione del frontend non fornisce alcun trasporto. Servizi mancanti o incompatibili segnalano un errore.

<a id="backend-selection"></a>

Negli script, `VS::Network::create_context_with_backend("boost", false)` seleziona esplicitamente l'esecutore. Le opzioni di HTTP client/server, SSE e WebSocket usano `set_backend` per sovrascrivere il valore predefinito dell'ambiente. Una richiesta vuota eredita `services.<service>.backend`; se è assente, `auto` prova i provider abilitati in ordine di ID backend. Un valore esplicito `auto` sovrascrive un valore predefinito configurato; `none` oppure un valore di configurazione esplicitamente vuoto disabilita il servizio. Servizi richiesti mancanti generano un errore chiaro; gli errori a runtime non ripetono le operazioni su un altro backend. `boost` e `curl` sono ID di provider, non valori predefiniti fissi. I consumer C++ forniscono istanze di servizio tipizzate; questi token di selezione per script non sostituiscono il contratto di corrispondenza delle istanze nelle opzioni C++.

`vs-network` · `VeroScript::Network`

- [Completamento e ciclo di vita del programma](Reference/completion.md)
- [Diagnostica e localizzazione](Reference/diagnostics.md)
- [File e output atomico](Reference/files.md)
- [Riferimento di rete](Reference/README.md)
- [Flussi di byte delimitati](Reference/streaming.md)
- [Configurazione TLS](Reference/tls.md)

[Boost](../../../../../Backend/VeroScriptBoost/Resources/Docs/User/it-IT/index.md) · [Curl](../../../../../Backend/VeroScriptCurl/Resources/Docs/User/it-IT/index.md) · [P2P](../../../../../VeroScriptP2P/Resources/Docs/User/it-IT/index.md) · [DataChannel](../../../../../Backend/VeroScriptDataChannel/Resources/Docs/User/it-IT/index.md)

## Risoluzione del backend `"auto"` negli script (0.6.1)

Quando le chiamate script per client/server HTTP, SSE o WebSocket richiedono `set_backend("auto")`, l'ID effettivo del descrittore del provider risolto viene scritto nella copia delle opzioni della singola chiamata prima della costruzione nativa (`NET-01`), evitando errori di mancata corrispondenza del backend letterale `"auto"` e preservando al contempo la corrispondenza esplicita dell'ID backend e la semantica di disabilitazione di `"none"`.

<!-- docs-navigation -->

---

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
