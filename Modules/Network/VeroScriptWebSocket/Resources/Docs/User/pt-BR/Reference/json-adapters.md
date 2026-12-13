# Adaptadores JSON

Instale VeroScriptWebSocket COMPONENTS Json e vincule VeroScript::WebSocketJson, incluindo VeroScriptWebSocketJson.h. O WebSocket base permanece independente de Json.

TryMakeJsonMessage produz uma mensagem de texto completa e preserva a saída em caso de falha. TryParseJsonMessage aceita apenas texto completo: binário resulta em Type e fragmentos de bytes resultam em State. No modo de fragmentos, monte bFirst/bFinal ou use um leitor JSON incremental; nunca analise apenas o fragmento final. Falha preserva a saída JSON e a mensagem de origem. Números exatos, Unicode, política de chaves duplicadas, limites e verificações de trabalho seguem Json.

## Exemplos

```cmake
find_package(VeroScriptWebSocket 0.7.1 EXACT REQUIRED COMPONENTS Json)
target_link_libraries(my_app PRIVATE VeroScript::WebSocketJson)
```

<!-- docs-navigation -->

---

[WebSocket](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/pt-BR/index.md)

[en-US](../../en-US/Reference/json-adapters.md) · [de-DE](../../de-DE/Reference/json-adapters.md) · [es-ES](../../es-ES/Reference/json-adapters.md) · [fr-FR](../../fr-FR/Reference/json-adapters.md) · [it-IT](../../it-IT/Reference/json-adapters.md) · [ja-JP](../../ja-JP/Reference/json-adapters.md) · [ko-KR](../../ko-KR/Reference/json-adapters.md) · [pt-BR](json-adapters.md) · [ru-RU](../../ru-RU/Reference/json-adapters.md) · [zh-CN](../../zh-CN/Reference/json-adapters.md) · [zh-TW](../../zh-TW/Reference/json-adapters.md)
