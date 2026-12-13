# WebSocket

Le regole condivise per l'installazione dei frontend e la selezione dei backend sono specificate in [Network](../../../../../VeroScriptNetwork/Resources/Docs/User/it-IT/index.md#backend-selection).

`vs-websocket` · `VeroScript::WebSocket`

- [Completamento e ciclo di vita del programma](Reference/completion.md)
- [Diagnostica e localizzazione](Reference/diagnostics.md)
- [Adattatori JSON](Reference/json-adapters.md)
- [Riferimento di rete](Reference/README.md)
- [Configurazione TLS](Reference/tls.md)
- [Compressione WebSocket](Reference/websocket-compression.md)
- [Proxy CONNECT per WebSocket](Reference/websocket-proxy.md)
- [Riconnessione WebSocket delimitata](Reference/websocket-reconnect.md)
- [Messaggi e frame di controllo WebSocket](Reference/websocket.md)

[Network](../../../../../VeroScriptNetwork/Resources/Docs/User/it-IT/index.md)

[Boost](../../../../../Backend/VeroScriptBoost/Resources/Docs/User/it-IT/index.md) · [Curl](../../../../../Backend/VeroScriptCurl/Resources/Docs/User/it-IT/index.md)

Nella versione 0.6.1 (`NET-01`), le chiamate script per client WebSocket, upgrade e riconnessione che utilizzano `set_backend("auto")` risolvono `"auto"` nell'ID effettivo del descrittore del provider selezionato sulla copia delle opzioni della singola chiamata, preservando al contempo la corrispondenza esplicita dell'ID e la semantica di disabilitazione di `"none"`.

<!-- docs-navigation -->

---

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
