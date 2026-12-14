# GUI CEF

## Utiliser le service

`VeroScript::Gui::CefExt` fournit `FCefViewWidget` (`CefView`), intégrant un navigateur `VeroScript::Cef` hors écran dans l’arbre GUI via `FExternalTextureSurface` et `FPaintContext::DrawTexture` découpé.

Créez la vue avec `FCefViewWidget::Create(Host, Service, Options, Error)`, liez un périphérique graphique via `BindGraphicsDevice`, appelez `SyncLayoutToSession` et `Synchronize` sur le fil propriétaire et contrôlez la session avec `Navigate`, `Reload`, `StopLoad`, `GoBack`, `GoForward`, `Resize`, `SetHidden`, `SetFocus`, `PostMessageToPage` et `ExecuteJavaScript`. La fermeture d’une instance rejette proprement les trames tardives sans affecter les autres vues CEF. En script (`VeroScriptGuiCEF.vs`), utilisez `VS::Gui::Cef::CefView`.

## SDK et intégration

```cmake
find_package(VeroScriptGuiCEF 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::GuiCEF)
```

Nom du paquet : `vs-gui-cef`. Activez avec `-DVEROSCRIPT_BUILD_GUI=ON -DVEROSCRIPT_BUILD_GUI_CEF=ON` (`OFF` par défaut ; active automatiquement `VeroScriptCEF`). Dépend de `VeroScript::Gui`, `VeroScript::CEF` et `VeroScript::Graphics`, et compile le module dynamique `VeroScriptGuiCEFModule` (`VeroScript::GuiCEFModule`) pour `FGuiExtensionRegistry`.

- [CEF](../../../../../VeroScriptCEF/Resources/Docs/User/fr-FR/index.md) · [GUI WebView](../../../../../VeroScriptGuiWebView/Resources/Docs/User/fr-FR/index.md)
- [GUI](../../../../../VeroScriptGui/Resources/Docs/User/fr-FR/index.md)

## Prise en charge des plateformes et licences

Pris en charge sur Windows, macOS et Linux lorsque `VeroScriptGui` et `VeroScriptCEF` sont activés. Fournissez `-DVEROSCRIPT_CEF_ROOT=<path>` pour le rendu Chromium complet ; sinon `VeroScriptCEF` fonctionne en repli diagnostique. Code VeroScript sous licence MIT (`LICENSE`) ; les obligations CEF/Chromium s’appliquent via `VeroScriptCEF`.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/fr-FR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
