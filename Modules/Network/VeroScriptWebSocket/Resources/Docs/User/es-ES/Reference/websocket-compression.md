# Compresión WebSocket

CompressionSupported(service) informa la capacidad de compilación, bCompression solicita la negociación (false por defecto) y CompressionInfo() informa el resultado real inmutable; un par puede rechazarla y los mensajes ordinarios continúan. El resultado sobrevive al cierre de la conexión o del contexto. Las ventanas de compresión son 15 por defecto en ambas direcciones, con rango configurable de 9 a 15; los indicadores no-context-takeover son false por defecto, Level=8 (0–9) y MemoryLevel=4 (1–9). Los prefijos client/server se refieren a la dirección del protocolo, no a local/remoto. La información sin negociar está deshabilitada con ventanas en cero.

Una ventana de compresor de 8 bits no es compatible y nunca se cambia silenciosamente a 9. El servidor omite las ofertas que exigen su propia salida de 8 bits y el cliente rechaza tales selecciones. Una configuración local no válida produce InvalidArgument. Antes de asignar el códec, la negociación comprueba nombres, gramática, duplicados, valores, restricciones de oferta y capacidades; las elecciones desconocidas, duplicadas, ausentes o no compatibles producen Protocol. El servidor elige la primera oferta compatible por orden de llegada, incluidas listas separadas por comas, múltiples campos y números entre comillas.

Los límites de carga útil, mensaje y cola usan bytes de aplicación, descomprimidos al recibir; una entrada comprimida diminuta no puede eludirlos. El exceso produce Limit, un DEFLATE o trama incorrectos Protocol, un cierre limpio Closed, una lectura nativa Read y la inactividad TimedOut. El primer motivo terminal se conserva después de drenar los mensajes completos en cola. Cada conexión en negociación reserva 1 MiB de cuota de contexto antes de asignar el códec; se libera si se rechaza la negociación y en caso contrario se retiene durante el ciclo de vida real del códec. Es una reserva gestionada conservadora, no el pico exacto del proceso.

Cuando la compresión está excluida de la compilación, compression_supported es false y habilitarla devuelve Unsupported; ws/wss ordinario sigue disponible. El descriptor de dependencia instalado informa websocketCompression. En script, make_compression_options expone getters/setters de client/server_window_bits, level, memory_level y no_context_takeover; options.set_compression_options los fija como instantánea. connection.compression expone los resultados enabled/window/takeover. La compresión no cambia la semántica de texto, binario, vacío, fragmentos ni control.

## Ejemplos

```VeroScript
VS::WebSocket::compression_options compression = VS::WebSocket::make_compression_options();
compression.set_server_window_bits(12);
compression.set_client_no_context_takeover(true);
VS::WebSocket::options options = VS::WebSocket::make_options();
options.set_compression(true);
options.set_compression_options(compression);
// Query after a successful connection.
VS::WebSocket::compression_info actual = connection.compression();
```

<!-- docs-navigation -->

---

[WebSocket](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/es-ES/index.md)

[en-US](../../en-US/Reference/websocket-compression.md) · [de-DE](../../de-DE/Reference/websocket-compression.md) · [es-ES](websocket-compression.md) · [fr-FR](../../fr-FR/Reference/websocket-compression.md) · [it-IT](../../it-IT/Reference/websocket-compression.md) · [ja-JP](../../ja-JP/Reference/websocket-compression.md) · [ko-KR](../../ko-KR/Reference/websocket-compression.md) · [pt-BR](../../pt-BR/Reference/websocket-compression.md) · [ru-RU](../../ru-RU/Reference/websocket-compression.md) · [zh-CN](../../zh-CN/Reference/websocket-compression.md) · [zh-TW](../../zh-TW/Reference/websocket-compression.md)
