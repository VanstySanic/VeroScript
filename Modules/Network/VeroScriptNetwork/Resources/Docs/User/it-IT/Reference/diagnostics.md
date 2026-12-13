# Diagnostica e localizzazione

Network, Http e WebSocket possiedono rispettivamente `network.json`, `http.json` e `websocket.json` in `Resources/Localization/<locale>`. `FError::Id()` è stabile e privo di allocazioni, vuoto in caso di successo e `network.unknown` per un valore enum sconosciuto. I trasporti di protocollo condividono questo dominio di errore. `operation.message_id`, `error_code` ed `error` espongono ID, codice e dettaglio grezzo; anche il lavoro in sospeso può avere un ID vuoto, quindi verifica sempre stato e successo. La diagnostica di flussi, SSE, multipart, tentativi/cronologia e riconnessione segue la stessa regola.

L'argomento 0 è il dettaglio grezzo. Le categorie sono tradotte, mentre i dettagli del backend restano nella forma originale; non basare mai la logica di controllo sui messaggi tradotti o del sistema operativo. Gli errori di binding sincroni usano `network.binding`, `http.binding` e `websocket.binding` tramite `FScriptError.MessageId`/`MessageArgs`. Gli errori esistenti e il primo errore sopravvivono al fallimento dell'allocazione dei metadati di visualizzazione. Gli SDK nativi indipendenti non hanno dipendenze da Core né da uno stato linguistico globale.

Monta `share/VeroScript<Module>/Resources/Localization` da ciascun modulo installato nel resolver delle risorse dell'host. Http e WebSocket necessitano anche del file `network.json` della propria dipendenza Network, che non viene duplicato. Un host combinato può montare separatamente queste directory dei moduli oppure distribuire una radice di catalogo unificata che conservi tutti i file dei componenti richiesti.

<!-- docs-navigation -->

---

[Network](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/it-IT/index.md)

[en-US](../../en-US/Reference/diagnostics.md) · [de-DE](../../de-DE/Reference/diagnostics.md) · [es-ES](../../es-ES/Reference/diagnostics.md) · [fr-FR](../../fr-FR/Reference/diagnostics.md) · [it-IT](diagnostics.md) · [ja-JP](../../ja-JP/Reference/diagnostics.md) · [ko-KR](../../ko-KR/Reference/diagnostics.md) · [pt-BR](../../pt-BR/Reference/diagnostics.md) · [ru-RU](../../ru-RU/Reference/diagnostics.md) · [zh-CN](../../zh-CN/Reference/diagnostics.md) · [zh-TW](../../zh-TW/Reference/diagnostics.md)
