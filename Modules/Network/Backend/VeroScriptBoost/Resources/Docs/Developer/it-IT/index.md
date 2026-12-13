# VeroScriptBoost

Boost gestisce Asio/Beast, l'integrazione con OpenSSL e `Private/Runtime` (`VeroScriptBoostRuntime`). Mantieni queste implementazioni concrete e gli inventari dei sorgenti di terze parti all'interno di questo modulo; l'SDK frontend rimane indipendente da tali tipi.

La proprietà condivisa di contesti e operazioni, la composizione del registro, i confini dell'SDK e le opzioni di compilazione sono documentati in [Network](../../../../../../VeroScriptNetwork/Resources/Docs/Developer/it-IT/index.md).

[CMakeLists.txt](../../../../CMakeLists.txt) · [README](../../../../README.md) · [Utente](../../User/it-IT/index.md)

<a id="provider-registration"></a>

Il provider `boost` registra `network` (`veroscript.network`), oltre a `http-server` (`veroscript.http.server`) e `websocket-client` / `websocket-server` (`veroscript.websocket`) quando tali target di protocollo sono abilitati. Questi contratti utilizzano la versione `0.1.1`. I payload delle factory sono rispettivamente `Network::Backend::IService*`, `Http::Backend::IServerService*` e `WebSocket::Backend::IService*`. Le factory sono stateless, la registrazione non avvia alcuna operazione di I/O e le configurazioni sconosciute vengono rifiutate. Il rilevamento dinamico utilizza `veroscript_extension_query`; la registrazione statica utilizza `veroscript_boost_query` / `Boost::QueryModule`. Solo Boost possiede `VeroScriptBoostRuntime`; i frontend e Curl non devono installarne una seconda copia. Qualifica i metadati dei protocolli abilitati/disabilitati, i lease e i consumer rilocati rispetto alle identità corrispondenti di foundation/Core.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/Developer/it-IT/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
