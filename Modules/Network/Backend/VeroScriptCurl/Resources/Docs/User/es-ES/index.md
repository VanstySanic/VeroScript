# VeroScriptCurl

`vs-curl`

## Seleccionar e instalar un backend

Curl proporciona clientes HTTP, agrupación de conexiones (*connection pooling*), cookies, redirecciones, reintentos y transmisión en flujo (*streaming*). Pasa `Curl::CreateHttpClientService()` a `Http::FClient`, o a `Http::FSseClientOptions::Service`. Un contexto debe proporcionar servicios compatibles y no propietarios de vigilancia de sockets y temporizadores; Boost suministra ese ejecutor. Curl no lo selecciona ni lo instala automáticamente. HTTPS utiliza la implementación TLS de curl seleccionada independientemente del TLS del servidor.

En los scripts, selecciona `curl` explícitamente para peticiones de cliente HTTP o SSE y selecciona por separado un contexto de Network compatible. La selección y la herencia siguen las reglas de [Network](../../../../../../VeroScriptNetwork/Resources/Docs/User/es-ES/index.md#backend-selection); `curl` es un identificador de proveedor, no un valor predeterminado fijo.

## Uso del SDK nativo

```cpp
#include <VeroScriptBoost.h>
#include <VeroScriptCurl.h>
#include <VeroScriptHttp.h>

VeroScript::Network::FContext context(VeroScript::Boost::CreateNetworkService());
VeroScript::Http::FClient client(context, VeroScript::Curl::CreateHttpClientService());
```

```cmake
find_package(VeroScriptBoost 0.7.1 EXACT CONFIG REQUIRED)
find_package(VeroScriptCurl 0.7.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::Boost VeroScript::Curl)
```

Instala las dependencias exactas y los avisos originales requeridos por el SDK y el ejecutor seleccionados. Cuando uses el ejecutor Boost mostrado arriba, sigue su [guía de despliegue](../../../../../VeroScriptBoost/Resources/Docs/User/es-ES/index.md). Estos proveedores nativos no proporcionan un transporte para navegador.

[Network](../../../../../../VeroScriptNetwork/Resources/Docs/User/es-ES/index.md) · [HTTP](../../../../../../VeroScriptHttp/Resources/Docs/User/es-ES/index.md) · [WebSocket](../../../../../../VeroScriptWebSocket/Resources/Docs/User/es-ES/index.md)

<a id="system-trust"></a>

La compilación de curl empaquetada para macOS habilita OpenSSL con Apple SecTrust. Sin un `CaFile` explícito, utiliza la integración de confianza nativa; un archivo CA explícito selecciona el material de confianza suministrado para esa petición. El curl empaquetado para Windows usa Schannel, mientras que otros destinos nativos empaquetados usan sus rutas de confianza OpenSSL configuradas. Un SDK con libcurl del sistema sigue la configuración TLS y de confianza de esa biblioteca. Estas decisiones son independientes del TLS de servidor/WSS de Boost.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/User/es-ES/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
