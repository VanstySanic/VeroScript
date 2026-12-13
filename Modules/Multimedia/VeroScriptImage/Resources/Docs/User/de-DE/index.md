# Image

## Dienst verwenden

`Image::IService::Decode` erzeugt dicht gepacktes Straight-Alpha-sRGB-RGBA8; eine fehlgeschlagene Decodierung bewahrt das vorherige Ergebnis. `Image::Validate` prüft Abmessungen und Puffergröße. `FDecodeOptions` verwendet standardmäßig 16.384 Pixel pro Dimension, 16.777.216 Pixel und 64 MiB Quellbytes. Der Aufrufer ist für Ressourcensuche, Caching und GPU-Upload verantwortlich. Vertrag: `image` / `veroscript.image` / `0.1.0`.

Ein Provider wie `stb` liefert den Decoder. Bei registrierten Image-Bindings verwenden Sie `VS::Image::Service::Create("stb").Load("image.png")` oder `Decode(bytes)`. Skriptgrößen und -indizes sind `int64`; der Skript-Adapter wendet die Standardgrenzen an, auch bevor ein übergroßer Quell-String kopiert wird. Ein injizierter Leser löst Ressourcen auf; ohne einen solchen beziehen sich Dateipfade auf das Arbeitsverzeichnis des Prozesses.

## SDK und Integration

```cmake
find_package(VeroScriptImage 0.7.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::Image)
```

Das native SDK ist ohne Core verwendbar. Skript-Bindings und native Provider sind optional und müssen zum konkreten Core-Build, zur öffentlichen ABI und zur Toolchain passen; eine übereinstimmende Produktversion allein genügt nicht. Installieren Sie die nativen Abhängigkeiten sowie alle angeforderten Bindings-Komponenten.

- [Image](index.md) · [Font](../../../../../VeroScriptFont/Resources/Docs/User/de-DE/index.md)
- [GUI](../../../../../VeroScriptGui/Resources/Docs/User/de-DE/index.md)

## Statische SVG-Host-Decodierung und begrenzte animierte Bilder (0.6.1)

- **Statische SVG-RGBA8-Host-Decodierung (`IMG-01`)**: Hosts können einen benutzerdefinierten `FImageDecoder`-Callback bereitstellen (verwendet von den `DecodeImage`-Pfaden in GUI/RmlUi), um statische SVG-Assets innerhalb der `FDecodeOptions`-Grenzen in Straight-Alpha-sRGB-RGBA8 zu rastern; die Rückgabe von `false` mit leerem Fehler delegiert nicht erkannte Formate an den Standard-`IService`-Decoder.
- **Begrenzte mehrbildige animierte Decodierung (`IMG-02`)**: `IService::DecodeAnimated` decodiert animierte Bilder in `FDecodedAnimatedImage` (`Width`, `Height`, `LoopCount`, `bAnimated`, `Frames` mit RGBA8 + `DelayMilliseconds`), validiert durch `Image::ValidateAnimated` gegen `FAnimatedDecodeOptions` (`FrameOptions`, `MaxFrames = 1024`, `MaxTotalBytes = 128 MiB`). Bei Fehlern bleibt der Ausgabeparameter unverändert; die GUI spielt decodierte Frames über `Gui::FAnimatedImagePlayer` ab.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/de-DE/index.md)

[en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
