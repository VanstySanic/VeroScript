# Цепочки HTTP-ответов и статистика

`FAttemptDetails` неизменяем. Успешный ответ разделяет детали своей финальной попытки; `FAttemptHistory` также предоставляет завершённые заголовки после транспортного сбоя, отмены, таймаута или закрытия. Снимки удерживают данные и код после закрытия контекста; копии разделяют детали, но новое хранилище истории и цепочки продолжает учитываться в квотах.

`Responses` записывает завершённые информационные, перенаправляющие и финальные заголовки в порядке поступления, исключая неполные заголовки и заголовки прокси CONNECT. `Status`/`Url`/`Method` описывают фактический ответ; `Locations` сохраняет дубликаты, пустые значения и порядок. `bRedirectFollowed` указывает, что бэкенд действительно перешёл по перенаправлению, `RedirectUrl` — разрешённый целевой адрес; `RedirectMethod` становится известен только после поступления следующего полного заголовка, иначе пуст. Перенаправления по умолчанию отключены. Статусы `301`/`302` могут менять `POST` на `GET`, `303` — на `GET` кроме `HEAD`, а `307`/`308` сохраняют метод и тело. Потокам требуются фабрики воспроизведения; все переходы разделяют срок выполнения и совокупные лимиты. Неудачный переход — это транспортный сбой, видимый в истории, а не фиктивный успех.

Пользовательские заголовки запроса следуют зафиксированным правилам пересылки curl, включая обычные заголовки между разными адресами; `Authorization`/`Cookie`/`Host` используют особые значения по умолчанию curl. Этот API трассировки не управляет пересылкой. Ранний заголовок `SendStream` имеет независимые детали с `Statistics.bFinal=false`; он никогда не изменяется по мере поступления тела и финальных деталей.

Необязательная нативная статистика бэкенда типа `uint64` отображается в `int64` скрипта, где `-1` означает недоступность; переполнение вызывает ошибку, ноль остаётся допустимым значением. Время измеряется в микросекундах: `TotalTimeUs` относится только к этой попытке, `QueueTimeUs` — ожидание в curl после допуска модулем, `NameLookup`/`Connect`/`AppConnect`/`PreTransfer`/`StartTransfer` — накопительные вехи, `RedirectTimeUs` суммирует перенаправления перед финальной передачей. Для переиспользованных или не-TLS соединений `AppConnect` может быть равен нулю. Вехи при перенаправлениях нельзя рассматривать как изолированные этапы одного соединения. `NewConnections`/`FollowedRedirects` подсчитывают фактические события.

`LastTransferDownloadedBytes`/`UploadedBytes` отражают финальную полезную нагрузку curl без заголовков, для загрузки — до декодирования содержимого. `ReceivedHeaderBytes` включает все доставленные строки заголовков, информационные ответы и трейлеры, исключая подавленный CONNECT. `AcceptedBodyBytes` включает доставленное тело перенаправления, но не дублирующееся воспроизведение после паузы. `DownloadedBytes` попытки — это принятое тело, а `UploadedBytes` — финальная полезная нагрузка бэкенда; предоплаченные лимиты загрузки не являются измерениями трафика. Повторные передачи TCP, обрамление TLS, полные буферы бэкенда и физический объём по сети не сообщаются. В скриптах `response`/`attempt.details` предоставляет `response_count`/`response`/`statistics`, заголовок — `status`/`url`/`method`/`location_count`/`location`/`redirect_followed`/`redirect_url`/`redirect_method`, статистику в `snake_case` и `is_final`. Вручную созданные ответы не имеют клиентских деталей.

## Примеры

```cpp
request.follow_redirects(true);
request.set_redirect_limit(4);
VS::Http::transfer_details details = response.details();
VS::Http::response_head first = details.response(0);
VS::Http::transfer_statistics stats = details.statistics();
print(first.url());
print(to_string(stats.total_time_us()));
```

<!-- docs-navigation -->

---

[Http](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/ru-RU/index.md)

[en-US](../../en-US/Reference/http-trace.md) · [de-DE](../../de-DE/Reference/http-trace.md) · [es-ES](../../es-ES/Reference/http-trace.md) · [fr-FR](../../fr-FR/Reference/http-trace.md) · [it-IT](../../it-IT/Reference/http-trace.md) · [ja-JP](../../ja-JP/Reference/http-trace.md) · [ko-KR](../../ko-KR/Reference/http-trace.md) · [pt-BR](../../pt-BR/Reference/http-trace.md) · [ru-RU](http-trace.md) · [zh-CN](../../zh-CN/Reference/http-trace.md) · [zh-TW](../../zh-TW/Reference/http-trace.md)
