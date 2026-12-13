# VeroScriptGraphics

Consulte [VeroScriptSdl3](../../../../../Backend/VeroScriptSdl3/Resources/Docs/Developer/pt-BR/index.md#provider-boundary).

## Compilação de contrato nativo

Execute estes comandos a partir da raiz do repositório para compilar os contratos públicos sem adaptadores de script. Executar scripts também exige um provedor e um host que registre os adaptadores RegisterScriptBindings correspondentes com o Core compatível.

```sh
cmake -S . -B build/visual-contracts -DVEROSCRIPT_BUILD_PLATFORM=ON -DVEROSCRIPT_BUILD_GRAPHICS=ON -DVEROSCRIPT_VISUAL_SCRIPT_BINDINGS=OFF
cmake --build build/visual-contracts --config Release --target VeroScriptPlatform VeroScriptGraphics
```

## Manutenção e verificação

[SDL3](../../../../../Backend/VeroScriptSdl3/Resources/Docs/Developer/pt-BR/index.md)

[README](../../../../README.md) · [Usuário](../../User/pt-BR/index.md)

## Escopos opcionais de submissão nativa

IRenderSubmission2D é uma interface nativa opcional, consultada a partir de IRenderer2D com dynamic_cast; ela não altera a vtable existente do renderizador nem a API de script. SDL_GPU oferece suporte a ela e o módulo SDL3 a encaminha. BeginSubmission rejeita aninhamento; EndSubmission submete passagens consecutivas nesse renderizador. CancelSubmission é idempotente e também deve ser usado em caso de falha ou exceções. Todas as chamadas permanecem na thread proprietária, e os recursos permanecem abertos até o fim do escopo. Encerre o escopo antes que outro renderizador consuma sua saída. Durante um escopo, bPresented de RenderSurface relata aquisição de imagem; um EndSubmission bem-sucedido confirma a submissão, não a conclusão na GPU nem a exibição. O cancelamento após adquirir uma imagem do swapchain ainda segue as regras obrigatórias de submissão do provedor.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/Developer/pt-BR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
