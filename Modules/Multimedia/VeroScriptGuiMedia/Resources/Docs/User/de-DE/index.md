# GUI Media

## Dienst verwenden

`VeroScript::Gui::MediaExt` stellt `FMediaPlayerWidget` (`MediaPlayer`) bereit, einen GUI-Mediaplayer, der eine Videofläche (`FExternalTextureSurface` + `FPaintContext::DrawTexture` mit `RequestFrame()`-Aufweckung), Wiedergabe-/Pause-Schaltfläche, Such-/Fortschrittsleiste, Zeitanzeige und Diagnosehinweise bei fehlendem Provider kombiniert.

Erstellen Sie Instanzen mit `FMediaPlayerWidget::Create(Host, Options, Error)`, binden Sie ein Grafikgerät über `BindGraphicsDevice`, treiben Sie `Synchronize` auf dem Owner-Thread an und steuern Sie die Wiedergabe über `Load`, `Play`, `Pause`, `TogglePlayPause`, `Seek`, `SeekNormalized` und `SetAspectRatioMode` (`Contain`, `Cover`, `Stretch`). Von der Anwendung besessene `Media::ISession`-Instanzen, die über `AttachExternalSession` angehängt wurden, spielen weiter, wenn das Widget entbunden oder ausgehängt wird. Importieren Sie in VeroScript-UI-Skripten (`VeroScriptGuiMedia.vs`) `VS::Gui::Media::MediaPlayer` und `VS::Gui::Media::AspectRatioMode`.

## SDK und Integration

```cmake
find_package(VeroScriptGuiMedia 0.7.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::GuiMedia)
```

Paketname: `vs-gui-media`. Aktivieren Sie das Modul mit `-DVEROSCRIPT_BUILD_GUI=ON -DVEROSCRIPT_BUILD_GUI_MEDIA=ON` (Standard `OFF`). Linkt `VeroScript::Gui`, `VeroScript::Media` und `VeroScript::Graphics` und bleibt linkunabhängig von konkreten Providern wie `VeroScriptMediaGStreamer`. Baut außerdem die dynamische GUI-Erweiterung `VeroScriptGuiMediaModule` (`VeroScript::GuiMediaModule`), die `veroscript_gui_extension_query` für `FGuiExtensionRegistry` exportiert.

- [Media](../../../../../VeroScriptMedia/Resources/Docs/User/de-DE/index.md) · [Media GStreamer](../../../../../Backend/VeroScriptMediaGStreamer/Resources/Docs/User/de-DE/index.md)
- [GUI](../../../../../VeroScriptGui/Resources/Docs/User/de-DE/index.md)

## Plattformunterstützung und Lizenzierung

Unterstützt auf Desktop-Plattformen, auf denen `VeroScriptGui` und `VeroScriptMedia` aktiviert sind (Windows, macOS, Linux). Die Wiedergabe erfordert einen registrierten `Media::IService`-Provider (wie `VeroScriptMediaGStreamer`) oder einen injizierten Dienst bzw. eine injizierte Sitzung; andernfalls rendert das Widget einen Diagnose-Platzhalter. Lizenziert unter der MIT-Lizenz (`LICENSE`).

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/de-DE/index.md)

[en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
