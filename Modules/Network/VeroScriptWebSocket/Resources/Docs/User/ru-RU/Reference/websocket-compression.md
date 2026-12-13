# Сжатие WebSocket

`CompressionSupported(service)` сообщает о поддержке в сборке, `bCompression` запрашивает согласование (по умолчанию `false`), а `CompressionInfo()` возвращает фактический неизменяемый результат; удалённая сторона может отклонить сжатие, и тогда обмен обычными сообщениями продолжится. Результат сохраняется после закрытия соединения или контекста. Окна сжатия по умолчанию равны 15 в обоих направлениях, настраиваемый диапазон — `9–15`; флаги `no-context-takeover` по умолчанию `false`, `Level=8` (`0–9`), `MemoryLevel=4` (`1–9`). Префиксы `client`/`server` относятся к направлению протокола, а не к локальной/удалённой стороне. При отсутствии согласования сжатие отключено с нулевыми окнами.

8-битное окно компрессора не поддерживается и никогда не заменяется неявно на 9. Сервер пропускает предложения, требующие его собственного 8-битного вывода, а клиент отклоняет такой выбор. Некорректная локальная конфигурация возвращает `InvalidArgument`. До выделения кодека согласование проверяет имена, грамматику, дубликаты, значения, ограничения предложений и возможности; неизвестные, дублирующиеся, отсутствующие или неподдерживаемые параметры возвращают `Protocol`. Сервер выбирает первое поддерживаемое предложение в порядке поступления, включая списки через запятую, множественные поля и числа в кавычках.

Ограничения полезной нагрузки, сообщений и очередей применяются к прикладным байтам (после распаковки при приёме); крошечный сжатый ввод не может обойти их. Превышение возвращает `Limit`, некорректный DEFLATE или кадр — `Protocol`, чистое закрытие — `Closed`, ошибка нативного чтения — `Read`, простой — `TimedOut`. Первая причина завершения сохраняется после вычитывания полных сообщений из очереди. Каждое согласующее соединение резервирует 1 МиБ квоты контекста до выделения кодека; при отказе в согласовании резерв освобождается, иначе удерживается на протяжении фактического времени жизни кодека. Это консервативный управляемый резерв, а не точный пик потребления процесса.

Если сжатие исключено при сборке, `compression_supported` возвращает `false`, а попытка включить его — `Unsupported`; обычные `ws`/`wss` продолжают работать. Установленный дескриптор зависимости сообщает `websocketCompression`. В скриптах `make_compression_options` предоставляет геттеры и сеттеры `client/server_window_bits`, `level`, `memory_level` и `no_context_takeover`; `options.set_compression_options` делает их снимок. `connection.compression` возвращает результаты `enabled`/`window`/`takeover`. Сжатие не изменяет семантику текстовых, бинарных, пустых, фрагментированных и управляющих кадров.

## Примеры

```VeroScript
VS::WebSocket::compression_options compression = VS::WebSocket::make_compression_options();
compression.set_server_window_bits(12);
compression.set_client_no_context_takeover(true);
VS::WebSocket::options options = VS::WebSocket::make_options();
options.set_compression(true);
options.set_compression_options(compression);
// Query after a successful connection.
VS::WebSocket::compression_info actual = connection.compression();
```

<!-- docs-navigation -->

---

[WebSocket](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/ru-RU/index.md)

[en-US](../../en-US/Reference/websocket-compression.md) · [de-DE](../../de-DE/Reference/websocket-compression.md) · [es-ES](../../es-ES/Reference/websocket-compression.md) · [fr-FR](../../fr-FR/Reference/websocket-compression.md) · [it-IT](../../it-IT/Reference/websocket-compression.md) · [ja-JP](../../ja-JP/Reference/websocket-compression.md) · [ko-KR](../../ko-KR/Reference/websocket-compression.md) · [pt-BR](../../pt-BR/Reference/websocket-compression.md) · [ru-RU](websocket-compression.md) · [zh-CN](../../zh-CN/Reference/websocket-compression.md) · [zh-TW](../../zh-TW/Reference/websocket-compression.md)
