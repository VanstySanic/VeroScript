# Network

Instala los paquetes frontales correspondientes a las API que utilices y los backends nativos seleccionados. `vs-boost` proporciona `network` y sus servicios habilitados de servidor HTTP y WebSocket; `vs-curl` proporciona `http-client`. La instalación de los módulos frontales por sí sola no proporciona ningún transporte. Los servicios ausentes o incompatibles informan un error.

<a id="backend-selection"></a>

En scripts, `VS::Network::create_context_with_backend("boost", false)` selecciona explícitamente el ejecutor. Las opciones de cliente/servidor HTTP, SSE y WebSocket usan `set_backend` para anular el valor predeterminado del entorno. Una petición vacía hereda `services.<service>.backend`; si está ausente, `auto` prueba los proveedores habilitados por orden de ID de backend. Un `auto` explícito anula un valor predeterminado configurado; `none` o un valor de configuración explícitamente vacío deshabilita el servicio. Los servicios obligatorios ausentes fallan con claridad; los fallos en tiempo de ejecución no repiten las operaciones en otro backend. `boost` y `curl` son identificadores de proveedor, no valores predeterminados fijos. Los consumidores de C++ suministran instancias de servicio tipadas; estos tokens de selección de script no reemplazan el contrato de coincidencia de instancias de las opciones de C++.

`vs-network` · `VeroScript::Network`

- [Finalización y ciclo de vida del programa](Reference/completion.md)
- [Diagnósticos y localización](Reference/diagnostics.md)
- [Archivos y salida atómica](Reference/files.md)
- [Referencia de red](Reference/README.md)
- [Flujos de bytes acotados](Reference/streaming.md)
- [Configuración TLS](Reference/tls.md)

[Boost](../../../../../Backend/VeroScriptBoost/Resources/Docs/User/es-ES/index.md) · [Curl](../../../../../Backend/VeroScriptCurl/Resources/Docs/User/es-ES/index.md) · [P2P](../../../../../VeroScriptP2P/Resources/Docs/User/es-ES/index.md) · [DataChannel](../../../../../Backend/VeroScriptDataChannel/Resources/Docs/User/es-ES/index.md)

## Resolución de backend `"auto"` en script (0.6.1)

Cuando las llamadas de script de cliente/servidor HTTP, SSE o WebSocket solicitan `set_backend("auto")`, el ID real del descriptor del proveedor resuelto se escribe en la copia de opciones por llamada antes de la construcción nativa (`NET-01`), evitando errores literales de discrepancia de backend `"auto"` mientras se conservan la coincidencia explícita de ID de backend y la semántica de deshabilitación de `"none"`.

<!-- docs-navigation -->

---

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
