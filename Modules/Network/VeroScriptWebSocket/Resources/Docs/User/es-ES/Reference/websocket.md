# Mensajes y tramas de control de WebSocket

Send(FMessage) es un mensaje completo y requiere bFinal=true. SendFragment inicia o continúa un mensaje: el primer fragmento fija texto/binario y el final marca la finalización. Mientras está fragmentado, otro mensaje completo de negocio falla con State; Ping y cierre siguen siendo posibles. Cancelar un fragmento en cola no altera el estado del mensaje; cancelar una escritura activa cierra la conexión. La validación UTF-8 abarca todo el mensaje de texto y puede cruzar límites de fragmentos; todos los fragmentos comparten MaxMessageBytes. Un fragmento rechazado no consume el estado de fragmento completado.

Receive devuelve mensajes completos por defecto. bReceiveFragments devuelve bloques acotados de bytes con bFirst/bFinal, sin garantizar límites de trama ni de UTF-8. Un bloque es un mensaje completo solo si AMBOS indicadores son verdaderos; no analices su bloque final de forma aislada como JSON. Las instantáneas inmutables de resultados retienen cuota de carga útil mientras vivan la operación o los resultados.

Ping permite ≤125 bytes a través de la cola de escritura en serie; el backend gestiona Pong automáticamente. TryTakeControl no es bloqueante, conserva la salida si no hay evento y la cola acotada debe drenarse. El desbordamiento cierra con Limit; los mensajes completos en cola siguen siendo legibles y las recepciones posteriores informan Limit, mientras que las recepciones ya canceladas permanecen en Cancelled. IdleTimeout es 60 s por defecto y bKeepAlivePings true; nullopt deshabilita el tiempo de espera de inactividad. Keepalive no reemplaza los plazos totales por operación.

Los subprotocolos son ofertas ordenadas del cliente y preferencias del servidor, tokens HTTP no vacíos que distinguen mayúsculas/minúsculas sin duplicados, ≤128 entradas y ≤16 KiB serializados. El servidor elige su primera intersección preferida; bRequireSubprotocol es false por defecto, y true exige un protocolo negociado configurado. Los clientes rechazan selecciones duplicadas, múltiples o no ofertadas. Subprotocol() es inmutable. Los bytes preleídos del servidor sobreviven a la negociación, con una reserva conservadora de 64 KiB de negociación cuando se usan preferencias de protocolo. Close cancela los temporizadores incluso si los identificadores permanecen retenidos.

En script, make_options admite set_receive_fragments/set_compression/set_limits/set_timeout/set_idle_timeout/set_tls y configuración copiada. send_text_fragment/send_binary_fragment/ping/try_control exponen data; la operación de recepción tiene is_text/is_first/is_final/data, y control tiene has_value/is_ping/payload. add_subprotocol/clear_subprotocols/set_require_subprotocol y connection.subprotocol exponen la negociación. La ausencia de evento de control implica carga útil vacía con has_value=false.

## Valores predeterminados

| API | Valor |
| --- | --- |
| `FOptions::MaxMessageBytes` | `16 MiB` |
| `MaxQueuedBytes / MaxQueuedMessages` | `32 MiB / 128` |
| `Close(Code)` | `1000` |

<!-- docs-navigation -->

---

[WebSocket](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/es-ES/index.md)

[en-US](../../en-US/Reference/websocket.md) · [de-DE](../../de-DE/Reference/websocket.md) · [es-ES](websocket.md) · [fr-FR](../../fr-FR/Reference/websocket.md) · [it-IT](../../it-IT/Reference/websocket.md) · [ja-JP](../../ja-JP/Reference/websocket.md) · [ko-KR](../../ko-KR/Reference/websocket.md) · [pt-BR](../../pt-BR/Reference/websocket.md) · [ru-RU](../../ru-RU/Reference/websocket.md) · [zh-CN](../../zh-CN/Reference/websocket.md) · [zh-TW](../../zh-TW/Reference/websocket.md)
