# VeroScriptCurl

`vs-curl`

## Selezionare e installare un backend

Curl fornisce client HTTP, connection pooling, cookie, reindirizzamenti, tentativi di ripetizione e streaming. Passa `Curl::CreateHttpClientService()` a `Http::FClient` oppure a `Http::FSseClientOptions::Service`. Il contesto deve fornire servizi compatibili non proprietari di monitoraggio dei socket e timer; Boost fornisce tale esecutore. Curl non lo seleziona né lo installa automaticamente. HTTPS utilizza l'implementazione TLS di curl selezionata, indipendentemente dalla configurazione TLS del server.

Negli script, seleziona esplicitamente `curl` per le richieste HTTP client o SSE e seleziona separatamente un contesto Network compatibile. La selezione e l'ereditarietà seguono le regole di [Network](../../../../../../VeroScriptNetwork/Resources/Docs/User/it-IT/index.md#backend-selection); `curl` è un ID di provider, non un valore predefinito fisso.

## Utilizzo dell'SDK nativo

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

Installa le dipendenze esatte e le note legali originali richieste dall'SDK e dall'esecutore selezionati. Quando usi l'esecutore Boost mostrato sopra, segui la relativa [guida alla distribuzione](../../../../../VeroScriptBoost/Resources/Docs/User/it-IT/index.md). Questi provider nativi non forniscono un trasporto per browser.

[Network](../../../../../../VeroScriptNetwork/Resources/Docs/User/it-IT/index.md) · [HTTP](../../../../../../VeroScriptHttp/Resources/Docs/User/it-IT/index.md) · [WebSocket](../../../../../../VeroScriptWebSocket/Resources/Docs/User/it-IT/index.md)

<a id="system-trust"></a>

La build di curl inclusa per macOS abilita OpenSSL con Apple SecTrust. In assenza di un `CaFile` esplicito, utilizza l'integrazione di fiducia nativa; un file CA esplicito seleziona invece il materiale di fiducia fornito per quella richiesta. La build di curl inclusa per Windows utilizza Schannel, mentre gli altri target nativi inclusi utilizzano i rispettivi percorsi di fiducia OpenSSL configurati. Un SDK basato su libcurl di sistema segue la configurazione TLS/di fiducia di tale libreria. Queste scelte sono indipendenti dalla configurazione TLS di Boost per server e WSS.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/User/it-IT/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
