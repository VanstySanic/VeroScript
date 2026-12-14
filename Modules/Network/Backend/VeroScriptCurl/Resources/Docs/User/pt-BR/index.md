# VeroScriptCurl

`vs-curl`

## Selecionar e instalar um backend

O Curl fornece clientes HTTP, pool de conexões, cookies, redirecionamentos, novas tentativas e streaming. Passe `Curl::CreateHttpClientService()` para `Http::FClient` ou para `Http::FSseClientOptions::Service`. Um contexto deve fornecer serviços compatíveis de observação de socket sem propriedade e temporizador; o Boost fornece esse executor. O Curl não o seleciona nem o instala automaticamente. O HTTPS usa a implementação TLS selecionada pelo curl independentemente do TLS do servidor.

Em scripts, selecione `curl` explicitamente para requisições de cliente HTTP ou SSE e selecione separadamente um contexto Network compatível. A seleção e a herança seguem [Network](../../../../../../VeroScriptNetwork/Resources/Docs/User/pt-BR/index.md#backend-selection); `curl` é um ID de provedor, não um padrão fixo.

## Uso do SDK nativo

```cpp
#include <VeroScriptBoost.h>
#include <VeroScriptCurl.h>
#include <VeroScriptHttp.h>

VeroScript::Network::FContext context(VeroScript::Boost::CreateNetworkService());
VeroScript::Http::FClient client(context, VeroScript::Curl::CreateHttpClientService());
```

```cmake
find_package(VeroScriptBoost 0.8.1 EXACT CONFIG REQUIRED)
find_package(VeroScriptCurl 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::Boost VeroScript::Curl)
```

Instale as dependências exatas e os avisos originais exigidos pelo SDK e pelo executor selecionados. Ao usar o executor Boost mostrado acima, siga o seu [guia de implantação](../../../../../VeroScriptBoost/Resources/Docs/User/pt-BR/index.md). Esses provedores nativos não fornecem um transporte para navegador.

[Network](../../../../../../VeroScriptNetwork/Resources/Docs/User/pt-BR/index.md) · [HTTP](../../../../../../VeroScriptHttp/Resources/Docs/User/pt-BR/index.md) · [WebSocket](../../../../../../VeroScriptWebSocket/Resources/Docs/User/pt-BR/index.md)

<a id="system-trust"></a>

A compilação embutida do curl para macOS habilita o OpenSSL com Apple SecTrust. Sem um `CaFile` explícito, ele usa a integração de confiança nativa; um arquivo CA explícito seleciona o material de confiança fornecido para aquela requisição. O curl embutido para Windows usa Schannel, enquanto outros alvos nativos embutidos usam seus caminhos de confiança OpenSSL configurados. Um SDK que usa a libcurl do sistema segue a configuração TLS/confiança dessa biblioteca. Essas escolhas são independentes do TLS de servidor/WSS do Boost.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/User/pt-BR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
