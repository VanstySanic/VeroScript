# VeroScriptCurl

`vs-curl`

## Backend auswählen und installieren

Curl stellt HTTP-Clients, Connection-Pooling, Cookies, Weiterleitungen, Wiederholungsversuche und Streaming bereit. Übergeben Sie `Curl::CreateHttpClientService()` an `Http::FClient` oder an `Http::FSseClientOptions::Service`. Ein Kontext muss kompatible, nicht-besitzende Socket-Watch- und Timer-Dienste bereitstellen; Boost liefert diesen Executor. Curl wählt und installiert ihn nicht automatisch. HTTPS verwendet die ausgewählte curl-TLS-Implementierung unabhängig vom Server-TLS.

Wählen Sie in Skripten `curl` explizit für HTTP-Client- oder SSE-Anfragen und wählen Sie einen kompatiblen Network-Kontext separat aus. Auswahl und Vererbung folgen [Network](../../../../../../VeroScriptNetwork/Resources/Docs/User/de-DE/index.md#backend-selection); `curl` ist eine Provider-ID, kein fester Standard.

## Verwendung im nativen SDK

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

Installieren Sie die exakten Abhängigkeiten und Originalhinweise, die Ihr ausgewähltes SDK und Ihr Executor erfordern. Wenn Sie den oben gezeigten Boost-Executor verwenden, folgen Sie dessen [Deployment-Leitfaden](../../../../../VeroScriptBoost/Resources/Docs/User/de-DE/index.md). Diese nativen Provider stellen keinen Browser-Transport bereit.

[Network](../../../../../../VeroScriptNetwork/Resources/Docs/User/de-DE/index.md) · [HTTP](../../../../../../VeroScriptHttp/Resources/Docs/User/de-DE/index.md) · [WebSocket](../../../../../../VeroScriptWebSocket/Resources/Docs/User/de-DE/index.md)

<a id="system-trust"></a>

Der gebündelte macOS-curl-Build aktiviert OpenSSL mit Apple SecTrust. Ohne explizite `CaFile` verwendet er die native Vertrauensintegration; eine explizite CA-Datei wählt das bereitgestellte Vertrauensmaterial dieser Anfrage aus. Das gebündelte Windows-curl verwendet Schannel, während andere gebündelte native Targets ihre konfigurierten OpenSSL-Vertrauenspfade verwenden. Ein System-libcurl-SDK folgt der TLS-/Vertrauenskonfiguration dieser Bibliothek. Diese Entscheidungen sind unabhängig von Boost-Server-/WSS-TLS.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/User/de-DE/index.md)

[en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
