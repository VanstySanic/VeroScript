# WebSocket — сетевой справочник

Общие правила установки фронтендов и выбора бэкендов приведены в [Network](../../../../../../VeroScriptNetwork/Resources/Docs/User/ru-RU/index.md#backend-selection).

`vs-websocket` фиксирует соответствующий пакет `vs-network`; нативный идентификатор — `websocket`, пространство имён скриптов — `VS::WebSocket`, цель CMake — `VeroScript::WebSocket`, необязательная цель — `VeroScript::WebSocketBindings` с соответствующей версией Core. Загружайте `network` раньше `websocket` и объявляйте зависимости. Автономный WebSocket не требует Http, curl или Json. Необязательная композиция C++ Json использует `COMPONENTS Json`.

`FConnection` поддерживает клиенты и серверы `ws`/`wss`, текстовые и бинарные сообщения, необязательное сжатие, автоматический `Pong` и ограниченные очереди. Нативное чтение продолжается даже без ожидающего вызова приёма из скрипта, поэтому `Ping` и закрытие соединения могут обрабатываться своевременно. Применяются правила контекста для операций, диспетчеризации, сроков выполнения, времени жизни и квот. Вызовы `connect`/`listen` и варианты с TLS/`with_options` в скриптах возвращают специфичные для протокола операции; обращение к результату неверного типа, незавершённой или завершившейся с ошибкой операции приводит к ошибке. Параметры представляют собой снимки значений. Развёртывайте общую библиотеку `BoostRuntime` вместе с нативными провайдерами; все нативные компоненты должны совпадать по версии Core, сборке, платформе и инструментарию.

- [Завершение операций и время жизни программы](completion.md)
- [Диагностика и локализация](diagnostics.md)
- [Адаптеры JSON](json-adapters.md)
- [Конфигурация TLS](tls.md)
- [Сжатие WebSocket](websocket-compression.md)
- [Прокси CONNECT для WebSocket](websocket-proxy.md)
- [Ограниченное переподключение WebSocket](websocket-reconnect.md)
- [Сообщения и управляющие кадры WebSocket](websocket.md)

<!-- docs-navigation -->

---

[WebSocket](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/ru-RU/index.md)

[en-US](../../en-US/Reference/README.md) · [de-DE](../../de-DE/Reference/README.md) · [es-ES](../../es-ES/Reference/README.md) · [fr-FR](../../fr-FR/Reference/README.md) · [it-IT](../../it-IT/Reference/README.md) · [ja-JP](../../ja-JP/Reference/README.md) · [ko-KR](../../ko-KR/Reference/README.md) · [pt-BR](../../pt-BR/Reference/README.md) · [ru-RU](README.md) · [zh-CN](../../zh-CN/Reference/README.md) · [zh-TW](../../zh-TW/Reference/README.md)
