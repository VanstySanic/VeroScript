# Adaptadores JSON

Instala VeroScriptWebSocket COMPONENTS Json y enlaza VeroScript::WebSocketJson, incluyendo VeroScriptWebSocketJson.h. WebSocket base permanece independiente de Json.

TryMakeJsonMessage produce un mensaje de texto completo y conserva la salida en caso de fallo. TryParseJsonMessage solo acepta texto completo: binario devuelve Type y los fragmentos de bytes devuelven State. En modo de fragmentos, ensambla bFirst/bFinal o usa un lector JSON incremental; nunca analices únicamente el fragmento final. El fallo conserva la salida JSON y el mensaje original. Los números exactos, Unicode, la política de claves duplicadas, los límites y las comprobaciones de trabajo siguen las reglas de Json.

## Ejemplos

```cmake
find_package(VeroScriptWebSocket 0.7.1 EXACT REQUIRED COMPONENTS Json)
target_link_libraries(my_app PRIVATE VeroScript::WebSocketJson)
```

<!-- docs-navigation -->

---

[WebSocket](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/es-ES/index.md)

[en-US](../../en-US/Reference/json-adapters.md) · [de-DE](../../de-DE/Reference/json-adapters.md) · [es-ES](json-adapters.md) · [fr-FR](../../fr-FR/Reference/json-adapters.md) · [it-IT](../../it-IT/Reference/json-adapters.md) · [ja-JP](../../ja-JP/Reference/json-adapters.md) · [ko-KR](../../ko-KR/Reference/json-adapters.md) · [pt-BR](../../pt-BR/Reference/json-adapters.md) · [ru-RU](../../ru-RU/Reference/json-adapters.md) · [zh-CN](../../zh-CN/Reference/json-adapters.md) · [zh-TW](../../zh-TW/Reference/json-adapters.md)
