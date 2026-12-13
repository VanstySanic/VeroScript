# Http

Общие правила установки фронтендов и выбора бэкендов приведены в [Network](../../../../../VeroScriptNetwork/Resources/Docs/User/ru-RU/index.md#backend-selection).

`vs-http` · `VeroScript::Http`

- [Политика HTTP-клиента](Reference/client-policy.md)
- [Завершение операций и время жизни программы](Reference/completion.md)
- [Диагностика и локализация](Reference/diagnostics.md)
- [Файлы и атомарный вывод](Reference/files.md)
- [Цепочки HTTP-ответов и статистика](Reference/http-trace.md)
- [Адаптеры JSON](Reference/json-adapters.md)
- [Загрузка и разбор multipart](Reference/multipart.md)
- [Справочник Network](Reference/README.md)
- [Маршрутизация HTTP](Reference/routing.md)
- [Клиент SSE](Reference/sse-client.md)
- [Ограниченные байтовые потоки](Reference/streaming.md)
- [Конфигурация TLS](Reference/tls.md)
- [Переход с HTTP на WebSocket](Reference/upgrade.md)

[Network](../../../../../VeroScriptNetwork/Resources/Docs/User/ru-RU/index.md)

[Boost](../../../../../Backend/VeroScriptBoost/Resources/Docs/User/ru-RU/index.md) · [Curl](../../../../../Backend/VeroScriptCurl/Resources/Docs/User/ru-RU/index.md)

Начиная с 0.6.1 (`NET-01`), вызовы HTTP-сервера, HTTP-клиента и SSE в скриптах, использующие `set_backend("auto")`, разрешают `"auto"` в фактический идентификатор дескриптора выбранного провайдера в копии параметров конкретного вызова, сохраняя при этом явное сопоставление идентификаторов и семантику отключения `"none"`.

<!-- docs-navigation -->

---

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
