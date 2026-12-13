# Http — Referencia de red

Las reglas compartidas de instalación de módulos frontales y selección de backends se especifican en [Network](../../../../../../VeroScriptNetwork/Resources/Docs/User/es-ES/index.md#backend-selection).

`vs-http` depende de la versión correspondiente de `vs-network`, no de WebSocket ni de JSON. El ID de registro nativo es http, el espacio de nombres de script es `VS::Http` y el objetivo CMake es VeroScript::Http; el componente opcional Bindings proporciona VeroScript::HttpBindings con el Core correspondiente. Carga primero network, después http, y declara las dependencias visibles. Las cabeceras públicas nativas no exponen ningún tipo de curl ni de Boost.

La API proporciona clientes y servidores con búfer y en flujo (*streaming*), rutas, multipart, SSE y archivos. Los puntos de entrada de script incluyen create_client, create_request, listen, create_response y acceso tipado a resultados de operaciones. Las cadenas conservan el carácter binario NUL. Las opciones son copias por valor y se fijan como instantánea al enviarse. Los plazos de operación, el despacho de finalización en el hilo creador, la contabilidad de memoria retenida y la cancelación siguen las reglas de Network. Un estado HTTP 4xx/5xx no constituye por sí solo un error de transporte.

Los formularios y los establecedores de cuerpo habituales reemplazan los modos de cuerpo incompatibles. Los formularios codificados en URL usan explícitamente la codificación porcentual de formularios, incluido más/espacio; multipart conserva campos repetidos y bytes binarios. Las respuestas con búfer del servidor usan response_builder y exchange.reply_response; add_header/set_header conservan su semántica documentada de duplicación/reemplazo. El lector y el codificador SSE operan sobre datos de eventos sin añadir un bucle de reconexión; consulta el tema del cliente SSE para la reconexión. La composición opcional de JSON en C++ requiere COMPONENTS Json y no fuerza la inclusión de JSON en el paquete base.

- [Política del cliente HTTP](client-policy.md)
- [Finalización y ciclo de vida del programa](completion.md)
- [Diagnósticos y localización](diagnostics.md)
- [Archivos y salida atómica](files.md)
- [Cadenas de respuestas y estadísticas HTTP](http-trace.md)
- [Adaptadores JSON](json-adapters.md)
- [Carga y análisis multipart](multipart.md)
- [Enrutamiento HTTP](routing.md)
- [Cliente SSE](sse-client.md)
- [Flujos de bytes acotados](streaming.md)
- [Configuración TLS](tls.md)
- [Actualización de HTTP a WebSocket](upgrade.md)

<!-- docs-navigation -->

---

[Http](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/es-ES/index.md)

[en-US](../../en-US/Reference/README.md) · [de-DE](../../de-DE/Reference/README.md) · [es-ES](README.md) · [fr-FR](../../fr-FR/Reference/README.md) · [it-IT](../../it-IT/Reference/README.md) · [ja-JP](../../ja-JP/Reference/README.md) · [ko-KR](../../ko-KR/Reference/README.md) · [pt-BR](../../pt-BR/Reference/README.md) · [ru-RU](../../ru-RU/Reference/README.md) · [zh-CN](../../zh-CN/Reference/README.md) · [zh-TW](../../zh-TW/Reference/README.md)
