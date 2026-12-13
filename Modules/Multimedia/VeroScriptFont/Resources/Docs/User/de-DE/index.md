# Font

## Dienst verwenden

`Font::IService` besitzt geladene Schriftbytes über seine Faces; `IFace` bietet Metadaten, Metriken, Shaping und Rasterung. Geformte Positionen verwenden vorzeichenbehaftete 26.6-Pixeleinheiten, und Cluster behalten die ursprünglichen UTF-8-Byte-Offsets bei. `FShapeOptions` nutzt standardmäßig 16 Pixel, automatische Schreibrichtung, aktiviertes Kerning und den gesamten Bytebereich. Bitmaps enthalten A8-Deckung oder vormultipliziertes sRGB-RGBA8, was sich von der Image-Ausgabe unterscheidet. Vertrag: `font` / `veroscript.font` / `0.1.2`.

Übergeben Sie einen expliziten `ITextLayoutService` als erstes Argument an `FTextLayout::Create(service, text, direction, error)`. Font besitzt die generischen Dienst- und Analyseschnittstellen; das separate FontBackend liefert `CreateTextLayoutService()` mit SheenBidi 3.0.0 / Unicode 17.0.0. Sein Dienstvertrag lautet `text-layout` / `veroscript.text-layout` / `0.1.0`. Behalten Sie die Dienstinstanz in der Identität des Layout-Caches bei; die Backend-ID allein genügt nicht.

`FTextLayout::Create(service, text, direction, error)` analysiert unveränderlichen logischen Text über den explizit gewählten Layout-Dienst. `GetVisualRuns` wendet eine zeilenspezifische bidirektionale Sortierung an; eine Zeile muss innerhalb eines Absatzes bleiben und an UTF-8-Grenzen beginnen sowie enden. `ShapeLine` behält den umgebenden Kontext bei und liefert visuelle Cluster sowie Caret-Positionen. Der Aufrufer wählt weiterhin Zeilenumbrüche aus und besitzt Atlanten sowie GPU-Ressourcen. `ShapeWithFallback` behält ausgewählte Faces bei. Die Standardschriftart Lato Latin ist als `Vero Sans` registriert; weitere Schriftsysteme erfordern geeignete bereitgestellte Schriftarten. Registrierte Skripte verwenden `VS::Font::Service::Create("font-backend").LoadDefault()`; Skriptpositionen sind in Pixeln angegeben.

## SDK und Integration

```cmake
find_package(VeroScriptFont 0.7.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::Font)
```

Das native SDK ist ohne Core verwendbar. Skript-Bindings und native Provider sind optional und müssen zum konkreten Core-Build, zur öffentlichen ABI und zur Toolchain passen; eine übereinstimmende Produktversion allein genügt nicht. Installieren Sie die nativen Abhängigkeiten sowie alle angeforderten Bindings-Komponenten.

- [Image](../../../../../VeroScriptImage/Resources/Docs/User/de-DE/index.md) · [Font](index.md)
- [GUI](../../../../../VeroScriptGui/Resources/Docs/User/de-DE/index.md)

`ShapeLine` wendet den Zeichenabstand einmal am letzten Glyphen jedes sichtbaren Clusters an; zurückgegebene Glyphenmetriken behalten ihre ursprünglichen Vorschubwerte. Eine Caret-X-Position ist ein logischer Stift-Endpunkt, keine visuelle Begrenzungsbox-Kante. Negativer Zeichenabstand kann diesen Endpunkt innerhalb der visuellen Hülle eines Clusters platzieren.

<a id="font-layout-boundaries"></a>

Die automatische Absatzrichtung verwendet ihr erstes starkes Zeichen; explizites Links-nach-rechts oder Rechts-nach-links legt die Basisrichtung fest. Visuelle Zeilen-Runs folgen nach dem Umbruch UAX #9 L1/L2. `FTextLine` stellt Glyphen in visueller Reihenfolge, logische Byte-Cluster-Bereiche und Caret-Haltepunkte bereit; eine Richtungsgrenze kann zwei über Affinität ausgewählte Caret-Positionen besitzen. Unsichtbare reine Format-Cluster behalten logische Caret-Endpunkte ohne Glyphen oder Abstand bei. Halten Sie Zwischenablagentext und Offsets logisch. Während `VeroScriptFontGrapheme.h` O(1)-UAX-#29-Graphemgrenzenabfragen (`FONT-01`) bereitstellt, bleiben präzise Carets innerhalb von Ligaturen, Zeilenumbruch und Ausrichtung Aufgaben des Hosts.

## Lokale O(1)-Graphemgrenzen und Unicode-17.0.0-Hinweise (0.6.1)

- **Lokale O(1)-UAX-#29-Graphemabfragen (`FONT-01`)**: `VeroScriptFontGrapheme.h` stellt `kGraphemeUnicodeVersion` (`"17.0.0"`), `FindGraphemeBoundaries`, `IsGraphemeBoundary`, `NextGraphemeBoundary`, `PrevGraphemeBoundary` und `SnapToGraphemeBoundary` mit lokalen Rückwärts-/Vorwärts-Kontextfenstern bereit, sodass einzelne Cursor- und Bearbeitungsabfragen auch bei großen Texten (bis zu 1 MiB) in O(1) laufen. Für wiederholte Abfragen gegen einen festen UTF-8-Snapshot berechnet `FGraphemeBoundaryIndex` Grenzen für O(log N)-Nachschläge vor.
- **Unicode-17.0.0-Copyright- und Lizenzhinweise (`REL-02`)**: Quellarchive und binäre Font-SDK-Archive, die die generierten Unicode-17.0.0-Graphemtabellen enthalten, liefern den vollständigen Unicode-Copyright- und Lizenzhinweis mit.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/de-DE/index.md)

[en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
