# HTTP: Propriedade de código-fonte

O Http mantém os contratos de fachada de requisição/resposta e cliente/servidor, os bindings de protocolo e sua configuração de pacote. Seus hooks em `Internal/` conectam os provedores de cliente Curl e de servidor Boost; os contratos de transporte compartilhados permanecem em Network.

A propriedade compartilhada de contexto/operação, a composição do registro, os limites do SDK e as opções de compilação são mantidos em [Network](../../../../../VeroScriptNetwork/Resources/Docs/Developer/pt-BR/index.md).

[CMakeLists.txt](../../../../CMakeLists.txt) · [README](../../../../README.md) · [Usuário](../../User/pt-BR/index.md)

<!-- docs-navigation -->

---

[Usuário](../../User/pt-BR/index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/pt-BR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
