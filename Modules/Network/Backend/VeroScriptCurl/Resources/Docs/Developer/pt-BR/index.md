# VeroScriptCurl

O Curl mantém o cliente HTTP concreto em `Private/HttpClient.cpp`, a configuração de dependência do curl e os avisos originais do curl. Seu provedor implementa o contrato Http; ele não possui serviços de transporte Boost ou WebSocket.

A propriedade compartilhada de contexto/operação, a composição do registro, os limites do SDK e as opções de compilação são mantidos em [Network](../../../../../../VeroScriptNetwork/Resources/Docs/Developer/pt-BR/index.md).

[CMakeLists.txt](../../../../CMakeLists.txt) · [README](../../../../README.md) · [Usuário](../../User/pt-BR/index.md)

<a id="provider-registration"></a>

O provedor `curl` registra `http-client` / `veroscript.http.client` / `0.1.1` com um payload de fábrica `Http::Backend::IClientService*`. As fábricas são sem estado; o registro não inicia nenhuma E/S e rejeita configurações desconhecidas. A descoberta dinâmica usa `veroscript_extension_query`; o registro estático usa `veroscript_curl_query` / `Curl::QueryModule`. O Curl consome hooks opacos sem propriedade de prontidão de socket e temporizador e não tem dependência de cabeçalhos ou bibliotecas do Boost. Seu backend HTTPS segue a própria configuração TLS do curl. Mantenha os patches embutidos do curl, a implantação de dependências estáticas e os requisitos de bibliotecas de sistema Unix neste módulo; qualifique serviços ausentes/incompatíveis, leases e consumidores de SDK/pacote realocados com a compilação real.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/Developer/pt-BR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
