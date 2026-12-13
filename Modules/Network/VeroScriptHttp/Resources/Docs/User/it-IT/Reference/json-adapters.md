# Adattatori JSON

La composizione C++ opzionale richiede `VeroScriptHttp COMPONENTS Json` e `VeroScript::HttpJson`; includi `VeroScriptHttpJson.h`. Gli SDK di base HTTP, Network e WebSocket non richiedono Json, e questi helper non sono metodi script aggiuntivi.

`TrySetJsonBody` codifica completamente il contenuto prima di sostituire atomicamente corpo e `Content-Type`; in caso di successo rimuove eventuali upload, factory, multipart o framing precedenti, mentre in caso di errore preserva la richiesta. `TryParseJsonBody` richiede una risposta bufferizzata completa, per impostazione predefinita `application/json` o `+json` (con maiuscole/minuscole e parametri consentiti), indipendentemente dallo stato HTTP. `FJsonBodyError.Http` identifica i vincoli di corpo o media type, `.Json` identifica l'errore JSON. In caso di errore vengono preservati output, stato, intestazione e corpo; un'intestazione anticipata di flusso non è un corpo bufferizzato. `TryParseJsonEvent` esegue il parsing solo dei dati SSE, lasciando tipo e ID nell'evento. L'esattezza JSON, Unicode, le policy sui duplicati, i limiti e i controlli del lavoro rimangono attivi.

## Esempi

```cmake
find_package(VeroScriptHttp 0.7.1 EXACT REQUIRED COMPONENTS Json)
target_link_libraries(my_app PRIVATE VeroScript::HttpJson)
```

<!-- docs-navigation -->

---

[Http](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/it-IT/index.md)

[en-US](../../en-US/Reference/json-adapters.md) · [de-DE](../../de-DE/Reference/json-adapters.md) · [es-ES](../../es-ES/Reference/json-adapters.md) · [fr-FR](../../fr-FR/Reference/json-adapters.md) · [it-IT](json-adapters.md) · [ja-JP](../../ja-JP/Reference/json-adapters.md) · [ko-KR](../../ko-KR/Reference/json-adapters.md) · [pt-BR](../../pt-BR/Reference/json-adapters.md) · [ru-RU](../../ru-RU/Reference/json-adapters.md) · [zh-CN](../../zh-CN/Reference/json-adapters.md) · [zh-TW](../../zh-TW/Reference/json-adapters.md)
