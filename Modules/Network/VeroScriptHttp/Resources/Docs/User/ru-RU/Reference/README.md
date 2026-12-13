# Http — сетевой справочник

Общие правила установки фронтендов и выбора бэкендов приведены в [Network](../../../../../../VeroScriptNetwork/Resources/Docs/User/ru-RU/index.md#backend-selection).

`vs-http` зависит от соответствующего пакета `vs-network`, но не от WebSocket или JSON. Нативный идентификатор регистрации — `http`, пространство имён скриптов — `VS::Http`, цель CMake — `VeroScript::Http`; необязательный компонент `Bindings` предоставляет `VeroScript::HttpBindings` с соответствующей версией Core. Загружайте `network` раньше `http` и объявляйте видимые зависимости. Публичные нативные заголовочные файлы не раскрывают типы curl или Boost.

API предоставляет буферизованные и потоковые клиенты и серверы, маршруты, multipart, SSE и работу с файлами. Точки входа скриптов включают `create_client`, `create_request`, `listen`, `create_response` и типизированный доступ к результатам операций. Строки сохраняют бинарный NUL. Параметры являются копиями значений и фиксируются в момент отправки. Сроки выполнения операций, диспетчеризация завершений в потоке-создателе, учёт удерживаемой памяти и отмена следуют правилам Network. Статус HTTP 4xx/5xx сам по себе не является транспортной ошибкой.

Формы и обычные сеттеры тела заменяют конфликтующие режимы тела. URL-кодированные формы явно используют процент-кодирование форм, включая плюс и пробел; multipart сохраняет повторяющиеся поля и бинарные байты. Буферизованные ответы сервера используют `response_builder` и `exchange.reply_response`; `add_header`/`set_header` сохраняют документированную семантику дублирования и замены. Читатель и кодировщик SSE работают с данными событий без добавления цикла переподключения; для переподключения используйте раздел о клиенте SSE. Необязательная композиция C++ JSON требует `COMPONENTS Json` и не добавляет JSON в базовый пакет.

- [Политика HTTP-клиента](client-policy.md)
- [Завершение операций и время жизни программы](completion.md)
- [Диагностика и локализация](diagnostics.md)
- [Файлы и атомарный вывод](files.md)
- [Цепочки HTTP-ответов и статистика](http-trace.md)
- [Адаптеры JSON](json-adapters.md)
- [Загрузка и разбор multipart](multipart.md)
- [Маршрутизация HTTP](routing.md)
- [Клиент SSE](sse-client.md)
- [Ограниченные байтовые потоки](streaming.md)
- [Конфигурация TLS](tls.md)
- [Переход с HTTP на WebSocket](upgrade.md)

<!-- docs-navigation -->

---

[Http](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/ru-RU/index.md)

[en-US](../../en-US/Reference/README.md) · [de-DE](../../de-DE/Reference/README.md) · [es-ES](../../es-ES/Reference/README.md) · [fr-FR](../../fr-FR/Reference/README.md) · [it-IT](../../it-IT/Reference/README.md) · [ja-JP](../../ja-JP/Reference/README.md) · [ko-KR](../../ko-KR/Reference/README.md) · [pt-BR](../../pt-BR/Reference/README.md) · [ru-RU](README.md) · [zh-CN](../../zh-CN/Reference/README.md) · [zh-TW](../../zh-TW/Reference/README.md)
