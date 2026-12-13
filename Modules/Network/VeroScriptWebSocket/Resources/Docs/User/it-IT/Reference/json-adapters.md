# Adattatori JSON

Installa `VeroScriptWebSocket COMPONENTS Json` e collega `VeroScript::WebSocketJson`, includendo `VeroScriptWebSocketJson.h`. Il modulo WebSocket di base rimane indipendente da Json.

`TryMakeJsonMessage` produce un messaggio di testo completo e preserva l'output in caso di errore. `TryParseJsonMessage` accetta solo messaggi di testo completi: un messaggio binario produce `Type`, un frammento di byte produce `State`. In modalità frammentata, riassembla `bFirst`/`bFinal` oppure usa un lettore JSON incrementale; non eseguire mai il parsing del solo frammento finale. In caso di errore vengono preservati l'output JSON e il messaggio sorgente. Numeri esatti, Unicode, policy per chiavi duplicate, limiti e controlli del lavoro seguono le regole di Json.

## Esempi

```cmake
find_package(VeroScriptWebSocket 0.7.1 EXACT REQUIRED COMPONENTS Json)
target_link_libraries(my_app PRIVATE VeroScript::WebSocketJson)
```

<!-- docs-navigation -->

---

[WebSocket](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/it-IT/index.md)

[en-US](../../en-US/Reference/json-adapters.md) · [de-DE](../../de-DE/Reference/json-adapters.md) · [es-ES](../../es-ES/Reference/json-adapters.md) · [fr-FR](../../fr-FR/Reference/json-adapters.md) · [it-IT](json-adapters.md) · [ja-JP](../../ja-JP/Reference/json-adapters.md) · [ko-KR](../../ko-KR/Reference/json-adapters.md) · [pt-BR](../../pt-BR/Reference/json-adapters.md) · [ru-RU](../../ru-RU/Reference/json-adapters.md) · [zh-CN](../../zh-CN/Reference/json-adapters.md) · [zh-TW](../../zh-TW/Reference/json-adapters.md)
