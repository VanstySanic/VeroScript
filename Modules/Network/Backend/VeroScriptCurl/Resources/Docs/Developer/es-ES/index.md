# VeroScriptCurl

Curl mantiene el cliente HTTP concreto en `Private/HttpClient.cpp`, la configuración de la dependencia curl y los avisos originales de curl. Su proveedor implementa el contrato de Http; no posee los servicios de transporte Boost ni de WebSocket.

La propiedad compartida de contextos y operaciones, la composición del registro, los límites del SDK y las opciones de compilación se mantienen en [Network](../../../../../../VeroScriptNetwork/Resources/Docs/Developer/es-ES/index.md).

[CMakeLists.txt](../../../../CMakeLists.txt) · [README](../../../../README.md) · [Usuario](../../User/es-ES/index.md)

<a id="provider-registration"></a>

El proveedor `curl` registra `http-client` / `veroscript.http.client` / `0.1.1` con una carga útil de fábrica `Http::Backend::IClientService*`. Las fábricas no tienen estado; el registro no inicia ninguna operación de E/S y rechaza cualquier configuración desconocida. El descubrimiento dinámico usa `veroscript_extension_query`; el registro estático usa `veroscript_curl_query` / `Curl::QueryModule`. Curl consume ganchos opacos no propietarios de disponibilidad de sockets y temporizadores, y no tiene dependencia de cabeceras ni bibliotecas de Boost. Su backend HTTPS sigue la propia configuración TLS de curl. Mantén en este módulo los parches de curl empaquetados, el despliegue de dependencias estáticas y los requisitos de bibliotecas del sistema en Unix; valida los servicios ausentes o incompatibles, las concesiones (*leases*) y los consumidores de SDK/paquetes reubicados frente a la compilación real.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/Developer/es-ES/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
