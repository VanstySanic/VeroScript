# Политика HTTP-клиента

`FClient(Context, Service, FClientOptions)` фиксирует политику пула и cookies; cookies и автоматические повторы по умолчанию отключены. `MaxConnections=0` использует предел контекста; применяются ограничения на хост, число и время жизни простаивающих соединений, а также `MaxPendingRequests`. Ожидающие запросы включают очереди соединений и ожидания повторов и учитываются в исходном сроке выполнения; превышение возвращает `QueueFull`. Наследование переменных окружения прокси отключено, если не задано `bInheritProxyEnvironment=true`, причём непустой `Proxy` запроса имеет приоритет. Окружение процесса не изменяется.

`Send` буферизует полный ответ: `MaxBodyBytes` должен укладываться и в бюджет буфера контекста, и в платформенный `Network::FBytes::max_size()`; иначе отправка завершается ошибкой `InvalidArgument`. `SendStream` сохраняет 64-битный общий лимит тела и отдельно ограничивает память в очереди через `BufferBytes`.

Cookies изолированы для каждого клиента. `MaxCookieBytes` резервирует консервативную квоту записей в контексте; её превышение сообщает `Limit` и очищает хранилище — это не предел физической кучи бэкенда. `Cookies()`/`ClearCookies()`/`ImportCookies` используют записи формата Netscape, валидируют импорт и возвращают снимок или счётчик. Сохранение на диск выполняется явно, файл cookies в `cwd` не используется. Неустранимая ошибка выделения памяти в бэкенде при импорте не обязана откатывать уже применённые обновления.

Повторы начинаются с одной попытки, максимум — 32. Для дополнительных попыток требуется `bAllowReplay`; для небезопасных методов дополнительно требуется `bAllowUnsafeMethods`. Одноразовые загрузки не допускают повтора. Нативный `UploadFactory` предоставляет свежий источник и длину для каждой попытки или перемотки при перенаправлении немедленно на исполнителе ввода-вывода, без скриптов и блокирующей работы. Нулевые, использованные, выбрасывающие исключения или несогласованные источники перемотки завершаются ошибкой. Условия повтора по статусу и транспорту, экспоненциальная ограниченная задержка и `Retry-After` разделяют один срок выполнения отправки; закрытие или отмена удаляют таймеры. `Resolve`/`Connect`/`Read`/`Write`/`TimedOut`/`Allocation` отражают сбои curl, остальные протокольные ошибки отображаются в `Protocol`; `SystemCode` сохраняет код curl, а исходные ошибки источника сохраняются. Потоковый ответ может повторяться только до публикации заголовков или тела.

`Attempts` ответа и необязательный `FAttemptHistory` хранят неизменяемые попытки, ошибку и флаги `bFinal`/`bTruncated`; `bFinal` не означает, что все нативные ресурсы уже освобождены. Не используйте один объект истории конкурентно. Повторное использование после `bFinal` начинает новую запись, не изменяя старые снимки. История, результаты и снимки удерживают владельцев и квоту; неполная диагностика устанавливает `bTruncated`, не меняя ошибку операции.

Лимиты накапливаются по всем повторам и перенаправлениям: `MaxTotalBodyBytes` — декодированное доставленное тело включая перенаправления; `MaxTotalHeaderBytes` — заголовки; `MaxTotalUploadBytes` — исходная полезная нагрузка без обрамления multipart. Буферизованный и multipart-ввод консервативно списывается до каждой отправки или повтора; потоковый ввод — при принятии. `MaxBodyBytes` и `MaxUploadBytes` также применяются. Зарезервированная квота загрузки не является сетевой статистикой. `set_redirect_limit(0)` отключает следование перенаправлениям. В скриптах эти политики доступны через `make_client_options`/`make_retry_options`, `create_client_with_options`, `request.set_retry_options` и сеттеры `total_*_limit`; методы cookies возвращают типизированные операции, а `make_attempt_history`/`set_attempt_history`/`snapshot` предоставляют диагностику.

## Примеры

```VeroScript
VS::Http::client_options options = VS::Http::make_client_options();
options.set_cookies(true);
options.set_max_cookie_bytes(8192);
VS::Http::client client = VS::Http::create_client_with_options(context, options);

VS::Http::retry_options retry = VS::Http::make_retry_options();
retry.set_max_attempts(3);
retry.set_allow_replay(true);
retry.set_delay_ms(100);
request.set_retry_options(retry);
```

## Значения по умолчанию

| API | Значение |
| --- | --- |
| `MaxConnectionsPerHost / MaxIdleConnections / MaxPendingRequests` | `8 / 64 / 128` |
| `MaxConnectionIdleTime / MaxCookieBytes` | `120 s / 1 MiB` |
| `FRetryOptions::Delay / MaxDelay` | `100 ms / 30000 ms` |
| `bHonorRetryAfter / bRetryTransportErrors` | `true / true` |
| `Statuses` | `408, 429, 500, 502, 503, 504` |

<!-- docs-navigation -->

---

[Http](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/ru-RU/index.md)

[en-US](../../en-US/Reference/client-policy.md) · [de-DE](../../de-DE/Reference/client-policy.md) · [es-ES](../../es-ES/Reference/client-policy.md) · [fr-FR](../../fr-FR/Reference/client-policy.md) · [it-IT](../../it-IT/Reference/client-policy.md) · [ja-JP](../../ja-JP/Reference/client-policy.md) · [ko-KR](../../ko-KR/Reference/client-policy.md) · [pt-BR](../../pt-BR/Reference/client-policy.md) · [ru-RU](client-policy.md) · [zh-CN](../../zh-CN/Reference/client-policy.md) · [zh-TW](../../zh-TW/Reference/client-policy.md)
