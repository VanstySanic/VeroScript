# VeroScriptBoost

`vs-boost`

## Selezionare e installare un backend

Boost fornisce DNS, TCP e UDP, oltre alle funzionalità HTTP-server e WebSocket incluse nell'SDK installato. Passa `Boost::CreateNetworkService()` a `Network::FContext`. Passa `CreateHttpServerService()` tramite `Http::FServerOptions::Service` e `CreateWebSocketService()` tramite `WebSocket::FOptions::Service`. I servizi server e WebSocket richiedono un contesto compatibile.

Negli script, seleziona esplicitamente `boost` per il relativo servizio Network, HTTP-server o WebSocket installato. La selezione e l'ereditarietà seguono le regole di [Network](../../../../../../VeroScriptNetwork/Resources/Docs/User/it-IT/index.md#backend-selection); `boost` è un ID di provider, non un valore predefinito fisso.

## Utilizzo dell'SDK nativo

```cpp
#include <VeroScriptBoost.h>
#include <VeroScriptNetwork.h>

VeroScript::Network::FContext context(VeroScript::Boost::CreateNetworkService());
```

```cmake
find_package(VeroScriptBoost 0.7.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::Boost)
```

Installa tutte le dipendenze esatte richieste dai pacchetti selezionati, incluse le relative note legali originali. Boost possiede la libreria condivisa `VeroScriptBoostRuntime`; gli host Windows richiedono la relativa DLL corrispondente accanto all'eseguibile o nel layout dei moduli nativi. Su Linux/macOS usa i percorsi relativi del loader installati. iOS utilizza la registrazione statica all'interno di un'unica immagine host. Questi backend nativi non forniscono un trasporto per browser.

[Network](../../../../../../VeroScriptNetwork/Resources/Docs/User/it-IT/index.md) · [HTTP](../../../../../../VeroScriptHttp/Resources/Docs/User/it-IT/index.md) · [WebSocket](../../../../../../VeroScriptWebSocket/Resources/Docs/User/it-IT/index.md)

<a id="system-trust"></a>

Con `bUseSystemTrust` abilitato per un client, Boost aggiunge i certificati radice attendibili di sistema al proprio contesto OpenSSL: l'archivio ROOT di Windows o i certificati radice di sistema di macOS, insieme ai percorsi predefiniti di OpenSSL. macOS importa i certificati radice, ma la verifica continua a seguire il trasporto OpenSSL. Specifica `TrustPem` per aggiungere esplicitamente ulteriori certificati radice, oppure disabilita la fiducia di sistema quando devono essere utilizzati esclusivamente i certificati radice forniti. La disponibilità dell'archivio di fiducia e la distribuzione di destinazione vanno verificate sul sistema reale.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/User/it-IT/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
