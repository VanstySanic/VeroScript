# RmlUi

## Dienst verwenden

`RmlUi::CreateBackend` passt GUI-Bäume an den Graphics-Renderer an. Ein nativer Host stellt sowohl Font- als auch Text-Layout-Dienste bereit sowie Image, sofern er keinen eigenen Decoder für geladene Bilder liefert. Das Rendering leiht ein Gerät und genau ein Surface-/Texturziel aus; der explizite reine Layout-Modus benötigt kein Rendering-Ziel. Synchronisieren und aktualisieren Sie vor dem Rendern erfolgreich. Der GUI-Dienst `gui` / `veroscript.gui` verwendet die Schnittstellenversion des Gui-Builds.

Der Adapter unterstützt typisiertes Layout, Text, Basiskontrollen, Eingaben sowie die von Graphics gemeldeten Kompositionsfähigkeiten. ML/CSS verwenden das GUI-Frontend, kein beliebiges Browser-CSS oder natives RML. Schließen Sie das Backend auf seinem Owner-Thread und verarbeiten Sie die verzögerte Freigabe (Deferred Retirement), bevor Sie ausgeliehene Ressourcen schließen. Bei fehlgeschlagener Bereinigung bleiben Ressourcen für einen erneuten Versuch erhalten. Fähigkeiten und Grenzen von Layout, Renderer und Schriftarten sind Bestandteil der gewählten nativen Provider; die Installation eines Editor-Plugins stellt diese nicht bereit.

## SDK und Integration

Richten Sie CMake für ein Desktop-CMake-Projekt auf einen zusammenpassenden Satz installierter RmlUi- und Gui-SDKs aus. Bei einem Quellcode-Upgrade bauen Sie RmlUi und seine Abhängigkeiten gegen das gewählte SDK neu.

```cmake
find_package(VeroScriptRmlUi CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::RmlUi)
```

- [Image](../../../../../../VeroScriptImage/Resources/Docs/User/de-DE/index.md) · [Font](../../../../../../VeroScriptFont/Resources/Docs/User/de-DE/index.md)
- [GUI](../../../../../../VeroScriptGui/Resources/Docs/User/de-DE/index.md)

<a id="composition-resources"></a>

## Komposition und Ressourcengrenzen

RmlUi unterstützt verschachtelte und invertierte Masken, Layer-Erfassungen, Deckkraft, Helligkeit, Kontrast, Invertierung, Graustufen, Sättigung, Sepia, Farbtondrehung, Weichzeichner und Schlagschatten. Masken und Filter erfordern Kompositionsunterstützung durch Graphics; nicht unterstützte Operationen melden Fehler. Der Weichzeichner-Sigma-Wert beträgt höchstens 64 Pixel und der Schlagschatten-Sigma-Wert höchstens 64/3 Pixel. Farbverläufe werden einmal pro Geometrie in zwischengespeicherte Texturen gerastert und sind auf 8192 Pixel pro Dimension sowie 16.777.216 Pixel begrenzt.

Geladene Ressourcenidentitäten sind unveränderlich. Fehlende oder ungültige Bilder führen zu Update-/Render-Fehlern; verwenden Sie eine neue Identität oder erstellen Sie den Kontext nach dem Ersetzen fehlerhafter Bytes neu. Bildeingaben sind auf 64 MiB begrenzt, decodierte Bilder auf 16.384 Pixel pro Dimension und 16.777.216 Pixel, und gehaltene benutzerdefinierte Schriftdaten insgesamt auf 128 MiB. Der Standardleser `ReadGuiResourceFile` begrenzt jede Datei ebenfalls auf 64 MiB; ein benutzerdefinierter Leser hebt die Bild- oder Gesamtschriftgrenzen nicht auf. Konfigurieren Sie Leser, bevor Texturen verwendet werden.

<a id="font-atlas-and-services"></a>

Font-Atlas-Texturen sind 1024 × 1024 Pixel groß; Glyphen und Effekte müssen einschließlich Packing-Abstand hineinpassen. Ein Fehler meldet `rmlui.font_atlas_failed` und bleibt als geändert markiert, sodass auch erneute Versuche den Fehler melden, statt Text stillschweigend zu verwerfen. Aktive RmlUi-Kontexte teilen sich die Font-Registry und müssen dieselben Instanzen der Font- und Text-Layout-Dienste verwenden; identische Backend-IDs allein genügen nicht. Andere Instanzen können gewählt werden, sobald alle Kontexte geschlossen sind. Stellen Sie diese Ressourcen über `RmlUi::FOptions` oder die GUI-Backend-Optionen bereit; ersetzen Sie sie nicht, solange Kontexte aktiv sind.

## Neuerungen bei Rendering, Bildern und Lizenzierung in 0.6.1

- **Externe Texturen und Bildformate (`GUI-29`, `IMG-01/02`)**: RmlUi rendert vom Aufrufer oder von Erweiterungen besessene `Graphics::ITexture`-Meshes, die über `FPaintContext::DrawTexture` eingereicht werden, verarbeitet vom Host über `FImageDecoder` decodierte statische SVG-RGBA8-Bilder und steuert die Wiedergabe mehrbildiger animierter GIFs über `FAnimatedImagePlayer` mit leerlaufgesteuerter Wiedergabe.
- **2D-Transformationen, Inspektion und Hinweise (`GUI-17`, `GUI-25`, `REL-02`)**: 2D-Transformationsanimationen nehmen am inversen Hit-Testing teil; `gui-preview --inspect` erfasst schreibgeschützte Layout-, Fokus- und Stil-Snapshots; das RmlUi-SDK und die `vs-rmlui`-Archive liefern den vollständigen Unicode-17.0.0-Copyright- und Lizenzhinweis zu den eingebetteten Graphem-Tabellen mit.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/User/de-DE/index.md)

[en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
