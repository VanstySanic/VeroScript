# Stb

I campioni PGM/PPM binari vengono normalizzati in RGBA8 utilizzando `Maxval` (1–65535). Valori massimi non validi o campioni esterni a 0–`Maxval` falliscono senza modificare l’output. La decodifica a gamma completa 255/65535 mantiene il precedente comportamento di quantizzazione e ordine dei byte.

## Uso del servizio

`Stb::CreateImageService()` fornisce `image/stb`. PNG, JPEG, BMP, TGA e gli altri formati `stb_image` abilitati vengono decodificati in sRGB RGBA8 con canale alfa non premoltiplicato; GIF fornisce il suo primo frame. L’output HDR/float è disabilitato. Le righe BMP top-down, l’ordine dei byte PGM/PPM a 16 bit e i PNG CgBI vengono normalizzati secondo tale contratto. In caso di errore l’output viene preservato e si applicano limiti espliciti di decodifica.

Un servizio supporta chiamate concorrenti con output/errori separati e input immutabile durante ciascuna chiamata. Le build senza thread-local storage del decodificatore serializzano la decodifica tra le istanze. Usare i binding script di Image per `VS::Image`; il modulo opzionale `VeroScriptStbModule` fornisce il provider, non tale API script. Installare insieme Image, Stb e i relativi componenti Bindings applicabili.

## SDK e integrazione

```cmake
find_package(VeroScriptStb 0.7.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::Stb)
```

L’SDK nativo è utilizzabile senza Core. Gli script binding e i provider nativi sono opzionali e devono corrispondere alla build effettiva di Core, all’ABI pubblica e alla toolchain; una versione prodotto corrispondente da sola non è sufficiente. Installare le dipendenze native oltre a tutti i componenti Bindings richiesti.

- [Image](../../../../../../VeroScriptImage/Resources/Docs/User/it-IT/index.md) · [Font](../../../../../../VeroScriptFont/Resources/Docs/User/it-IT/index.md)
- [GUI](../../../../../../VeroScriptGui/Resources/Docs/User/it-IT/index.md)

## Decodifica GIF animata con limiti (0.6.1)

`DecodeAnimated` decodifica immagini GIF multi-frame in `Image::FDecodedAnimatedImage` (frame sRGB RGBA8 con canale alfa non premoltiplicato, ritardi per frame in millisecondi e conteggio dei cicli) applicando `FAnimatedDecodeOptions` (`MaxFrames`, `MaxTotalBytes` e `FrameOptions`). La chiamata `Decode` a singolo frame continua a restituire il primo frame GIF.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/User/it-IT/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
