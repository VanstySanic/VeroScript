# VeroScriptBoost

Boost mantiene la integración con Asio/Beast y OpenSSL, así como `Private/Runtime` (`VeroScriptBoostRuntime`). Mantén estas implementaciones concretas y los inventarios de código fuente de terceros en este módulo; el SDK frontal permanece independiente de esos tipos.

La propiedad compartida de contextos y operaciones, la composición del registro, los límites del SDK y las opciones de compilación se mantienen en [Network](../../../../../../VeroScriptNetwork/Resources/Docs/Developer/es-ES/index.md).

[CMakeLists.txt](../../../../CMakeLists.txt) · [README](../../../../README.md) · [Usuario](../../User/es-ES/index.md)

<a id="provider-registration"></a>

El proveedor `boost` registra `network` (`veroscript.network`), además de `http-server` (`veroscript.http.server`) y `websocket-client` / `websocket-server` (`veroscript.websocket`) cuando esos objetivos de protocolo están habilitados. Estos contratos usan la versión `0.1.1`. Las cargas útiles de las fábricas son, respectivamente, `Network::Backend::IService*`, `Http::Backend::IServerService*` y `WebSocket::Backend::IService*`. Las fábricas no tienen estado, el registro no inicia ninguna operación de E/S y se rechaza cualquier configuración desconocida. El descubrimiento dinámico usa `veroscript_extension_query`; el registro estático usa `veroscript_boost_query` / `Boost::QueryModule`. Solo Boost posee `VeroScriptBoostRuntime`; ni los módulos frontales ni Curl deben instalar una segunda copia. Valida los metadatos de protocolos habilitados/deshabilitados, las concesiones (*leases*) y los consumidores reubicados frente a las identidades correspondientes de foundation/Core.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/Developer/es-ES/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
