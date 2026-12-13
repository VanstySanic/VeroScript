# Mantenimiento del módulo frontal P2P

`VeroScriptP2P.h` define el contrato C++ independiente del proveedor. El servicio `p2p` usa `veroscript.p2p.data-transport` versión `0.1.1`. Trátala de forma independiente a la versión del módulo. `CreatePeer` retiene el proveedor y serializa las operaciones de pares. Los canales devueltos retienen su propia concesión (*lease*) de proveedor. Construye el transporte de reemplazo antes de cerrar el antiguo al reiniciar.

Habilita `VEROSCRIPT_BUILD_P2P` para compilar el módulo frontal. El [proveedor DataChannel](../../../../../Backend/VeroScriptDataChannel/Resources/Docs/Developer/es-ES/index.md) lo habilita como dependencia y registra el transporte por separado. Con `VEROSCRIPT_NETWORK_BUILD_BINDINGS` habilitado, solicita el componente CMake `Bindings` con la compilación de Core correspondiente. Mantén `p2p.binding` y su argumento `{0}` en todos los recursos de idioma bajo `Resources/Localization`.

Las comprobaciones de consumidores del paquete de módulo y del SDK usan `Resources/Tests/PeerExchange.vs` para cubrir la selección automática y explícita de backends, el intercambio de texto y binario y el cierre de canales. Consulta la [guía de mantenimiento de Network](../../../../../VeroScriptNetwork/Resources/Docs/Developer/es-ES/index.md) para el registro compartido de proveedores y los recursos.

<!-- docs-navigation -->

---

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
