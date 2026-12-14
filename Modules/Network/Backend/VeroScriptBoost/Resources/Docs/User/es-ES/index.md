# VeroScriptBoost

`vs-boost`

## Seleccionar e instalar un backend

Boost proporciona DNS, TCP y UDP, además de las capacidades de servidor HTTP y WebSocket incluidas en el SDK instalado. Pasa `Boost::CreateNetworkService()` a `Network::FContext`. Pasa `CreateHttpServerService()` a través de `Http::FServerOptions::Service`, y `CreateWebSocketService()` a través de `WebSocket::FOptions::Service`. Los servicios de servidor y WebSocket requieren un contexto compatible.

En los scripts, selecciona `boost` explícitamente para su servicio instalado de Network, servidor HTTP o WebSocket. La selección y la herencia siguen las reglas de [Network](../../../../../../VeroScriptNetwork/Resources/Docs/User/es-ES/index.md#backend-selection); `boost` es un identificador de proveedor, no un valor predeterminado fijo.

## Uso del SDK nativo

```cpp
#include <VeroScriptBoost.h>
#include <VeroScriptNetwork.h>

VeroScript::Network::FContext context(VeroScript::Boost::CreateNetworkService());
```

```cmake
find_package(VeroScriptBoost 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::Boost)
```

Instala todas las dependencias exactas requeridas por los paquetes seleccionados, incluidos sus avisos originales. Boost posee el componente compartido `VeroScriptBoostRuntime`; los entornos Windows necesitan su DLL correspondiente junto al ejecutable o en la estructura del módulo nativo. Usa las rutas relativas instaladas del cargador en Linux/macOS. iOS utiliza registro estático en una única imagen de host. Estos backends nativos no proporcionan un transporte para navegador.

[Network](../../../../../../VeroScriptNetwork/Resources/Docs/User/es-ES/index.md) · [HTTP](../../../../../../VeroScriptHttp/Resources/Docs/User/es-ES/index.md) · [WebSocket](../../../../../../VeroScriptWebSocket/Resources/Docs/User/es-ES/index.md)

<a id="system-trust"></a>

Con `bUseSystemTrust` habilitado para un cliente, Boost añade las anclas de confianza del sistema a su contexto OpenSSL: el almacén ROOT de Windows o las anclas del sistema de macOS, junto con las rutas predeterminadas de OpenSSL. macOS importa los certificados de anclaje; la verificación sigue dependiendo del transporte OpenSSL. Proporciona `TrustPem` para raíces adicionales explícitas, o deshabilita la confianza del sistema cuando solo deban usarse tus raíces suministradas. La disponibilidad del almacén de confianza y el despliegue de destino deben comprobarse en el sistema real.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/User/es-ES/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
