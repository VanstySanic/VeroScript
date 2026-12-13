# Manutenção do VeroScriptRmlUi

## Propriedade do código-fonte e verificação

Este módulo é responsável pelo adaptador de renderização, layout e entrada de GUI e por suas dependências incorporadas. Sua superfície pública é declarada em [`Public/VeroScriptRmlUi.h`](../../../../Public/VeroScriptRmlUi.h); suas entradas específicas do módulo estão em [`Resources/Tests`](../../../Tests).

Limites compartilhados de provedores, requisitos de recompilação, verificação e tratamento de recursos legais são mantidos em [Manutenção de Multimídia](../../../../../../../../Resources/Docs/Developer/pt-BR/multimedia.md).

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [Usuário](../../User/pt-BR/index.md)
- [Padrões](../../../../../../../../Resources/Docs/Standards/pt-BR/GENERAL.md)

A medição de texto usa caches de conteúdo limitados: as larguras incluem intervalos de parágrafo e linha, direção, idioma, espaçamento, kerning e a revisão da face de fallback; a análise de parágrafo também usa o serviço real de layout de texto como chave. Recriar um proprietário de parágrafo imutável não requer nova análise. O cache de largura por face é limitado a 1.024 entradas / 512 KiB, e a análise de parágrafo a 2.048 entradas / 8 MiB de texto. O layout completo de glifos, cursor de texto e seleção mantém o caminho normal de modelagem.

Contêineres verticais aninhados com altura automática usam fluxo em bloco com elementos de espaçamento privados para evitar medição intrínseca repetida em layouts flex aninhados. Filhos ocultos retêm espaço; filhos recolhidos e flutuantes não entram nesse fluxo. Layouts horizontais, em grade, com quebra de linha, divisores e de conteúdo editável mantêm seus caminhos especializados. Gradientes lineares afins de duas paradas podem usar cores de vértice; outros gradientes mantêm a rasterização. Passagens isoladas de máscara de recorte usam alvos temporários limitados e recorrem ao compositor geral quando o orçamento é insuficiente. Máscaras aninhadas, suaves e inversas mantêm a semântica source-over pré-multiplicada.

A análise de parágrafo mais recente permanece disponível durante sua medição, incluindo um único parágrafo maior que o orçamento LRU de texto; ela é substituída pela próxima análise de parágrafo ou liberada junto com os recursos de fonte.

<a id="native-provider-maintenance"></a>

O `VeroScriptRmlUiModule` opcional fornece o provedor nativo de GUI e deve corresponder à compilação de Core/Gui. Mantenha sincronizados os cabeçalhos RmlUi corrigidos localmente, a biblioteca compilada e o inventário de patches/avisos; não misture uma compilação do RmlUi do sistema com estes cabeçalhos de adaptador. O caminho de dados do SDK nativo não requer o provedor opcional de ligação com o Core. Font, layout de texto, Image e Graphics permanecem dependências selecionadas; o tempo de vida das instâncias de serviço e as falhas de atlas seguem o guia público do RmlUi. Preserve esses limites ao alterar caches de recursos ou sincronização.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/Developer/pt-BR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
