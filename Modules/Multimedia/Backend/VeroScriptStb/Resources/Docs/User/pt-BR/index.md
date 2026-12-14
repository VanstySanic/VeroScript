# Stb

Amostras binárias de PGM/PPM são normalizadas para RGBA8 usando `Maxval` (1–65535). Máximos inválidos ou amostras fora de 0–Maxval falham sem alterar a saída. A decodificação de faixa completa 255/65535 mantém seu comportamento anterior de quantização e ordem de bytes.

## Usar o serviço

`Stb::CreateImageService()` fornece `image/stb`. PNG, JPEG, BMP, TGA e os outros formatos habilitados do stb_image decodificam para RGBA8 sRGB com alfa não pré-multiplicado; GIF fornece seu primeiro quadro. A saída HDR/float está desabilitada. Linhas BMP de cima para baixo, ordem de bytes de PGM/PPM de 16 bits e PNG CgBI são normalizados para esse contrato. Falhas preservam a saída e limites explícitos de decodificação se aplicam.

Um serviço oferece suporte a chamadas concorrentes com saídas/erros separados e entrada imutável durante cada chamada. Compilações sem armazenamento local por thread no decodificador serializam a decodificação entre instâncias. Use as ligações de script de Image para `VS::Image`; o `VeroScriptStbModule` opcional fornece o provedor, não essa API de script. Instale Image, Stb e seus componentes Bindings aplicáveis juntos.

## SDK e integração

```cmake
find_package(VeroScriptStb 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::Stb)
```

O SDK nativo pode ser usado sem o Core. Ligações de script e provedores nativos são opcionais e devem corresponder à compilação real do Core, à sua ABI pública e ao conjunto de ferramentas; apenas a correspondência da versão do produto não é suficiente. Instale as dependências nativas, bem como quaisquer componentes Bindings solicitados.

- [Image](../../../../../../VeroScriptImage/Resources/Docs/User/pt-BR/index.md) · [Font](../../../../../../VeroScriptFont/Resources/Docs/User/pt-BR/index.md)
- [GUI](../../../../../../VeroScriptGui/Resources/Docs/User/pt-BR/index.md)

## Decodificação limitada de GIF animado (0.6.1)

`DecodeAnimated` decodifica imagens GIF de múltiplos quadros em `Image::FDecodedAnimatedImage` (quadros RGBA8 sRGB com alfa não pré-multiplicado, atrasos em milissegundos por quadro e contagem de repetições) enquanto impõe `FAnimatedDecodeOptions` (`MaxFrames`, `MaxTotalBytes` e `FrameOptions`). A função `Decode` de quadro único continua retornando o primeiro quadro do GIF.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/User/pt-BR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
