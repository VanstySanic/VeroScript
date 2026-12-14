# VeroScriptBoost

`vs-boost`

## Backend auswählen und installieren

Boost stellt DNS, TCP und UDP sowie im installierten SDK enthaltene HTTP-Server- und WebSocket-Funktionen bereit. Übergeben Sie `Boost::CreateNetworkService()` an `Network::FContext`. Übergeben Sie `CreateHttpServerService()` über `Http::FServerOptions::Service` und `CreateWebSocketService()` über `WebSocket::FOptions::Service`. Server- und WebSocket-Dienste erfordern einen kompatiblen Kontext.

Wählen Sie in Skripten `boost` explizit für den installierten Network-, HTTP-Server- oder WebSocket-Dienst aus. Auswahl und Vererbung folgen [Network](../../../../../../VeroScriptNetwork/Resources/Docs/User/de-DE/index.md#backend-selection); `boost` ist eine Provider-ID, kein fester Standard.

## Verwendung im nativen SDK

```cpp
#include <VeroScriptBoost.h>
#include <VeroScriptNetwork.h>

VeroScript::Network::FContext context(VeroScript::Boost::CreateNetworkService());
```

```cmake
find_package(VeroScriptBoost 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::Boost)
```

Installieren Sie alle exakten Abhängigkeiten der ausgewählten Pakete einschließlich ihrer Originalhinweise. Boost besitzt die gemeinsam genutzte `VeroScriptBoostRuntime`; Windows-Hosts benötigen die zugehörige DLL neben der ausführbaren Datei oder im Native-Module-Layout. Verwenden Sie unter Linux/macOS die installierten relativen Loader-Pfade. iOS verwendet statische Registrierung in einem einzelnen Host-Image. Diese nativen Backends stellen keinen Browser-Transport bereit.

[Network](../../../../../../VeroScriptNetwork/Resources/Docs/User/de-DE/index.md) · [HTTP](../../../../../../VeroScriptHttp/Resources/Docs/User/de-DE/index.md) · [WebSocket](../../../../../../VeroScriptWebSocket/Resources/Docs/User/de-DE/index.md)

<a id="system-trust"></a>

Ist `bUseSystemTrust` für einen Client aktiviert, fügt Boost seinem OpenSSL-Kontext die System-Vertrauensanker hinzu: den Windows-ROOT-Speicher oder die macOS-Systemanker, zusätzlich zu den OpenSSL-Standardpfaden. macOS importiert Ankerzertifikate; die Überprüfung folgt weiterhin dem OpenSSL-Transport. Geben Sie `TrustPem` für explizite zusätzliche Stammzertifikate an, oder deaktivieren Sie das Systemvertrauen, wenn ausschließlich Ihre bereitgestellten Stammzertifikate verwendet werden sollen. Verfügbarkeit des Vertrauensspeichers und Ziel-Deployment müssen auf dem tatsächlichen System geprüft werden.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/User/de-DE/index.md)

[en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
