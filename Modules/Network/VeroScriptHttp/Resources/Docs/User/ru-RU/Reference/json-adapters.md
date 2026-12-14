# Адаптеры JSON

Необязательная композиция на C++ требует `VeroScriptHttp` с `COMPONENTS Json` и `VeroScript::HttpJson`; подключите `VeroScriptHttpJson.h`. Базовые SDK HTTP/Network/WebSocket не требуют Json, и эти вспомогательные функции не добавляют новых методов в скрипты.

`TrySetJsonBody` полностью кодирует данные перед атомарной заменой тела и `Content-Type`; при успехе удаляются старые `upload`/`factory`/`multipart`/обрамление, при сбое запрос сохраняется неизменным. `TryParseJsonBody` требует завершённый буферизованный ответ, по умолчанию с типом `application/json` или `+json` (допускаются регистр и параметры), независимо от HTTP-статуса. `FJsonBodyError.Http` указывает на ограничения тела или медиатипа, `.Json` — на сбой JSON. При сбое сохраняются выходное значение, статус, заголовок и тело; ранний заголовок потока не является буферизованным телом. `TryParseJsonEvent` разбирает только данные SSE, оставляя тип и ID в событии. Точность JSON, Unicode, политики дубликатов, лимиты и проверки объёма работы остаются активными.

## Примеры

```cmake
find_package(VeroScriptHttp 0.8.1 EXACT REQUIRED COMPONENTS Json)
target_link_libraries(my_app PRIVATE VeroScript::HttpJson)
```

<!-- docs-navigation -->

---

[Http](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/ru-RU/index.md)

[en-US](../../en-US/Reference/json-adapters.md) · [de-DE](../../de-DE/Reference/json-adapters.md) · [es-ES](../../es-ES/Reference/json-adapters.md) · [fr-FR](../../fr-FR/Reference/json-adapters.md) · [it-IT](../../it-IT/Reference/json-adapters.md) · [ja-JP](../../ja-JP/Reference/json-adapters.md) · [ko-KR](../../ko-KR/Reference/json-adapters.md) · [pt-BR](../../pt-BR/Reference/json-adapters.md) · [ru-RU](json-adapters.md) · [zh-CN](../../zh-CN/Reference/json-adapters.md) · [zh-TW](../../zh-TW/Reference/json-adapters.md)
