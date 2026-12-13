# VeroScriptBoost

`vs-boost`

## Selecionar e instalar um backend

O Boost fornece DNS, TCP e UDP, além de recursos de servidor HTTP e WebSocket incluídos no SDK instalado. Passe `Boost::CreateNetworkService()` para `Network::FContext`. Passe `CreateHttpServerService()` por meio de `Http::FServerOptions::Service` e `CreateWebSocketService()` por meio de `WebSocket::FOptions::Service`. Os serviços de servidor e WebSocket exigem um contexto compatível.

Em scripts, selecione `boost` explicitamente para o serviço Network, de servidor HTTP ou WebSocket instalado. A seleção e a herança seguem [Network](../../../../../../VeroScriptNetwork/Resources/Docs/User/pt-BR/index.md#backend-selection); `boost` é um ID de provedor, não um padrão fixo.

## Uso do SDK nativo

```cpp
#include <VeroScriptBoost.h>
#include <VeroScriptNetwork.h>

VeroScript::Network::FContext context(VeroScript::Boost::CreateNetworkService());
```

```cmake
find_package(VeroScriptBoost 0.7.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::Boost)
```

Instale todas as dependências exatas exigidas pelos pacotes selecionados, incluindo seus avisos originais. O Boost possui a biblioteca compartilhada `VeroScriptBoostRuntime`; hosts Windows precisam de sua DLL correspondente ao lado do executável ou no layout de módulo nativo. Use os caminhos relativos de carregador instalados no Linux/macOS. O iOS usa registro estático em uma única imagem de host. Esses backends nativos não fornecem um transporte para navegador.

[Network](../../../../../../VeroScriptNetwork/Resources/Docs/User/pt-BR/index.md) · [HTTP](../../../../../../VeroScriptHttp/Resources/Docs/User/pt-BR/index.md) · [WebSocket](../../../../../../VeroScriptWebSocket/Resources/Docs/User/pt-BR/index.md)

<a id="system-trust"></a>

Com `bUseSystemTrust` habilitado para um cliente, o Boost adiciona âncoras de confiança do sistema ao seu contexto OpenSSL: o repositório ROOT do Windows ou as âncoras do sistema do macOS, junto com os caminhos padrão do OpenSSL. O macOS importa certificados âncora; a verificação ainda segue o transporte OpenSSL. Forneça `TrustPem` para raízes adicionais explícitas ou desabilite a confiança do sistema quando apenas as raízes fornecidas por você devem ser usadas. A disponibilidade do repositório de confiança e a implantação no destino devem ser verificadas no sistema real.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/User/pt-BR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
