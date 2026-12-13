# Archivos y salida atómica

MakeFileUploadFactory(files,readOptions) crea una nueva fuente asíncrona por intento o redirección sin llamadas síncronas de stat/lectura ni reinicio del plazo. Un Length sin especificar lee desde Offset hasta el final del archivo abierto; Length=0 igualmente abre y verifica el EOF, de modo que un archivo ausente no puede ignorarse. Cancel finaliza la fuente activa. Autoriza los reintentos y la repetición explícitamente. En script, set_upload_file limpia fuentes de cuerpo o entramados anteriores; en multipart, add_field_path/add_file_path conserva campos binarios y repetidos.

DownloadFile(context,client,files,request,options) requiere el mismo contexto y GET sin cuerpo de carga. La descarga gestiona Range/If-Range y PrefixPath/PrefixLength. Solicita codificación identity, usa flujos acotados y solo confirma contenido verificado. Se aplican los límites de cuerpo/cuerpo total de la petición y MaxBytes del archivo. El plazo de la petición cubre cola, red, copia de prefijo y confirmación; el plazo independiente de File.Operation se ignora.

La descarga completa requiere 200 sin Content-Range y longitud/integridad verificadas. La reanudación requiere PartialPath/Offset, longitud exacta del prefijo y un ETag fuerte o un Last-Modified en formato IMF-fixdate válido. Un 206 debe coincidir con el validador y el desplazamiento de Content-Range hasta el final de la representación, con un Content-Length opcional coherente. Una reanudación con 200 falla en lugar de anexar un cuerpo completo. Un 416 confirma un prefijo ya completo solo cuando la longitud total es igual a Offset y el validador coincide; drena y descarta su cuerpo de error. Otros estados, compresión o discrepancias de rango fallan, eliminando la salida temporal por defecto mientras conservan el destino y el prefijo.

Operation es el estado terminal; ResponseHead sigue siendo una instantánea inmutable. El éxito contiene Response y File, con Response.Body vacío y BodyBytes para los bytes de respuesta de red. El progreso incluye File/ReceivedBytes/RepresentationBytes opcional/Resumed/AlreadyComplete. File.Bytes incluye el prefijo copiado; ReceivedBytes solo la respuesta actual (incluido el cuerpo 416 descartado). El EOF de red no demuestra la confirmación; inspecciona la finalización física y la confirmación desde archivos de Network. En script, download_options admite set_file_options/set_buffer_bytes/set_resume/clear_resume; las opciones de archivo establecen rangos, límites, tiempo, longitud esperada, prefijo y confirmación. Los descriptores de acceso son llamadas explícitas y HostDriven sigue requiriendo sondeo (*polling*).

## Ejemplos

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

[Http](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/es-ES/index.md)

[en-US](../../en-US/Reference/files.md) · [de-DE](../../de-DE/Reference/files.md) · [es-ES](files.md) · [fr-FR](../../fr-FR/Reference/files.md) · [it-IT](../../it-IT/Reference/files.md) · [ja-JP](../../ja-JP/Reference/files.md) · [ko-KR](../../ko-KR/Reference/files.md) · [pt-BR](../../pt-BR/Reference/files.md) · [ru-RU](../../ru-RU/Reference/files.md) · [zh-CN](../../zh-CN/Reference/files.md) · [zh-TW](../../zh-TW/Reference/files.md)
