# VeroScriptBoost

O Boost mantém o Asio/Beast, a integração com OpenSSL e `Private/Runtime` (`VeroScriptBoostRuntime`). Mantenha essas implementações concretas e os inventários de código-fonte de terceiros neste módulo; o SDK de frontend permanece independente desses tipos.

A propriedade compartilhada de contexto/operação, a composição do registro, os limites do SDK e as opções de compilação são mantidos em [Network](../../../../../../VeroScriptNetwork/Resources/Docs/Developer/pt-BR/index.md).

[CMakeLists.txt](../../../../CMakeLists.txt) · [README](../../../../README.md) · [Usuário](../../User/pt-BR/index.md)

<a id="provider-registration"></a>

O provedor `boost` registra `network` (`veroscript.network`), além de `http-server` (`veroscript.http.server`) e `websocket-client` / `websocket-server` (`veroscript.websocket`) quando esses alvos de protocolo estão habilitados. Esses contratos usam a versão `0.1.1`. Os payloads de fábrica são, respectivamente, `Network::Backend::IService*`, `Http::Backend::IServerService*` e `WebSocket::Backend::IService*`. As fábricas são sem estado, o registro não inicia nenhuma E/S e configurações desconhecidas são rejeitadas. A descoberta dinâmica usa `veroscript_extension_query`; o registro estático usa `veroscript_boost_query` / `Boost::QueryModule`. Somente o Boost possui `VeroScriptBoostRuntime`; frontends e Curl não devem instalar uma segunda cópia. Qualifique metadados de protocolo habilitados/desabilitados, leases e consumidores realocados com as identidades correspondentes de foundation/Core.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/Developer/pt-BR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
