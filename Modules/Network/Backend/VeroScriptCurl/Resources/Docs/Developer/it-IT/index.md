# VeroScriptCurl

Curl gestisce il client HTTP concreto in `Private/HttpClient.cpp`, la configurazione delle dipendenze di curl e le note legali originali di curl. Il relativo provider implementa il contratto Http; non possiede servizi di trasporto Boost né WebSocket.

La proprietà condivisa di contesti e operazioni, la composizione del registro, i confini dell'SDK e le opzioni di compilazione sono documentati in [Network](../../../../../../VeroScriptNetwork/Resources/Docs/Developer/it-IT/index.md).

[CMakeLists.txt](../../../../CMakeLists.txt) · [README](../../../../README.md) · [Utente](../../User/it-IT/index.md)

<a id="provider-registration"></a>

Il provider `curl` registra `http-client` / `veroscript.http.client` / `0.1.1` con un payload factory `Http::Backend::IClientService*`. Le factory sono stateless; la registrazione non avvia alcuna operazione di I/O e rifiuta le configurazioni sconosciute. Il rilevamento dinamico utilizza `veroscript_extension_query`; la registrazione statica utilizza `veroscript_curl_query` / `Curl::QueryModule`. Curl utilizza hook opachi non proprietari per la prontezza dei socket e i timer e non ha alcuna dipendenza da header o librerie Boost. Il suo backend HTTPS segue la configurazione TLS propria di curl. Mantieni le patch di curl incluse, la distribuzione delle dipendenze statiche e i requisiti delle librerie di sistema Unix all'interno di questo modulo; qualifica servizi mancanti o incompatibili, lease e consumer di SDK/pacchetti rilocati rispetto alla build effettiva.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/Developer/it-IT/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
