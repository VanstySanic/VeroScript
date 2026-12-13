# Ограниченное переподключение WebSocket

`ConnectWithRetry` создаёт один явный ограниченный раунд подключения, возвращая тот же обычный тип соединения, что и `Connect`. Он не заменяет старый дескриптор и не отправляет/повторяет прикладные данные автоматически. При необходимости вызовите его снова после закрытия старого соединения. По умолчанию `MaxAttempts=1`, максимум 32 включая первое рукопожатие. `Delay≥0`, `MaxDelay≥Delay`, по умолчанию используется экспоненциальная задержка (backoff). Положительное значение `MaxElapsed` ограничивает отправку, очередь, прокси, TLS, рукопожатие и задержки; временные настройки не превышают одного года. Таймаут отдельной попытки `options.Operation.Timeout` обрезается по оставшемуся времени раунда и никогда не сбрасывает его; таймаут наблюдателя `Wait` не влияет на него.

Ошибки `Resolve`/`Connect`/`Read`/`Write`/`Closed`/`TimedOut` допускают повтор; `Protocol` — только если `bRetryProtocolErrors=true`. `InvalidArgument`/`Unsupported`/`QueueFull`/`Limit`/`Allocation`/`Cancelled` не повторяются. Асинхронные таймеры требуют продолжающегося вызова `PollIo` в режиме `HostDriven`, но не диспетчеризации завершений скриптов. Один раунд резервирует один слот общей операции и не более одного слота текущей попытки плюс фактические соединения. Отмена останавливает текущую/ожидающую и будущие попытки, но не может гарантировать, что удалённая сторона не получила запрос. Физическая очистка следует за `Shutdown`. Идентификаторы поколений и попыток отклоняют запоздавшие завершения предыдущих раундов. Приложения самостоятельно отвечают за подтверждения, упорядочивание и дедупликацию.

`TrySnapshot` возвращает владеемую копию значения, `Snapshot` — разделяемую неизменяемую копию, учитываемую в квотах, пока она удерживается. Поля: `Generation`/`Attempts`/`bFinal`/`Error`; каждая попытка содержит `Number`/`bComplete`/`bConnected`/`Error`. Стабильные и системные коды сохраняются при усечении диагностики, текст ограничен 4 КиБ по границе UTF-8 с флагом `bMessageTruncated`. Сбои до допуска могут не иметь истории: сначала проверяйте `Operation.Error`. Снимки неизменяемы, могут копироваться после закрытия контекста в рамках квот, не запускают ввод-вывод и не удерживают заимствованные сервисы ВМ.

В скриптах `make_reconnect_policy`/`set_limits`/`set_backoff`/`set_retry_protocol_errors` и `connect_with_retry(context,url,options,policy)` используют копии значений. `task.operation`/`snapshot` предоставляет `generation`/`is_final`/`size`/`at`/`error_code`/`system_code`/`error`/`message_truncated`; попытка добавляет `number`/`complete`/`connected`. Попытка удерживает свой снимок даже после освобождения отчёта. Пример `reconnect.vs` явно выполняет одну отправку по полученному соединению и демонстрирует прокси, необязательный CA и владение отчётом.

## Примеры

```cpp
WebSocket::FReconnectPolicy policy;
policy.MaxAttempts = 3;
policy.Delay = std::chrono::milliseconds(100);
policy.MaxDelay = std::chrono::seconds(2);
policy.MaxElapsed = std::chrono::seconds(15);
auto task = WebSocket::ConnectWithRetry(context, url, policy, options);
auto operation = task.Operation();
```

```VeroScript
VS::WebSocket::reconnect_policy policy=VS::WebSocket::make_reconnect_policy();
policy.set_limits(3,15000);
policy.set_backoff(100,2000,true);
VS::WebSocket::reconnect_task task=VS::WebSocket::connect_with_retry(context,url,options,policy);
VS::WebSocket::operation opening=task.operation();
```

<!-- docs-navigation -->

---

[WebSocket](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/ru-RU/index.md)

[en-US](../../en-US/Reference/websocket-reconnect.md) · [de-DE](../../de-DE/Reference/websocket-reconnect.md) · [es-ES](../../es-ES/Reference/websocket-reconnect.md) · [fr-FR](../../fr-FR/Reference/websocket-reconnect.md) · [it-IT](../../it-IT/Reference/websocket-reconnect.md) · [ja-JP](../../ja-JP/Reference/websocket-reconnect.md) · [ko-KR](../../ko-KR/Reference/websocket-reconnect.md) · [pt-BR](../../pt-BR/Reference/websocket-reconnect.md) · [ru-RU](websocket-reconnect.md) · [zh-CN](../../zh-CN/Reference/websocket-reconnect.md) · [zh-TW](../../zh-TW/Reference/websocket-reconnect.md)
