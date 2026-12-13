# Política del cliente HTTP

`FClient(Context, Service, FClientOptions)` congela la política del grupo de conexiones y de cookies; las cookies y los reintentos automáticos están deshabilitados por defecto. MaxConnections=0 usa el límite del contexto; se aplican los límites por host, cantidad/antigüedad de caché inactiva y MaxPendingRequests. Los elementos pendientes incluyen colas de conexión y esperas de reintento, cargados al plazo original; el exceso produce QueueFull. La herencia del entorno de proxy está deshabilitada salvo que bInheritProxyEnvironment=true, y un Proxy no vacío en la petición tiene prioridad. El entorno del proceso no se modifica.

`Send` almacena en búfer la respuesta completa: `MaxBodyBytes` debe ajustarse tanto al presupuesto de búfer del contexto como a `Network::FBytes::max_size()` de la plataforma; de lo contrario, el envío falla con `InvalidArgument`. `SendStream` mantiene un límite total de cuerpo de 64 bits y acota la memoria en cola por separado con `BufferBytes`.

Las cookies están aisladas por cliente. MaxCookieBytes reserva una cuota conservadora de registros en el contexto; superarla informa Limit y limpia el almacén, y no representa un límite físico del montón del backend. Cookies()/ClearCookies()/ImportCookies usan registros Netscape, validan las importaciones y devuelven una instantánea o un recuento. La persistencia es explícita, sin archivo de cookies en el directorio de trabajo actual. Una asignación irrecuperable del backend durante la importación no tiene por qué revertir las actualizaciones ya aplicadas.

El reintento comienza con un intento, hasta un máximo de 32. Más intentos requieren bAllowReplay; los métodos no seguros requieren además bAllowUnsafeMethods. Las cargas de un solo uso no pueden repetirse. UploadFactory nativo proporciona una fuente y longitud nuevas para cada intento o rebobinado por redirección, de forma inmediata en el ejecutor de E/S, sin trabajo de script ni bloqueante. Las fuentes de rebobinado nulas, consumidas, que lanzan excepciones o inconsistentes fallan. Las condiciones de estado/transporte de reintento, el retardo exponencial acotado y Retry-After comparten un único plazo de envío; cerrar o cancelar elimina los temporizadores. Resolve/Connect/Read/Write/TimedOut/Allocation asignan fallos de curl, otros errores de protocolo a Protocol; SystemCode conserva el código de curl y los errores de origen existentes se mantienen. Una respuesta en flujo solo puede reintentarse antes de publicar cabeceras o cuerpo.

Response Attempts y el opcional FAttemptHistory conservan intentos inmutables, error y bFinal/bTruncated; que sea final no implica que todos los recursos nativos se hayan liberado. No uses un mismo historial de forma concurrente. Reutilizarlo después de bFinal inicia un nuevo registro sin alterar instantáneas anteriores. El historial, los resultados y las instantáneas retienen propietarios y cuota; los diagnósticos incompletos establecen bTruncated sin cambiar el error de la operación.

Los límites se acumulan entre reintentos y redirecciones: MaxTotalBodyBytes es el cuerpo decodificado entregado, incluidas las redirecciones; MaxTotalHeaderBytes son las cabeceras; MaxTotalUploadBytes es la carga útil de origen, excluyendo el entramado multipart. La entrada con búfer o multipart se carga de forma conservadora antes de cada envío o repetición; la entrada en flujo, al aceptarse. También se aplican MaxBodyBytes/MaxUploadBytes. La cuota de carga reservada no constituye estadísticas de red. set_redirect_limit(0) deshabilita el seguimiento. En script, make_client_options/make_retry_options, create_client_with_options, request.set_retry_options y los establecedores total_*_limit exponen estas políticas; los métodos de Cookie devuelven operaciones tipadas, y make_attempt_history/set_attempt_history/snapshot exponen diagnósticos.

## Ejemplos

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

## Valores predeterminados

| API | Valor |
| --- | --- |
| `MaxConnectionsPerHost / MaxIdleConnections / MaxPendingRequests` | `8 / 64 / 128` |
| `MaxConnectionIdleTime / MaxCookieBytes` | `120 s / 1 MiB` |
| `FRetryOptions::Delay / MaxDelay` | `100 ms / 30000 ms` |
| `bHonorRetryAfter / bRetryTransportErrors` | `true / true` |
| `Statuses` | `408, 429, 500, 502, 503, 504` |

<!-- docs-navigation -->

---

[Http](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/es-ES/index.md)

[en-US](../../en-US/Reference/client-policy.md) · [de-DE](../../de-DE/Reference/client-policy.md) · [es-ES](client-policy.md) · [fr-FR](../../fr-FR/Reference/client-policy.md) · [it-IT](../../it-IT/Reference/client-policy.md) · [ja-JP](../../ja-JP/Reference/client-policy.md) · [ko-KR](../../ko-KR/Reference/client-policy.md) · [pt-BR](../../pt-BR/Reference/client-policy.md) · [ru-RU](../../ru-RU/Reference/client-policy.md) · [zh-CN](../../zh-CN/Reference/client-policy.md) · [zh-TW](../../zh-TW/Reference/client-policy.md)
