# GUI Media

## Utiliser le service

`VeroScript::Gui::MediaExt` fournit `FMediaPlayerWidget` (`MediaPlayer`), un lecteur multimédia GUI combinant une surface vidéo (`FExternalTextureSurface` + `FPaintContext::DrawTexture` avec réveil `RequestFrame()`), un bouton lecture/pause, une barre de progression, l’affichage du temps et un diagnostic en cas de fournisseur absent.

Créez le composant avec `FMediaPlayerWidget::Create(Host, Options, Error)`, liez un périphérique graphique avec `BindGraphicsDevice`, appelez `Synchronize` sur le fil propriétaire et pilotez la lecture via `Load`, `Play`, `Pause`, `TogglePlayPause`, `Seek`, `SeekNormalized` et `SetAspectRatioMode` (`Contain`, `Cover`, `Stretch`). Une `Media::ISession` externe attachée par `AttachExternalSession` continue sa lecture lorsque la vue est détachée. En script (`VeroScriptGuiMedia.vs`), utilisez `VS::Gui::Media::MediaPlayer` et `VS::Gui::Media::AspectRatioMode`.

## SDK et intégration

```cmake
find_package(VeroScriptGuiMedia 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::GuiMedia)
```

Nom du paquet : `vs-gui-media`. Activez avec `-DVEROSCRIPT_BUILD_GUI=ON -DVEROSCRIPT_BUILD_GUI_MEDIA=ON` (`OFF` par défaut). Dépend de `VeroScript::Gui`, `VeroScript::Media` et `VeroScript::Graphics`, sans liaison directe avec un fournisseur tel que `VeroScriptMediaGStreamer`. Compile également le module dynamique `VeroScriptGuiMediaModule` (`VeroScript::GuiMediaModule`) exportant `veroscript_gui_extension_query` pour `FGuiExtensionRegistry`.

- [Media](../../../../../VeroScriptMedia/Resources/Docs/User/fr-FR/index.md) · [Media GStreamer](../../../../../Backend/VeroScriptMediaGStreamer/Resources/Docs/User/fr-FR/index.md)
- [GUI](../../../../../VeroScriptGui/Resources/Docs/User/fr-FR/index.md)

## Prise en charge des plateformes et licences

Pris en charge sur les plateformes de bureau disposant de `VeroScriptGui` et `VeroScriptMedia` (Windows, macOS, Linux). La lecture nécessite un fournisseur `Media::IService` enregistré ou injecté ; à défaut, le widget affiche un état diagnostique. Distribué sous licence MIT (`LICENSE`).

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/fr-FR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
