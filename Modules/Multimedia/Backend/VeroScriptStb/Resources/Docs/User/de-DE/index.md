# Stb

Binäre PGM-/PPM-Abtastwerte werden mithilfe von `Maxval` (1–65535) auf RGBA8 normalisiert. Ungültige Maximalwerte oder Abtastwerte außerhalb von 0–Maxval schlagen fehl, ohne die Ausgabe zu verändern. Die Vollbereichs-Decodierung (255/65535) behält ihr bisheriges Quantisierungs- und Byte-Reihenfolge-Verhalten bei.

## Dienst verwenden

`Stb::CreateImageService()` stellt `image/stb` bereit. PNG, JPEG, BMP, TGA und die übrigen aktivierten stb_image-Formate werden in sRGB-RGBA8 mit nicht-vormultipliziertem Alpha (Straight Alpha) decodiert; GIF liefert sein erstes Einzelbild. HDR-/Float-Ausgabe ist deaktiviert. Top-Down-BMP-Zeilen, 16-Bit-PGM-/PPM-Byte-Reihenfolge und CgBI-PNG werden auf diesen Vertrag normalisiert. Bei Fehlern bleibt die Ausgabe unverändert, und explizite Decodierungsgrenzen werden durchgesetzt.

Ein Dienst unterstützt nebenläufige Aufrufe mit getrennten Ausgaben/Fehlern und unveränderlichen Eingaben während jedes Aufrufs. Builds ohne Thread-Local-Storage für den Decoder serialisieren die Decodierung über Instanzen hinweg. Verwenden Sie die Image-Skript-Bindings für `VS::Image`; das optionale `VeroScriptStbModule` liefert den Provider, nicht diese Skript-API. Installieren Sie Image, Stb und deren zugehörige Bindings-Komponenten gemeinsam.

## SDK und Integration

```cmake
find_package(VeroScriptStb 0.7.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::Stb)
```

Das native SDK ist ohne Core verwendbar. Skript-Bindings und native Provider sind optional und müssen zum konkreten Core-Build, zur öffentlichen ABI und zur Toolchain passen; eine übereinstimmende Produktversion allein genügt nicht. Installieren Sie die nativen Abhängigkeiten sowie alle angeforderten Bindings-Komponenten.

- [Image](../../../../../../VeroScriptImage/Resources/Docs/User/de-DE/index.md) · [Font](../../../../../../VeroScriptFont/Resources/Docs/User/de-DE/index.md)
- [GUI](../../../../../../VeroScriptGui/Resources/Docs/User/de-DE/index.md)

## Begrenzte Decodierung animierter GIFs (0.6.1)

`DecodeAnimated` decodiert mehrbildige GIF-Bilder in `Image::FDecodedAnimatedImage` (Straight-Alpha-sRGB-RGBA8-Frames mit Verzögerungszeiten in Millisekunden pro Frame und Wiederholungszahl) und setzt dabei `FAnimatedDecodeOptions` (`MaxFrames`, `MaxTotalBytes` und `FrameOptions`) durch. Das Einzelbild-`Decode` liefert weiterhin das erste GIF-Frame zurück.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/User/de-DE/index.md)

[en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
