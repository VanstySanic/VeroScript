# Diagnostica e localizzazione

Usa `FError::Code`/`Id()` e `error.message_id()` negli script per la logica del programma; il testo grezzo del messaggio non è un protocollo stabile. La diagnostica localizzata è fornita in `Resources/Localization/<locale>/json.json`. Le categorie, la presentazione dei percorsi e gli errori di binding sono tradotti; i dettagli del backend e dei convertitori utente restano nella loro forma originale.

`FScriptError.MessageId` e `MessageArgs` possono essere renderizzati dal servizio diagnostico dell'host. I normali errori JSON accettano due argomenti: il dettaglio grezzo e il JSON Pointer dell'istanza (vuoto alla radice). `json.mapping.declaration` accetta un solo argomento di dettaglio. Cataloghi o lingue mancanti ricadono sull'inglese autorevole senza modificare categoria o percorso. Il fallimento nell'allocare i metadati di visualizzazione preserva l'errore originale.

L'errore non bloccante `VS::Json::error` espone `message_id`, `message` e `instance_pointer` con le stesse regole sugli argomenti. L'SDK C++ indipendente non collega Core né gestisce uno stato linguistico globale. Monta la directory installata `share/VeroScriptJson/Resources/Localization` nel resolver delle risorse dell'host; preserva `json.json` quando la combini con i cataloghi di altri moduli.

<!-- docs-navigation -->

---

[JSON](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/it-IT/index.md)

[en-US](../../en-US/Reference/diagnostics.md) · [de-DE](../../de-DE/Reference/diagnostics.md) · [es-ES](../../es-ES/Reference/diagnostics.md) · [fr-FR](../../fr-FR/Reference/diagnostics.md) · [it-IT](diagnostics.md) · [ja-JP](../../ja-JP/Reference/diagnostics.md) · [ko-KR](../../ko-KR/Reference/diagnostics.md) · [pt-BR](../../pt-BR/Reference/diagnostics.md) · [ru-RU](../../ru-RU/Reference/diagnostics.md) · [zh-CN](../../zh-CN/Reference/diagnostics.md) · [zh-TW](../../zh-TW/Reference/diagnostics.md)
