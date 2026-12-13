# Network

Установите фронтенд-пакеты для используемых вами API и выбранные нативные бэкенды. `vs-boost` предоставляет `network`, а также включённые в него сервисы HTTP-сервера и WebSocket; `vs-curl` предоставляет `http-client`. Установка одного лишь фронтенда не предоставляет транспорт. Отсутствующие или несовместимые сервисы сообщают об ошибке.

<a id="backend-selection"></a>

В скриптах вызов `VS::Network::create_context_with_backend("boost", false)` явно выбирает исполнитель. Параметры HTTP-клиента/сервера, SSE и WebSocket используют `set_backend` для переопределения значения по умолчанию из окружения. Пустой запрос наследует `services.<service>.backend`; если он отсутствует, `auto` пробует включённых провайдеров в порядке идентификаторов бэкендов. Явное значение `auto` переопределяет настроенное значение по умолчанию; `none` или явно пустое значение конфигурации отключает сервис. Отсутствие обязательных сервисов завершается явной ошибкой; сбои времени выполнения не повторяют операции на другом бэкенде. `boost` и `curl` — это идентификаторы провайдеров, а не фиксированные значения по умолчанию. Потребители на C++ передают типизированные экземпляры сервисов; эти токены выбора в скриптах не заменяют контракт сопоставления экземпляров в параметрах C++.

`vs-network` · `VeroScript::Network`

- [Завершение операций и время жизни программы](Reference/completion.md)
- [Диагностика и локализация](Reference/diagnostics.md)
- [Файлы и атомарный вывод](Reference/files.md)
- [Справочник Network](Reference/README.md)
- [Ограниченные байтовые потоки](Reference/streaming.md)
- [Конфигурация TLS](Reference/tls.md)

[Boost](../../../../../Backend/VeroScriptBoost/Resources/Docs/User/ru-RU/index.md) · [Curl](../../../../../Backend/VeroScriptCurl/Resources/Docs/User/ru-RU/index.md) · [P2P](../../../../../VeroScriptP2P/Resources/Docs/User/ru-RU/index.md) · [DataChannel](../../../../../Backend/VeroScriptDataChannel/Resources/Docs/User/ru-RU/index.md)

## Разрешение бэкенда `"auto"` в скриптах (0.6.1)

Когда вызовы HTTP-клиента/сервера, SSE или WebSocket в скриптах запрашивают `set_backend("auto")`, фактический идентификатор дескриптора разрешённого провайдера записывается в копию параметров конкретного вызова до нативного конструирования (`NET-01`), что предотвращает ошибки несовпадения буквального идентификатора `"auto"`, сохраняя при этом явное сопоставление идентификаторов бэкендов и семантику отключения `"none"`.

<!-- docs-navigation -->

---

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
