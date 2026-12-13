# WebSocket

Общие правила установки фронтендов и выбора бэкендов приведены в [Network](../../../../../VeroScriptNetwork/Resources/Docs/User/ru-RU/index.md#backend-selection).

`vs-websocket` · `VeroScript::WebSocket`

- [Завершение операций и время жизни программы](Reference/completion.md)
- [Диагностика и локализация](Reference/diagnostics.md)
- [Адаптеры JSON](Reference/json-adapters.md)
- [Справочник Network](Reference/README.md)
- [Конфигурация TLS](Reference/tls.md)
- [Сжатие WebSocket](Reference/websocket-compression.md)
- [Прокси CONNECT для WebSocket](Reference/websocket-proxy.md)
- [Ограниченное переподключение WebSocket](Reference/websocket-reconnect.md)
- [Сообщения и управляющие кадры WebSocket](Reference/websocket.md)

[Network](../../../../../VeroScriptNetwork/Resources/Docs/User/ru-RU/index.md)

[Boost](../../../../../Backend/VeroScriptBoost/Resources/Docs/User/ru-RU/index.md) · [Curl](../../../../../Backend/VeroScriptCurl/Resources/Docs/User/ru-RU/index.md)

Начиная с 0.6.1 (`NET-01`), вызовы клиента, обновления соединения (upgrade) и переподключения WebSocket в скриптах, использующие `set_backend("auto")`, разрешают `"auto"` в фактический идентификатор дескриптора выбранного провайдера в копии параметров конкретного вызова, сохраняя при этом явное сопоставление идентификаторов и семантику отключения `"none"`.

<!-- docs-navigation -->

---

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
