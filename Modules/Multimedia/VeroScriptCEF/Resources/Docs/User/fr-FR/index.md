# CEF

## Utiliser le service

`VeroScript::Cef` fournit un service de navigateur Chromium Embedded Framework (CEF) hors écran (`cef` / `veroscript.cef` / `0.1.0`) sans fenêtre enfant native.

Appelez `FBrowserService::ProbeRuntime(Config)` pour vérifier la présence de l’exécutable auxiliaire et des ressources CEF, puis `Initialize(Config, Error)`, pilotez `DoMessageLoopWork()` (avec `OnScheduleMessagePumpWork` pour les réveils au repos) et créez des sessions `IBrowserSession` via `CreateSession(Options, Error)`. Les sessions livrent des trames `FPaintFrame` BGRA8 avec `DirtyRects` et `DeviceScaleFactor`, et prennent en charge navigation, redimensionnement, visibilité, focus, messagerie JS/C++ (`PostMessageToPage`, `ExecuteJavaScript`) et relais souris/molette/clavier.

## SDK et intégration

```cmake
find_package(VeroScriptCEF 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::CEF)
```

Nom du paquet : `vs-cef`. Activez avec `-DVEROSCRIPT_BUILD_CEF=ON` (`OFF` par défaut ; activé automatiquement si `VEROSCRIPT_BUILD_GUI_CEF=ON`) et indiquez `-DVEROSCRIPT_CEF_ROOT=<path>` vers une distribution binaire CEF isolée. Compile `VeroScript::CEF` et le sous-processus `VeroScriptCefHelper` (en copiant les binaires et `Resources/` CEF à côté de l’auxiliaire). Sans `VEROSCRIPT_CEF_ROOT`, un mode de repli diagnostique (`VEROSCRIPT_CEF_HAS_SDK=0`) est généré.

- [GUI CEF](../../../../../VeroScriptGuiCEF/Resources/Docs/User/fr-FR/index.md) · [WebView](../../../../../VeroScriptWebView/Resources/Docs/User/fr-FR/index.md)
- [GUI](../../../../../VeroScriptGui/Resources/Docs/User/fr-FR/index.md)

## Prise en charge des plateformes et licences

Prend en charge Windows (`Release/libcef.lib`), macOS (`Release/Chromium Embedded Framework.framework`) et Linux (`Release/libcef.so`). Le code VeroScript est sous licence MIT (`LICENSE`). CEF est distribué sous licence BSD 3-Clause et embarque Chromium ainsi que ses composants tiers ; toute distribution de binaires CEF doit inclure `LICENSE.txt` et les notices Chromium correspondantes (voir [`NOTICE.txt`](../../../../Resources/Licenses/NOTICE.txt)).

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/fr-FR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
