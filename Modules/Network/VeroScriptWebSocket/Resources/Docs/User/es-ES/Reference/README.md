# WebSocket — Referencia de red

Las reglas compartidas de instalación de módulos frontales y selección de backends se especifican en [Network](../../../../../../VeroScriptNetwork/Resources/Docs/User/es-ES/index.md#backend-selection).

`vs-websocket` fija la versión correspondiente de `vs-network`; el ID nativo es websocket, el espacio de nombres de script es `VS::WebSocket`, el objetivo CMake es VeroScript::WebSocket y el opcional VeroScript::WebSocketBindings con el Core correspondiente. Carga network antes que websocket y declara las dependencias. WebSocket independiente no requiere Http, curl ni Json. La composición opcional de Json en C++ usa COMPONENTS Json.

FConnection admite clientes y servidores ws/wss, texto/binario, compresión opcional, Pong automático y colas acotadas. Las lecturas nativas continúan sin una recepción pendiente en script, de modo que Ping y cierre pueden progresar. Se aplican las reglas de operaciones, despacho, plazos, ciclo de vida y cuotas del contexto. En script, connect/listen y las variantes TLS/with_options devuelven operaciones específicas de protocolo; acceder a un resultado con tipo incorrecto, sin finalizar o fallido produce error. Las opciones son instantáneas por valor. Mantén el BoostRuntime compartido con los proveedores nativos desplegados; todos los componentes nativos deben coincidir en Core, compilación, plataforma y cadena de herramientas.

- [Finalización y ciclo de vida del programa](completion.md)
- [Diagnósticos y localización](diagnostics.md)
- [Adaptadores JSON](json-adapters.md)
- [Configuración TLS](tls.md)
- [Compresión WebSocket](websocket-compression.md)
- [Proxy CONNECT para WebSocket](websocket-proxy.md)
- [Reconexión WebSocket acotada](websocket-reconnect.md)
- [Mensajes y tramas de control de WebSocket](websocket.md)

<!-- docs-navigation -->

---

[WebSocket](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/es-ES/index.md)

[en-US](../../en-US/Reference/README.md) · [de-DE](../../de-DE/Reference/README.md) · [es-ES](README.md) · [fr-FR](../../fr-FR/Reference/README.md) · [it-IT](../../it-IT/Reference/README.md) · [ja-JP](../../ja-JP/Reference/README.md) · [ko-KR](../../ko-KR/Reference/README.md) · [pt-BR](../../pt-BR/Reference/README.md) · [ru-RU](../../ru-RU/Reference/README.md) · [zh-CN](../../zh-CN/Reference/README.md) · [zh-TW](../../zh-TW/Reference/README.md)
