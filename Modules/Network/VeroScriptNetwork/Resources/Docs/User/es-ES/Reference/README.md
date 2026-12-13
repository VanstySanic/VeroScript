# Network — Referencia de red

Las reglas compartidas de instalación de módulos frontales y selección de backends se especifican en [Network](../index.md#backend-selection).

`vs-network` proporciona contextos, operaciones, URL, DNS, TCP/UDP, tuberías de bytes, ejecución de archivos y TLS compartido; Http y WebSocket permanecen como módulos independientes. El ID de registro nativo es `network`, el espacio de nombres de script es `VS::Network` y el objetivo CMake es `VeroScript::Network`. Los enlaces requieren el Core correspondiente; un SDK nativo no requiere Core. Http y WebSocket fijan el paquete Network correspondiente; para la instalación sin conexión declara explícitamente su archivo local.

FUrl::TryResolve sigue la sección 5 de RFC 3986 para URL de red basadas en autoridad. Solo se normalizan los segmentos literales de punto en la ruta; se conservan las barras repetidas, los escapes porcentuales y los puntos en la consulta o el fragmento. Una consulta vacía se distingue de una consulta ausente; una referencia vacía hereda la consulta y elimina el fragmento anterior. Una autoridad con ruta vacía pasa a `/`; las URI opacas como g:h se rechazan. El fallo conserva la salida. La codificación porcentual se realiza una vez por byte; el modo de formulario mapea explícitamente más/espacio y las cadenas conservan NUL.

El modo en segundo plano impulsa un hilo nativo de E/S por contexto; HostDriven requiere llamadas acotadas a PollIo en el hilo creador. PollIo nunca despacha callbacks y no puede llamarse recursivamente. Dispatch ejecuta callbacks en el hilo creador en lotes estables; un registro de finalización y un despacho por operación. La publicación terminal puede preceder a la inserción en cola, así que continúa impulsando y despachando. Un registro de finalización fallido puede reintentarse si falló la asignación de la cola. Un fallo de asignación en Dispatch conserva la cola y la cuota e informa 0/Allocation. Los fallos de callback conservan un código estructurado incluso si falla la asignación de texto.

Wait solo observa: 0 Completed, 1 WaitTimedOut (sin cancelación) y 2 RequiresPoll para trabajo HostDriven sin finalizar. Los tiempos de espera están en milisegundos, -1 es ilimitado y 0 es inmediato; los plazos de operación incluyen el encolado desde el envío. La cancelación o la finalización publican un único estado terminal. Result<T> debe coincidir con el resultado completado; el acceso en estado pendiente, fallido o con tipo incorrecto falla. Shutdown cancela el trabajo y cierra los recursos registrados; los resultados retenidos y los Owners de código pueden sobrevivir al contexto público, pero no pueden reanudar la E/S.

MaxRetainedBytes es 256 MiB por defecto para búferes gestionados de aplicación, tuberías, colas, cuerpos de protocolo y resultados retenidos. La finalización lógica o Shutdown no libera anticipadamente los datos retenidos externamente. MemoryUsage expone retained/peak/limit (en script, retained_bytes/peak_retained_bytes/memory_limit). No es un límite estricto de RSS, sistema operativo, backend, asignador, copias del llamador ni reasignaciones temporales. Un fallo de Allocation/Internal del ejecutor cierra el contexto y despierta el trabajo; aun así llama a Shutdown y destrúyelo normalmente. La limpieza finaliza sin requerir una nueva lista de operaciones ni asignación de cadenas de error. Las llamadas nativas de DNS y archivos pueden sobrevivir a la cancelación lógica y retrasar el apagado físico; un cierre retrasado dentro de PollIo puede esperar trabajo nativo.

TCP permite una lectura activa más una cola de escritura en serie acotada; MaxQueuedWrites y MaxBufferBytes limitan cantidad y bytes. Cancelar una escritura en cola solo la elimina a ella; cancelar una lectura o escritura activa del sistema cierra el socket y el resto del trabajo. FTcpListener admite aceptación asíncrona y cierre idempotente. UDP conserva datagramas vacíos; la recepción informa los tamaños copiado y original y el truncamiento. SetBroadcast y JoinMulticast/LeaveMulticast seleccionan interfaces explícitamente; la entrega real depende de la plataforma y la red.

En script: parse_url/resolve_url devuelven scheme/host/port/path/query/fragment/has_query/has_fragment/explicit_port/ipv6/authority/target/to_string/without_fragment. percent_encode/decode reciben un modo de formulario explícito. create_context(host_driven), resolve, connect, listen y bind_udp devuelven identificadores y operaciones tipados; los sockets exponen send/receive/accept asíncronos y close. operation proporciona done/state/cancel/error/error_code/message_id/wait y resultados tipados; count es int64 comprobado. Todos los identificadores retienen el contexto y el código durante todo el ciclo de vida real del recurso. RetainCodeOwner deduplica la propiedad compartida (incluidos identificadores alias nulos), no direcciones sin procesar; los punteros desnudos sin bloque de control son Owners no válidos.

Carga Network antes que los módulos de protocolo seleccionados y declara sus dependencias de paquete. Despliega el `VeroScriptBoostRuntime` correspondiente con los proveedores Boost, junto a los hosts Windows o en la estructura del módulo nativo. iOS usa registro estático en la misma imagen del host. Estas API nativas no proporcionan un transporte para navegador/Node ni await/future a nivel de lenguaje.

- [Finalización y ciclo de vida del programa](completion.md)
- [Diagnósticos y localización](diagnostics.md)
- [Archivos y salida atómica](files.md)
- [Flujos de bytes acotados](streaming.md)
- [Configuración TLS](tls.md)

## Valores predeterminados

| API | Valor |
| --- | --- |
| `FContextOptions::MaxOperations` | `1024` |
| `MaxCallbacks` | `1024` |
| `MaxConnections` | `256` |
| `MaxQueuedWrites` | `64` |
| `MaxBufferBytes` | `16 MiB` |
| `MaxRetainedBytes` | `256 MiB` |

<!-- docs-navigation -->

---

[Network](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/es-ES/index.md)

[en-US](../../en-US/Reference/README.md) · [de-DE](../../de-DE/Reference/README.md) · [es-ES](README.md) · [fr-FR](../../fr-FR/Reference/README.md) · [it-IT](../../it-IT/Reference/README.md) · [ja-JP](../../ja-JP/Reference/README.md) · [ko-KR](../../ko-KR/Reference/README.md) · [pt-BR](../../pt-BR/Reference/README.md) · [ru-RU](../../ru-RU/Reference/README.md) · [zh-CN](../../zh-CN/Reference/README.md) · [zh-TW](../../zh-TW/Reference/README.md)
