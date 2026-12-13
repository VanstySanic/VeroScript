# Manutenção do backend DataChannel

`VeroScriptDataChannel` mantém o transporte WebRTC e o registro do provedor `datachannel` para o [contrato P2P](../../../../../../VeroScriptP2P/Resources/Docs/Developer/pt-BR/index.md). Mantenha o tempo de vida do provedor separado do tempo de vida do peer e do canal. Preserve os limites de canais ativos, sinais e filas de recebimento ao alterar callbacks ou o encerramento. O provedor lê as configurações ICE das opções de cada peer.

Habilite `VEROSCRIPT_BUILD_DATACHANNEL` para a biblioteca compartilhada nativa. Isso também compila P2P e Network. A compilação usa a árvore fixada do libdatachannel e o OpenSSL 3.0 ou posterior, com suporte a mídia e WebSocket desabilitado no libdatachannel. Mantenha o inventário fixado, os patches e as licenças de dependências no pacote do provedor. Solicite o componente CMake `Bindings` para a compilação Core correspondente ao montar os bindings de script.

`VeroScriptP2PDirectTests` e `VeroScriptP2PTurnTests` cobrem loopback e retransmissão local. Mantenha as verificações de consumidores do SDK e de pacotes instalados na revisão de lançamento para exercitar o carregador real e o layout de dependências.

<!-- docs-navigation -->

---

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
