# WebSocket — Riferimento di rete

Le regole condivise per l'installazione dei frontend e la selezione dei backend sono specificate in [Network](../../../../../../VeroScriptNetwork/Resources/Docs/User/it-IT/index.md#backend-selection).

`vs-websocket` fissa la versione corrispondente di `vs-network`; l'ID nativo è `websocket`, il namespace script è `VS::WebSocket`, il target CMake è `VeroScript::WebSocket`, con il target opzionale `VeroScript::WebSocketBindings` per il Core corrispondente. Carica `network` prima di `websocket` e dichiara le dipendenze. WebSocket standalone non richiede Http, curl o Json. La composizione C++ opzionale con Json utilizza `COMPONENTS Json`.

`FConnection` supporta client e server `ws`/`wss`, messaggi di testo e binari, compressione opzionale, `Pong` automatico e code delimitate. Le letture native proseguono anche senza una ricezione script pendente, consentendo l'avanzamento di `Ping` e chiusura. Si applicano le regole di contesto relative a operazioni, dispatch, scadenze, ciclo di vita e quote. Negli script, `connect`, `listen` e le varianti TLS/`with_options` restituiscono operazioni specifiche del protocollo; l'accesso a un risultato con tipo errato, non terminato o fallito genera un errore. Le opzioni sono snapshot per valore. Mantieni la libreria condivisa `BoostRuntime` insieme ai provider nativi distribuiti; tutti i componenti nativi devono corrispondere per Core, build, piattaforma e toolchain.

- [Completamento e ciclo di vita del programma](completion.md)
- [Diagnostica e localizzazione](diagnostics.md)
- [Adattatori JSON](json-adapters.md)
- [Configurazione TLS](tls.md)
- [Compressione WebSocket](websocket-compression.md)
- [Proxy CONNECT per WebSocket](websocket-proxy.md)
- [Riconnessione WebSocket delimitata](websocket-reconnect.md)
- [Messaggi e frame di controllo WebSocket](websocket.md)

<!-- docs-navigation -->

---

[WebSocket](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/it-IT/index.md)

[en-US](../../en-US/Reference/README.md) · [de-DE](../../de-DE/Reference/README.md) · [es-ES](../../es-ES/Reference/README.md) · [fr-FR](../../fr-FR/Reference/README.md) · [it-IT](README.md) · [ja-JP](../../ja-JP/Reference/README.md) · [ko-KR](../../ko-KR/Reference/README.md) · [pt-BR](../../pt-BR/Reference/README.md) · [ru-RU](../../ru-RU/Reference/README.md) · [zh-CN](../../zh-CN/Reference/README.md) · [zh-TW](../../zh-TW/Reference/README.md)
