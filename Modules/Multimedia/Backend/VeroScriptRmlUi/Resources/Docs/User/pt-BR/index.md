# RmlUi

## Usar o serviço

`RmlUi::CreateBackend` adapta árvores de GUI ao renderizador de Graphics. Um host nativo fornece serviços de fonte e de layout de texto, além de Image, a menos que forneça um decodificador para imagens carregadas. A renderização toma emprestado um dispositivo e exatamente um alvo de superfície/textura; o modo explícito somente de layout não exige nenhum alvo de renderização. Sincronize e atualize com sucesso antes de renderizar. O serviço de GUI `gui` / `veroscript.gui` usa a versão de interface da compilação de Gui.

O adaptador oferece suporte a layout tipado, texto, controles básicos, entrada e às capacidades de composição de Graphics que ele relata. ML/CSS usam o frontend de GUI, não CSS arbitrário de navegador nem RML nativo. Feche o backend em sua thread proprietária e colete o descarte adiado antes de fechar recursos emprestados. Uma limpeza com falha retém os recursos para nova tentativa. As capacidades e limites de layout/renderizador/fonte fazem parte dos provedores nativos selecionados; instalar um plugin de editor não os fornece.

## SDK e integração

Para um projeto CMake desktop, aponte o CMake para um conjunto correspondente de SDKs instalados do RmlUi e de Gui. Para uma atualização a partir do código-fonte, recompile o RmlUi e suas dependências em relação ao SDK selecionado.

```cmake
find_package(VeroScriptRmlUi CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::RmlUi)
```

- [Image](../../../../../../VeroScriptImage/Resources/Docs/User/pt-BR/index.md) · [Font](../../../../../../VeroScriptFont/Resources/Docs/User/pt-BR/index.md)
- [GUI](../../../../../../VeroScriptGui/Resources/Docs/User/pt-BR/index.md)

<a id="composition-resources"></a>

## Composição e limites de recursos

O RmlUi oferece suporte a máscaras aninhadas/inversas, capturas de camada, opacidade, brilho, contraste, inversão, escala de cinza, saturação, sépia, rotação de matiz, desfoque e sombra projetada. Máscaras e filtros exigem suporte de composição em Graphics; operações sem suporte relatam erros. O sigma de desfoque é de no máximo 64 pixels e o sigma de sombra projetada é de no máximo 64/3 pixels. Gradientes são rasterizados uma vez por geometria em texturas em cache, limitadas a 8192 por dimensão e 16.777.216 pixels.

Identidades de recursos carregados são imutáveis. Imagens ausentes ou inválidas produzem erros de atualização/renderização; use uma nova identidade ou recrie o contexto após substituir bytes com falha. A entrada de imagem é limitada a 64 MiB, imagens decodificadas a 16.384 por dimensão e 16.777.216 pixels, e dados de fontes personalizadas retidos a 128 MiB no total. O leitor padrão `ReadGuiResourceFile` também limita cada arquivo a 64 MiB; um leitor personalizado não remove os limites de imagem nem o limite total de fontes. Configure os leitores antes de as texturas estarem em uso.

<a id="font-atlas-and-services"></a>

As texturas de atlas de fontes têm 1024 × 1024 pixels; glifos/efeitos devem caber incluindo o preenchimento de empacotamento. Uma falha relata `rmlui.font_atlas_failed` e permanece marcada como pendente para que novas tentativas também a relatem, em vez de descartar texto silenciosamente. Contextos ativos do RmlUi compartilham o registro de fontes e devem usar as mesmas instâncias de serviço de fonte e de layout de texto; apenas IDs de backend iguais não são suficientes. Instâncias diferentes podem ser selecionadas depois que todos os contextos forem fechados. Forneça esses recursos por meio de `RmlUi::FOptions` ou das opções do backend de GUI; não os substitua enquanto houver contextos ativos.

## Atualizações de renderização, imagem e licenciamento da 0.6.1

- **Texturas externas e formatos de imagem (`GUI-29`, `IMG-01/02`)**: O RmlUi renderiza malhas `Graphics::ITexture` de propriedade do chamador/extensão enviadas via `FPaintContext::DrawTexture`, consome imagens SVG estáticas decodificadas pelo host em RGBA8 via `FImageDecoder` e controla a exibição de GIF animado com múltiplos quadros por meio da reprodução controlada por inatividade de `FAnimatedImagePlayer`.
- **Transformações 2D, inspeção e avisos (`GUI-17`, `GUI-25`, `REL-02`)**: Animações de transformação 2D participam do teste de colisão inverso; `gui-preview --inspect` captura snapshots somente leitura de layout/foco/estilo; o SDK do RmlUi e os arquivos `vs-rmlui` incluem o aviso completo de direitos autorais e licença do Unicode 17.0.0 que acompanha as tabelas de grafemas incorporadas.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/User/pt-BR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
