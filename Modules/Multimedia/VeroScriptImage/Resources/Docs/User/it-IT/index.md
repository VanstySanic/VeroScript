# Image

## Uso del servizio

`Image::IService::Decode` produce sRGB RGBA8 compatto con canale alfa non premoltiplicato; una decodifica fallita preserva il risultato precedente. `Image::Validate` verifica dimensioni e dimensione del buffer. `FDecodeOptions` usa come valori predefiniti 16.384 per dimensione, 16.777.216 pixel e 64 MiB di byte sorgente. Il chiamante detiene ricerca delle risorse, caching e caricamento su GPU. Contratto: `image` / `veroscript.image` / `0.1.0`.

Un provider come `stb` fornisce il decodificatore. Con i binding di Image registrati, usare `VS::Image::Service::Create("stb").Load("image.png")` o `Decode(bytes)`. Dimensioni e indici negli script sono `int64`; l’adattatore script applica i limiti predefiniti, anche prima di copiare una stringa sorgente sovradimensionata. Un lettore iniettato risolve le risorse; senza di esso, i percorsi file usano la directory di lavoro del processo.

## SDK e integrazione

```cmake
find_package(VeroScriptImage 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::Image)
```

L’SDK nativo è utilizzabile senza Core. Gli script binding e i provider nativi sono opzionali e devono corrispondere alla build effettiva di Core, all’ABI pubblica e alla toolchain; una versione prodotto corrispondente da sola non è sufficiente. Installare le dipendenze native oltre a tutti i componenti Bindings richiesti.

- [Image](index.md) · [Font](../../../../../VeroScriptFont/Resources/Docs/User/it-IT/index.md)
- [GUI](../../../../../VeroScriptGui/Resources/Docs/User/it-IT/index.md)

## Decodifica SVG statica lato host e immagini animate con limiti (0.6.1)

- **Decodifica SVG statica RGBA8 lato host (`IMG-01`)**: gli host possono fornire una callback `FImageDecoder` personalizzata (utilizzata dai percorsi `DecodeImage` di GUI/RmlUi) per rasterizzare asset SVG statici in sRGB RGBA8 con canale alfa non premoltiplicato entro i limiti di `FDecodeOptions`; restituire `false` con errore vuoto delega i formati non riconosciuti al decodificatore `IService` predefinito.
- **Decodifica animata multi-frame con limiti (`IMG-02`)**: `IService::DecodeAnimated` decodifica immagini animate in `FDecodedAnimatedImage` (`Width`, `Height`, `LoopCount`, `bAnimated`, `Frames` con RGBA8 + `DelayMilliseconds`), convalidato da `Image::ValidateAnimated` rispetto a `FAnimatedDecodeOptions` (`FrameOptions`, `MaxFrames = 1024`, `MaxTotalBytes = 128 MiB`). In caso di errore il parametro di output viene preservato; GUI riproduce i frame decodificati tramite `Gui::FAnimatedImagePlayer`.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/it-IT/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
