# JSON-Adapter

Installieren Sie `VeroScriptWebSocket` mit `COMPONENTS Json` und linken Sie `VeroScript::WebSocketJson`, einschließlich `VeroScriptWebSocketJson.h`. Basis-WebSocket bleibt unabhängig von Json.

`TryMakeJsonMessage` erzeugt eine vollständige Textnachricht und bewahrt die Ausgabe im Fehlerfall. `TryParseJsonMessage` akzeptiert ausschließlich vollständigen Text: Binärdaten ergeben `Type`, Byte-Fragmente ergeben `State`. Setzen Sie im Fragmentmodus `bFirst`/`bFinal` zusammen oder verwenden Sie einen inkrementellen JSON-Reader; parsen Sie niemals nur das letzte Fragment. Ein Fehlschlag bewahrt JSON-Ausgabe und Quellnachricht. Exakte Zahlen, Unicode, Duplikatschlüssel-Richtlinie, Limits und Arbeitsprüfungen folgen Json.

## Beispiele

```cmake
find_package(VeroScriptWebSocket 0.8.1 EXACT REQUIRED COMPONENTS Json)
target_link_libraries(my_app PRIVATE VeroScript::WebSocketJson)
```

<!-- docs-navigation -->

---

[WebSocket](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/de-DE/index.md)

[en-US](../../en-US/Reference/json-adapters.md) · [de-DE](json-adapters.md) · [es-ES](../../es-ES/Reference/json-adapters.md) · [fr-FR](../../fr-FR/Reference/json-adapters.md) · [it-IT](../../it-IT/Reference/json-adapters.md) · [ja-JP](../../ja-JP/Reference/json-adapters.md) · [ko-KR](../../ko-KR/Reference/json-adapters.md) · [pt-BR](../../pt-BR/Reference/json-adapters.md) · [ru-RU](../../ru-RU/Reference/json-adapters.md) · [zh-CN](../../zh-CN/Reference/json-adapters.md) · [zh-TW](../../zh-TW/Reference/json-adapters.md)
