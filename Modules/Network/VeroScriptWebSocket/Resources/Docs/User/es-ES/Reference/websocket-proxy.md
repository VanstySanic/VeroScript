# Proxy CONNECT para WebSocket

Los clientes nativos ws/wss admiten HTTP CONNECT explícito sin Http ni curl. Solo se acepta http://host:port con ruta vacía o /, sin consulta ni fragmento; los esquemas no compatibles producen InvalidArgument. El entorno de proxy del proceso no se lee ni se modifica. La URL del proxy y la autorización tienen un máximo de 4096 bytes cada una; la autorización no tiene caracteres de control y es el valor completo del campo.

Resuelve el proxy, conecta por TCP, envía CONNECT y después realiza el TLS de destino para wss y la negociación WebSocket, compartiendo un único plazo original y ruta de cancelación. El nombre de host de destino dirige SNI/CA/identidad; la autorización del proxy se envía solo al proxy. CONNECT acepta respuestas 2xx y como máximo ocho cabeceras 1xx. En caso de éxito entra en el túnel con independencia de Content-Length/Transfer-Encoding, conservando los bytes de protocolo preleídos. Cabeceras ≤64 KiB; una respuesta no 2xx, truncamiento, invalidez o exceso cierra la conexión. Reserva 320 KiB de cuota de contexto para la negociación hasta la liberación real de la conexión, excluyendo toda la memoria de TLS y del sistema operativo. Las opciones de proxy son solo para cliente; Listen y AcceptUpgrade las rechazan.

En script, options.set_proxy(url,authorization), proxy_url y clear_proxy (limpia ambos) se copian al enviarse. El comportamiento de proxy nativo del navegador no corresponde a esta opción nativa. El ejemplo proxy.vs requiere un par de eco y acepta URL de proxy, URL ws/wss, autorización y PEM de CA opcional; las aplicaciones ordinarias deben gestionar su propio protocolo de mensajes.

## Ejemplos

```cpp
WebSocket::FOptions options;
options.ProxyUrl = "http://127.0.0.1:8080";
options.ProxyAuthorization = "Basic ..."; // Full proxy Authorization value; empty if not required.
options.Operation.Timeout = std::chrono::seconds(10);
auto operation = WebSocket::FConnection::Connect(context, "wss://example.com/socket", options);
```

```VeroScript
VS::WebSocket::options options=VS::WebSocket::make_options();
options.set_proxy("http://127.0.0.1:8080", "");
options.set_timeout(10000);
VS::WebSocket::operation opening=VS::WebSocket::connect_with_options(context,"ws://example.com/socket",options);
```

<!-- docs-navigation -->

---

[WebSocket](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/es-ES/index.md)

[en-US](../../en-US/Reference/websocket-proxy.md) · [de-DE](../../de-DE/Reference/websocket-proxy.md) · [es-ES](websocket-proxy.md) · [fr-FR](../../fr-FR/Reference/websocket-proxy.md) · [it-IT](../../it-IT/Reference/websocket-proxy.md) · [ja-JP](../../ja-JP/Reference/websocket-proxy.md) · [ko-KR](../../ko-KR/Reference/websocket-proxy.md) · [pt-BR](../../pt-BR/Reference/websocket-proxy.md) · [ru-RU](../../ru-RU/Reference/websocket-proxy.md) · [zh-CN](../../zh-CN/Reference/websocket-proxy.md) · [zh-TW](../../zh-TW/Reference/websocket-proxy.md)
