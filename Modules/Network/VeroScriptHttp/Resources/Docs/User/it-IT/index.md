# Http

Le regole condivise per l'installazione dei frontend e la selezione dei backend sono specificate in [Network](../../../../../VeroScriptNetwork/Resources/Docs/User/it-IT/index.md#backend-selection).

`vs-http` · `VeroScript::Http`

- [Policy del client HTTP](Reference/client-policy.md)
- [Completamento e ciclo di vita del programma](Reference/completion.md)
- [Diagnostica e localizzazione](Reference/diagnostics.md)
- [File e output atomico](Reference/files.md)
- [Catene di risposte HTTP e statistiche](Reference/http-trace.md)
- [Adattatori JSON](Reference/json-adapters.md)
- [Upload e parsing multipart](Reference/multipart.md)
- [Riferimento di rete](Reference/README.md)
- [Routing HTTP](Reference/routing.md)
- [Client SSE](Reference/sse-client.md)
- [Flussi di byte delimitati](Reference/streaming.md)
- [Configurazione TLS](Reference/tls.md)
- [Upgrade da HTTP a WebSocket](Reference/upgrade.md)

[Network](../../../../../VeroScriptNetwork/Resources/Docs/User/it-IT/index.md)

[Boost](../../../../../Backend/VeroScriptBoost/Resources/Docs/User/it-IT/index.md) · [Curl](../../../../../Backend/VeroScriptCurl/Resources/Docs/User/it-IT/index.md)

Nella versione 0.6.1 (`NET-01`), le chiamate script per server HTTP, client HTTP e SSE che utilizzano `set_backend("auto")` risolvono `"auto"` nell'ID effettivo del descrittore del provider selezionato sulla copia delle opzioni della singola chiamata, preservando al contempo la corrispondenza esplicita dell'ID e la semantica di disabilitazione di `"none"`.

<!-- docs-navigation -->

---

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
