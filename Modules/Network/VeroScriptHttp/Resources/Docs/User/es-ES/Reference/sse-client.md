# Cliente SSE

`FSseClient` lee eventos desde un flujo de cuerpo HTTP acotado. Usa `Poll`, los descriptores de acceso y `Close` desde un único llamador lógico, sin llamadas concurrentes sobre el mismo cliente. Un contexto en segundo plano utiliza sus hilos de E/S existentes. Con un contexto `HostDriven`, el host sigue llamando a `PollIo`. El cliente SSE no añade ningún hilo por conexión y no ejecuta código de script en un hilo de E/S.

## Petición y eventos

`FSseClient::Connect(context, options, error)` inicia la petición inicial a `options.Request.Url`. Acepta un `GET` sin cuerpo. Deja sin establecer el cuerpo, el lector de carga, la fábrica de carga, la longitud de carga y los datos multipart. El cliente establece `Accept: text/event-stream` y gestiona `Last-Event-ID` entre reconexiones. La petición conserva su CA, proxy y otros límites explícitos.

Por defecto, la petición no tiene tiempo de espera total ni límite de bytes de cuerpo. El tiempo de espera de inactividad es de 60 segundos y cubre las esperas de cabeceras de respuesta y datos del cuerpo. Reemplazar `Request` explícitamente utiliza el tiempo de espera y los límites de bytes propios de esa petición. Los valores predeterminados son un búfer circular de 256 KiB, 64 KiB por línea, 1 MiB por evento y 64 KiB de análisis por `Poll`. El contexto contabiliza el almacenamiento de la tubería y del analizador. El llamador posee las copias de eventos que recibe.

El callback opcional `FSseWork` se toma prestado durante una llamada a `Poll`. Comprueba la cancelación con cero unidades al entrar y antes de procesar cada bloque de entrada, y después computa solo los bytes consumidos, en bloques de como máximo 8 KiB. Los bytes no consumidos se computan cuando una llamada posterior los lee. Devolver `false` informa `Cancelled`. Las excepciones ordinarias del callback informan `Callback`. La cancelación de script y el agotamiento de presupuesto se propagan como fallos de llamada de la VM.

| Resultado de `Poll` | Significado |
| --- | --- |
| `0 / Pending` | Esperando E/S o el siguiente presupuesto de análisis. |
| `1 / EventReady` | Hay un evento completo disponible y `Out` se ha actualizado. |
| `2 / Reconnecting` | Esperando antes de reconectar. |
| `3 / Closed` | Cerrado explícitamente, por el contexto, por HTTP 204 o por EOF sin otro reintento. |
| `4 / Failed` | Hay un fallo terminal disponible a través de `Error`. |

Solo `EventReady` actualiza `Out`. El servidor debe devolver HTTP 200 con tipo de medio `text/event-stream`. HTTP 204 detiene la reconexión. Ante un estado o tipo de medio no válido, `ResponseHead` conserva las cabeceras y el estado de respuesta recibidos. EOF no completa un evento inacabado.

## Reconexión

El retardo inicial de reintento es de 3 segundos y el máximo de 60 segundos por defecto. `MaxReconnects` cuenta los intentos durante la vida del cliente, tiene como valor predeterminado `UINT32_MAX` y deshabilita la reconexión automática con `0`. Los fallos de EOF, resolución de nombres, conexión, lectura, escritura y tiempo de espera agotado pueden desencadenar un reintento. Los fallos de protocolo, configuración, límite de análisis y asignación son terminales. Agotados los reintentos, un EOF normal pasa a `Closed` y un error de red pasa a `Failed`.

El retardo `retry` del servidor persiste entre reconexiones y queda acotado por `MaxReconnectDelay`. Un separador completo de línea en blanco confirma el ID del evento, incluida una actualización que solo contenga un ID. Los eventos posteriores sin un nuevo ID lo heredan. Las peticiones de reconexión se inician en `Poll` tras el retardo. `Close` es idempotente. El cliente envía el último ID de evento no vacío en la siguiente conexión. El servidor determina qué eventos enviar.

## API de script

Crea `VS::Http::sse_options` con `VS::Http::make_sse_options()`. Sus establecedores son `set_limits(line_bytes, event_bytes, buffer_bytes, poll_bytes)`, `set_reconnect(initial_ms, maximum_ms, maximum_reconnects)`, `set_idle_timeout(milliseconds)` (`-1` deshabilita el tiempo de espera de inactividad), `set_request(request)` y `set_backend(id)`.

`VS::Http::connect_sse(context, url)` y `VS::Http::connect_sse_with_options(context, url, options)` devuelven un `VS::Http::sse_client`. El argumento URL sobrescribe la URL de la petición suministrada. Usa `poll()` para hacerlo avanzar y `close()` para detenerlo. Lee `event_data()`, `event_type()` y `event_id()` después de que `poll()` devuelva `1`. Los demás descriptores de acceso son `last_event_id()`, `response_status()`, `reconnect_count()`, `reconnect_remaining()` (milisegundos), `error_code()`, `error()` y el identificador de diagnóstico `message_id()`.

Para una respuesta SSE continua en el servidor, usa [`reply_stream`](streaming.md) con `text/event-stream`. Para una respuesta en búfer, usa `create_response` y `reply_response`.

<!-- docs-navigation -->

---

[Http](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/es-ES/index.md)

[en-US](../../en-US/Reference/sse-client.md) · [de-DE](../../de-DE/Reference/sse-client.md) · [es-ES](sse-client.md) · [fr-FR](../../fr-FR/Reference/sse-client.md) · [it-IT](../../it-IT/Reference/sse-client.md) · [ja-JP](../../ja-JP/Reference/sse-client.md) · [ko-KR](../../ko-KR/Reference/sse-client.md) · [pt-BR](../../pt-BR/Reference/sse-client.md) · [ru-RU](../../ru-RU/Reference/sse-client.md) · [zh-CN](../../zh-CN/Reference/sse-client.md) · [zh-TW](../../zh-TW/Reference/sse-client.md)
