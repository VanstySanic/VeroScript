# Mantenimiento del backend DataChannel

`VeroScriptDataChannel` mantiene el transporte WebRTC y el registro del proveedor `datachannel` para el [contrato P2P](../../../../../../VeroScriptP2P/Resources/Docs/Developer/es-ES/index.md). Mantén el ciclo de vida del proveedor separado del ciclo de vida de los pares (*peers*) y los canales. Conserva los límites sobre canales activos, señales y colas de recepción al modificar los callbacks o el cierre. El proveedor lee la configuración ICE de las opciones de cada par.

Habilita `VEROSCRIPT_BUILD_DATACHANNEL` para la biblioteca compartida nativa. Esto también compila P2P y Network. La compilación utiliza el árbol fijado de libdatachannel y OpenSSL 3.0 o posterior, con el soporte multimedia y de WebSocket deshabilitado en libdatachannel. Mantén el inventario fijado, los parches y las licencias de dependencias junto con el paquete del proveedor. Solicita el componente CMake `Bindings` para la compilación de Core correspondiente al ensamblar los enlaces de script.

`VeroScriptP2PDirectTests` y `VeroScriptP2PTurnTests` cubren bucle local (*loopback*) y retransmisión local. Mantén las comprobaciones de consumidores del SDK y de paquetes instalados en la revisión de publicación para ejercitar el cargador real y la estructura de dependencias.

<!-- docs-navigation -->

---

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
