# Адаптеры JSON

Установите `VeroScriptWebSocket` с `COMPONENTS Json` и скомпонуйте `VeroScript::WebSocketJson`, подключив `VeroScriptWebSocketJson.h`. Базовый модуль WebSocket остаётся независимым от Json.

`TryMakeJsonMessage` создаёт завершённое текстовое сообщение и сохраняет выходное значение при сбое. `TryParseJsonMessage` принимает только завершённый текст: бинарные данные возвращают `Type`, байтовые фрагменты — `State`. В режиме фрагментов соберите `bFirst`/`bFinal` или используйте инкрементальный читатель JSON; никогда не разбирайте только последний фрагмент. При сбое выходное значение JSON и исходное сообщение сохраняются. Точные числа, Unicode, политика дублирующихся ключей, лимиты и проверки объёма работы следуют правилам Json.

## Примеры

```cmake
find_package(VeroScriptWebSocket 0.8.1 EXACT REQUIRED COMPONENTS Json)
target_link_libraries(my_app PRIVATE VeroScript::WebSocketJson)
```

<!-- docs-navigation -->

---

[WebSocket](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/ru-RU/index.md)

[en-US](../../en-US/Reference/json-adapters.md) · [de-DE](../../de-DE/Reference/json-adapters.md) · [es-ES](../../es-ES/Reference/json-adapters.md) · [fr-FR](../../fr-FR/Reference/json-adapters.md) · [it-IT](../../it-IT/Reference/json-adapters.md) · [ja-JP](../../ja-JP/Reference/json-adapters.md) · [ko-KR](../../ko-KR/Reference/json-adapters.md) · [pt-BR](../../pt-BR/Reference/json-adapters.md) · [ru-RU](json-adapters.md) · [zh-CN](../../zh-CN/Reference/json-adapters.md) · [zh-TW](../../zh-TW/Reference/json-adapters.md)
