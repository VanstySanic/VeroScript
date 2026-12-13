# Image

## Usar o serviço

`Image::IService::Decode` produz RGBA8 sRGB compacto com alfa não pré-multiplicado; uma decodificação com falha preserva o resultado anterior. `Image::Validate` verifica dimensões e tamanho do buffer. `FDecodeOptions` tem padrão de 16.384 por dimensão, 16.777.216 pixels e 64 MiB de bytes de origem. O chamador é responsável pela busca de recursos, cache e upload para a GPU. Contrato: `image` / `veroscript.image` / `0.1.0`.

Um provedor como `stb` fornece o decodificador. Com Image Bindings registrado, use `VS::Image::Service::Create("stb").Load("image.png")` ou `Decode(bytes)`. Tamanhos e índices em script são `int64`; o adaptador de script aplica os limites padrão, inclusive antes de copiar uma string de origem acima do limite. Um leitor injetado resolve recursos; sem ele, caminhos de arquivo usam o diretório de trabalho do processo.

## SDK e integração

```cmake
find_package(VeroScriptImage 0.7.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::Image)
```

O SDK nativo pode ser usado sem o Core. Ligações de script e provedores nativos são opcionais e devem corresponder à compilação real do Core, à sua ABI pública e ao conjunto de ferramentas; apenas a correspondência da versão do produto não é suficiente. Instale as dependências nativas, bem como quaisquer componentes Bindings solicitados.

- [Image](index.md) · [Font](../../../../../VeroScriptFont/Resources/Docs/User/pt-BR/index.md)
- [GUI](../../../../../VeroScriptGui/Resources/Docs/User/pt-BR/index.md)

## Decodificação de SVG estático pelo host e imagens animadas limitadas (0.6.1)

- **Decodificação de SVG estático RGBA8 pelo host (`IMG-01`)**: Hosts podem fornecer um callback `FImageDecoder` personalizado (usado pelos caminhos `DecodeImage` de GUI/RmlUi) para rasterizar ativos SVG estáticos em RGBA8 sRGB com alfa não pré-multiplicado dentro dos limites de `FDecodeOptions`; retornar `false` com um erro vazio delega formatos não reconhecidos ao decodificador padrão de `IService`.
- **Decodificação animada limitada de múltiplos quadros (`IMG-02`)**: `IService::DecodeAnimated` decodifica imagens animadas em `FDecodedAnimatedImage` (`Width`, `Height`, `LoopCount`, `bAnimated`, `Frames` com RGBA8 + `DelayMilliseconds`), validado por `Image::ValidateAnimated` em relação a `FAnimatedDecodeOptions` (`FrameOptions`, `MaxFrames = 1024`, `MaxTotalBytes = 128 MiB`). Falhas preservam o parâmetro de saída; a GUI reproduz os quadros decodificados via `Gui::FAnimatedImagePlayer`.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/pt-BR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
