# Файлы и атомарный вывод

`MakeFileUploadFactory(files,readOptions)` создаёт свежий асинхронный источник для каждой попытки или перенаправления без синхронного `stat`/`read` и без перезапуска срока выполнения. Неуказанная длина `Length` читает от `Offset` до конца открытого файла; `Length=0` всё равно открывает файл и проверяет EOF, поэтому отсутствующий файл не будет проигнорирован. Отмена завершает активный источник. Явно разрешайте повторы и воспроизведение. Вызов `set_upload_file` в скриптах очищает предыдущие источники тела и обрамление; `add_field_path`/`add_file_path` в multipart сохраняют бинарные и повторяющиеся поля.

`DownloadFile(context,client,files,request,options)` требует одного и того же контекста и метода `GET` без тела загрузки. Загрузка управляет заголовками `Range`/`If-Range` и полями `PrefixPath`/`PrefixLength`. Она запрашивает кодировку `identity`, использует ограниченные потоки и фиксирует только проверенное содержимое. Применяются все ограничения: на тело и общее тело запроса, а также `MaxBytes` файла. Срок выполнения запроса охватывает очередь, сеть, копирование префикса и фиксацию; независимый срок `File.Operation` игнорируется.

Полная загрузка требует статус `200` без `Content-Range` и проверенную длину/полноту. Докачка (resume) требует `PartialPath`/`Offset`, точную длину префикса, сильный `ETag` или корректный `Last-Modified` в формате `IMF-fixdate`. Ответ `206` должен соответствовать валидатору и диапазону `Content-Range` от смещения до конца представления с согласованным необязательным `Content-Length`. Ответ `200` при докачке завершается ошибкой вместо дописывания полного тела. Ответ `416` фиксирует уже полный префикс только тогда, когда общая длина равна `Offset` и валидатор совпадает; его тело ошибки вычитывается и отбрасывается. Любое другое несоответствие статуса, сжатия или диапазона приводит к ошибке, удаляя временный файл по умолчанию и сохраняя целевой файл и префикс.

`Operation` отражает терминальное состояние; `ResponseHead` остаётся неизменяемым снимком. Успех содержит `Response` и `File`, пустое `Response.Body` и `BodyBytes` для сетевых байтов ответа. Прогресс включает `File`/`ReceivedBytes`/необязательный `RepresentationBytes`/`Resumed`/`AlreadyComplete`. `File.Bytes` включает скопированный префикс, а `ReceivedBytes` — только текущий ответ (включая отброшенное тело `416`). Сетевой EOF не гарантирует фиксацию; проверяйте физическое завершение и фиксацию по правилам файлового API Network. В скриптах `download_options` поддерживает `set_file_options`/`set_buffer_bytes`/`set_resume`/`clear_resume`; файловые параметры задают диапазоны, лимиты, время, ожидаемую длину, префикс и политику фиксации. Методы доступа вызываются явно, а режим `HostDriven` по-прежнему требует опроса.

## Примеры

```VeroScript
VS::Network::file_executor files = VS::Network::create_file_executor(context);
VS::Network::file_read_options input = VS::Network::make_file_read_options("payload.bin", absolute_base);
input.set_range(0, -1);
VS::Http::request request = VS::Http::create_request("POST", url);
request.set_upload_file(files, input);

VS::Http::download_options output = VS::Http::make_download_options("received.bin", absolute_base);
VS::Http::download_operation task = client.download_file(files, get_request, output);
VS::Http::operation operation = task.operation();
```

<!-- docs-navigation -->

---

[Http](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/ru-RU/index.md)

[en-US](../../en-US/Reference/files.md) · [de-DE](../../de-DE/Reference/files.md) · [es-ES](../../es-ES/Reference/files.md) · [fr-FR](../../fr-FR/Reference/files.md) · [it-IT](../../it-IT/Reference/files.md) · [ja-JP](../../ja-JP/Reference/files.md) · [ko-KR](../../ko-KR/Reference/files.md) · [pt-BR](../../pt-BR/Reference/files.md) · [ru-RU](files.md) · [zh-CN](../../zh-CN/Reference/files.md) · [zh-TW](../../zh-TW/Reference/files.md)
