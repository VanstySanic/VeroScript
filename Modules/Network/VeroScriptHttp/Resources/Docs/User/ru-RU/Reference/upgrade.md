# Переход с HTTP на WebSocket

Http и WebSocket зависят только от Network; необязательный мост использует непрозрачный источник и уникальную аренду передачи (transfer lease) без зависимости от Http для автономного WebSocket. `exchange.PrepareUpgrade` возвращает владеемый `FUpgradeSource`, удерживающий обмен, с неизменяемыми метаданными заголовка, протокола, бэкенда, контракта и поколения; он не выполняет передачу и не отправляет `101`. `AcceptUpgrade(context,source,options)` возвращает обычную операцию соединения. Контекст и бэкенд должны совпадать, передача выполняется строго один раз, и единый срок выполнения отправки охватывает проверки, очередь и рукопожатие. Подготовка не продлевает таймаут HTTP-ответа.

Требуется HTTP/1.1 без тела запроса, без `Transfer-Encoding` и ненулевого `Content-Length`, а также разделяемый исходный обмен. Перед передачей проверяются параметры, контекст/контракт, заголовки `≤64 КиБ`, `GET`/HTTP1.1/`Host`/`Upgrade`/`Connection`/версия `13`/16-байтный ключ/подпротоколы. Потоковые тела запросов должны быть уже завершены. Обмены с отправленным ответом, в процессе отправки, устаревшие или закрытые возвращают ошибку. Сбой предварительных проверок или отмена до передачи оставляют источник пригодным для обычного HTTP-ответа. Сбой после передачи закрывает транспорт и не может восстановить HTTP или отправить второй ответ. Отмена может конкурировать с передачей и `101`; проверяйте `IsConsumed()`/`consumed()`, а не только ошибку.

Передача сериализуется на том же исполнителе, переиспользует существующий слот соединения и предварительно прочитанные байты кадров, а также переносит HTTPS TLS без повторного подключения. Источники, аренды, рукопожатия и результаты удерживают код и ресурсы; освобождение старого обмена или источника не может закрыть новое соединение. `Http.Close`/`Shutdown` больше не владеют переданными соединениями, но `context.Shutdown` по-прежнему закрывает оба. Память рукопожатия, предварительного чтения и результата продолжает учитываться в квотах. Ошибка `Allocation` может закрыть контекст; всё равно вызывайте `Shutdown` и уничтожайте его обычным образом. В скриптах `prepare_upgrade` и `VS::WebSocket::accept_upgrade` требуют видимости `network`/`http`/`websocket`; `source.protocol`/`backend`/`request_head` неизменяемы, а в режиме `HostDriven` необходимо продолжать опрос.

## Примеры

```VeroScript
VS::Http::exchange exchange = incoming.exchange();
VS::Network::upgrade_source source = exchange.prepare_upgrade();
VS::WebSocket::options options = VS::WebSocket::make_options();
options.set_timeout(10000);
VS::WebSocket::operation accepting = VS::WebSocket::accept_upgrade(source, options);
```

<!-- docs-navigation -->

---

[Http](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/ru-RU/index.md)

[en-US](../../en-US/Reference/upgrade.md) · [de-DE](../../de-DE/Reference/upgrade.md) · [es-ES](../../es-ES/Reference/upgrade.md) · [fr-FR](../../fr-FR/Reference/upgrade.md) · [it-IT](../../it-IT/Reference/upgrade.md) · [ja-JP](../../ja-JP/Reference/upgrade.md) · [ko-KR](../../ko-KR/Reference/upgrade.md) · [pt-BR](../../pt-BR/Reference/upgrade.md) · [ru-RU](upgrade.md) · [zh-CN](../../zh-CN/Reference/upgrade.md) · [zh-TW](../../zh-TW/Reference/upgrade.md)
