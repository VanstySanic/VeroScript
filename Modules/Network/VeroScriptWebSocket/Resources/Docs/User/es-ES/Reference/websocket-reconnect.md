# Reconexión WebSocket acotada

ConnectWithRetry crea una ronda de conexión acotada explícita y devuelve el mismo tipo de conexión normal que Connect. No reemplaza un identificador anterior ni envía o repite automáticamente datos de negocio. Vuelve a llamarla cuando se cierre una conexión anterior si así lo deseas. Por defecto MaxAttempts=1, con un máximo de 32 incluida la primera negociación. Delay≥0, MaxDelay≥Delay, con retroceso exponencial por defecto. Un MaxElapsed positivo acota envío, cola, proxy, TLS, negociación y espera; los ajustes de tiempo son ≤un año. El options.Operation.Timeout por intento se recorta al tiempo restante de la ronda y nunca lo reinicia; el tiempo de espera del observador Wait no lo modifica.

Resolve/Connect/Read/Write/Closed/TimedOut pueden reintentarse; Protocol solo si bRetryProtocolErrors=true. InvalidArgument/Unsupported/QueueFull/Limit/Allocation/Cancelled no se reintentan. Los temporizadores asíncronos necesitan PollIo continuo en modo HostDriven, pero no despacho de finalización en script. Una ronda reserva una ranura de operación total y como máximo una ranura de intento actual, más las conexiones reales. Cancel detiene los intentos actuales, en espera y futuros, pero no puede demostrar que el extremo remoto no haya visto ninguna petición. La limpieza física sigue a Shutdown. Los ID de generación e intento rechazan finalizaciones tardías de rondas anteriores. Las aplicaciones gestionan acuses de recibo, secuenciación y deduplicación.

TrySnapshot produce una copia por valor propia y Snapshot una copia compartida inmutable que computa cuota mientras se retiene. Campos: Generation/Attempts/bFinal/Error; cada intento incluye Number/bComplete/bConnected/Error. Los códigos estables y del sistema sobreviven al truncamiento de diagnósticos, con texto ≤4 KiB en frontera UTF-8 y bMessageTruncated. Los fallos previos a la admisión pueden carecer de historial: inspecciona Operation.Error primero. Las instantáneas nunca cambian, pueden copiarse tras el cierre del contexto bajo cuotas y no inician E/S ni retienen servicios prestados de la VM.

En script, make_reconnect_policy/set_limits/set_backoff/set_retry_protocol_errors y connect_with_retry(context,url,options,policy) usan copias por valor. task.operation/snapshot expone generation/is_final/size/at/error_code/system_code/error/message_truncated; attempt añade number/complete/connected. Un intento retiene su instantánea tras liberar el informe. El ejemplo reconnect.vs envía explícitamente una vez por la conexión resultante y muestra el uso de proxy, CA opcional y propiedad del informe.

## Ejemplos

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

[WebSocket](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/es-ES/index.md)

[en-US](../../en-US/Reference/websocket-reconnect.md) · [de-DE](../../de-DE/Reference/websocket-reconnect.md) · [es-ES](websocket-reconnect.md) · [fr-FR](../../fr-FR/Reference/websocket-reconnect.md) · [it-IT](../../it-IT/Reference/websocket-reconnect.md) · [ja-JP](../../ja-JP/Reference/websocket-reconnect.md) · [ko-KR](../../ko-KR/Reference/websocket-reconnect.md) · [pt-BR](../../pt-BR/Reference/websocket-reconnect.md) · [ru-RU](../../ru-RU/Reference/websocket-reconnect.md) · [zh-CN](../../zh-CN/Reference/websocket-reconnect.md) · [zh-TW](../../zh-TW/Reference/websocket-reconnect.md)
