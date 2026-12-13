# Manutenção do frontend P2P

`VeroScriptP2P.h` define o contrato C++ independente de provedor. O serviço `p2p` usa `veroscript.p2p.data-transport` versão `0.1.1`. Trate isso independentemente da versão do módulo. `CreatePeer` retém o provedor e serializa operações do peer. Canais retornados retêm seu próprio lease de provedor. Construa o transporte substituto antes de fechar o antigo ao reiniciar.

Habilite `VEROSCRIPT_BUILD_P2P` para compilar o frontend. O [provedor DataChannel](../../../../../Backend/VeroScriptDataChannel/Resources/Docs/Developer/pt-BR/index.md) o habilita como dependência e registra o transporte separadamente. Com `VEROSCRIPT_NETWORK_BUILD_BINDINGS` habilitado, solicite o componente CMake `Bindings` com a compilação Core correspondente. Mantenha `p2p.binding` e seu argumento `{0}` em todos os recursos de idioma em `Resources/Localization`.

As verificações de pacote de módulo e consumidor de SDK usam `Resources/Tests/PeerExchange.vs` para cobrir seleção automática e explícita de backend, troca de texto e binário e fechamento de canal. Consulte o [guia de manutenção de Network](../../../../../VeroScriptNetwork/Resources/Docs/Developer/pt-BR/index.md) para registro compartilhado de provedores e recursos.

<!-- docs-navigation -->

---

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
