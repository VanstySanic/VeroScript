# Font

## Usar o serviço

`Font::IService` é proprietário dos bytes de fonte carregados por meio de suas faces; `IFace` fornece metadados, métricas, modelagem e rasterização. Posições modeladas usam unidades de pixel 26.6 com sinal e clusters mantêm os deslocamentos originais de bytes UTF-8. `FShapeOptions` tem padrão de 16 pixels, direção automática, kerning habilitado e todo o intervalo de bytes. Bitmaps contêm cobertura A8 ou RGBA8 sRGB pré-multiplicado, o que difere da saída de Image. Contrato: `font` / `veroscript.font` / `0.1.2`.

Passe um ITextLayoutService explícito como primeiro argumento para FTextLayout::Create(service, text, direction, error). Font é responsável pelas interfaces genéricas de serviço/análise; o FontBackend separado fornece CreateTextLayoutService() usando SheenBidi 3.0.0 / Unicode 17.0.0. Seu contrato de serviço é text-layout / veroscript.text-layout / 0.1.0. Preserve a instância do serviço na identidade do cache de layout; apenas o ID de backend não é suficiente.

`FTextLayout::Create(service, text, direction, error)` analisa texto lógico imutável por meio do serviço de layout selecionado explicitamente. `GetVisualRuns` aplica ordenação bidirecional específica da linha; uma linha deve permanecer em um único parágrafo e começar/terminar em limites UTF-8. `ShapeLine` retém o contexto ao redor e retorna clusters visuais e pontos de parada do cursor. O chamador continua selecionando quebras de linha e sendo proprietário de atlas/recursos de GPU. `ShapeWithFallback` retém as faces selecionadas. A fonte padrão Lato Latin é registrada como `Vero Sans`; escritas adicionais exigem fontes adequadas fornecidas. Scripts registrados usam `VS::Font::Service::Create("font-backend").LoadDefault()`; posições em script são em pixels.

## SDK e integração

```cmake
find_package(VeroScriptFont 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::Font)
```

O SDK nativo pode ser usado sem o Core. Ligações de script e provedores nativos são opcionais e devem corresponder à compilação real do Core, à sua ABI pública e ao conjunto de ferramentas; apenas a correspondência da versão do produto não é suficiente. Instale as dependências nativas, bem como quaisquer componentes Bindings solicitados.

- [Image](../../../../../VeroScriptImage/Resources/Docs/User/pt-BR/index.md) · [Font](index.md)
- [GUI](../../../../../VeroScriptGui/Resources/Docs/User/pt-BR/index.md)

ShapeLine aplica espaçamento entre letras uma vez no último glifo de cada cluster visível; métricas de glifo retornadas mantêm seus avanços originais. Um X de cursor é um ponto final lógico da caneta, não uma borda visual da caixa delimitadora. Espaçamento negativo pode posicionar esse ponto final dentro do envelope visual de um cluster.

<a id="font-layout-boundaries"></a>

A direção automática de parágrafo usa seu primeiro caractere forte; esquerda-para-direita/direita-para-esquerda explícita fixa a direção base. Trechos visuais de linha seguem UAX #9 L1/L2 após a quebra de linha. `FTextLine` expõe glifos em ordem visual, intervalos lógicos de cluster em bytes e pontos de parada do cursor; um limite de direção pode ter duas posições de cursor selecionadas por afinidade. Clusters invisíveis somente de formatação retêm pontos finais lógicos do cursor sem glifos nem espaçamento. Mantenha texto e deslocamentos da área de transferência em ordem lógica. Embora `VeroScriptFontGrapheme.h` forneça consultas de limite de grafema UAX #29 em O(1) (`FONT-01`), cursores internos precisos em ligaduras, quebra de linha e alinhamento permanecem responsabilidades do host.

## Limites locais de grafema em O(1) e avisos do Unicode 17.0.0 (0.6.1)

- **Consultas locais de grafema UAX #29 em O(1) (`FONT-01`)**: `VeroScriptFontGrapheme.h` expõe `kGraphemeUnicodeVersion` (`"17.0.0"`), `FindGraphemeBoundaries`, `IsGraphemeBoundary`, `NextGraphemeBoundary`, `PrevGraphemeBoundary` e `SnapToGraphemeBoundary` usando janelas locais de contexto para trás/frente para que consultas individuais de cursor/edição permaneçam O(1) em textos grandes (até 1 MiB). Para consultas repetidas em um snapshot UTF-8 fixo, `FGraphemeBoundaryIndex` pré-calcula os limites para buscas em O(log N).
- **Avisos de direitos autorais e licença do Unicode 17.0.0 (`REL-02`)**: Arquivos-fonte e arquivos binários do SDK de Font contendo as tabelas de grafemas geradas do Unicode 17.0.0 incluem o aviso completo de direitos autorais e licença do Unicode.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/pt-BR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
