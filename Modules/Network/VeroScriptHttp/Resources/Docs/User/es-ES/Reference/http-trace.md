# Cadenas de respuestas y estadísticas HTTP

FAttemptDetails es inmutable. Una respuesta exitosa comparte los detalles de su intento final; FAttemptHistory también expone cabeceras completadas tras fallo de transporte, cancelación, tiempo de espera agotado o cierre. Las instantáneas conservan datos y código más allá del cierre del contexto; las copias comparten detalles, pero el nuevo almacenamiento de historial y cadenas sigue computando cuota.

Responses registra cabeceras completas informativas, de redirección y finales por orden de llegada, excluyendo cabeceras parciales y cabeceras CONNECT de proxy. Status/Url/Method describen la respuesta real; Locations conserva duplicados, valores vacíos y orden. bRedirectFollowed indica que el backend realmente siguió la redirección y RedirectUrl el destino resuelto; RedirectMethod solo se conoce cuando una siguiente cabecera completa lo demuestra; en caso contrario queda vacío. Las redirecciones están desactivadas por defecto. 301/302 pueden cambiar POST a GET, 303 a GET excepto HEAD, y 307/308 conservan método y cuerpo. Los flujos necesitan fábricas de repetición; todos los saltos comparten el plazo y los límites acumulados. Un seguimiento fallido es un fallo de transporte visible en el historial, no un éxito fabricado.

Las cabeceras de petición personalizadas siguen las reglas fijadas de reenvío de curl, incluidas las cabeceras ordinarias entre destinos; Authorization/Cookie/Host usan los valores predeterminados especiales de curl. Esta API de trazado no controla el reenvío. La cabecera temprana de SendStream tiene detalles independientes con Statistics.bFinal=false; nunca cambia conforme llegan detalles posteriores del cuerpo o finales.

Las estadísticas opcionales nativas uint64 del backend se asignan en script a int64, con -1 si no están disponibles; el desbordamiento falla, mientras que cero sigue siendo válido. Los tiempos están en microsegundos: TotalTimeUs corresponde solo a este intento, QueueTimeUs es la espera en curl tras la admisión del módulo, NameLookup/Connect/AppConnect/PreTransfer/StartTransfer son hitos acumulados y RedirectTimeUs suma las redirecciones antes de la transferencia final. AppConnect en conexiones reutilizadas o sin TLS puede ser cero. Los hitos con redirección no pueden tratarse como etapas de conexión aisladas. NewConnections/FollowedRedirects cuentan eventos reales.

LastTransferDownloadedBytes/UploadedBytes representan la carga útil final de curl, sin cabeceras, con la descarga antes de la decodificación de contenido. ReceivedHeaderBytes incluye todas las líneas de cabecera entregadas, respuestas informativas y tráilers, excluyendo CONNECT suprimidos. AcceptedBodyBytes incluye el cuerpo de redirección entregado, no repeticiones pausadas duplicadas. En cada intento, DownloadedBytes es el cuerpo aceptado y UploadedBytes la carga útil final del backend; los límites de carga prepagados no son mediciones de tráfico. No se informa de retransmisiones TCP, entramado TLS, búfer completo del backend ni total físico en red. En script, response/attempt.details expone response_count/response/statistics, head expone status/url/method/location_count/location/redirect_followed/redirect_url/redirect_method, estadísticas en snake_case e is_final. Las respuestas construidas manualmente no tienen detalles de cliente.

## Ejemplos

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

[Http](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/es-ES/index.md)

[en-US](../../en-US/Reference/http-trace.md) · [de-DE](../../de-DE/Reference/http-trace.md) · [es-ES](http-trace.md) · [fr-FR](../../fr-FR/Reference/http-trace.md) · [it-IT](../../it-IT/Reference/http-trace.md) · [ja-JP](../../ja-JP/Reference/http-trace.md) · [ko-KR](../../ko-KR/Reference/http-trace.md) · [pt-BR](../../pt-BR/Reference/http-trace.md) · [ru-RU](../../ru-RU/Reference/http-trace.md) · [zh-CN](../../zh-CN/Reference/http-trace.md) · [zh-TW](../../zh-TW/Reference/http-trace.md)
