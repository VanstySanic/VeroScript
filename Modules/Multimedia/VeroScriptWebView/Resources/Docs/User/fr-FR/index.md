# WebView

## Utiliser le service

`VeroScript::WebView` définit le contrat de service WebView natif indépendant du moteur (`webview` / `veroscript.webview` / `0.1.0`). L’hôte sélectionne un fournisseur via `WebView::GetGlobalProviderRegistry()` et attache les sessions à un parent natif (`FNativeParentHost` avec `EHostHandleKind::Win32Hwnd`, `CocoaNSView` ou `GtkWidget`).

`ISession` couvre `Navigate`, `Reload`, `Stop`, `GoBack`, `GoForward`, `PostMessageToPage`, `ExecuteScript`, `SetBounds` (avec `FBounds::DisplayScale`), `SetVisible`, `Focus`, `NotifyParentClosing` et `Close`. `FCapabilities` expose les capacités plateforme (dont `bRequiresMainUiThread` et `bSupportsOverlayComposition`), tandis que `FSessionEventGuard` filtre les navigations obsolètes et supprime les rappels après fermeture.

## SDK et intégration

```cmake
find_package(VeroScriptWebView 0.7.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::WebView)
```

Nom du paquet : `vs-webview`. Activez avec `-DVEROSCRIPT_BUILD_WEBVIEW=ON` (`OFF` par défaut ; activé automatiquement si `VEROSCRIPT_BUILD_WEBVIEW_BACKEND=ON` ou `VEROSCRIPT_BUILD_GUI_WEBVIEW=ON`). La bibliothèque statique C++17 native n’a aucune dépendance envers Core, GUI ou un SDK WebView tiers.

- [WebView Backend](../../../../../Backend/VeroScriptWebViewBackend/Resources/Docs/User/fr-FR/index.md) · [GUI WebView](../../../../../VeroScriptGuiWebView/Resources/Docs/User/fr-FR/index.md)
- [CEF](../../../../../VeroScriptCEF/Resources/Docs/User/fr-FR/index.md) · [GUI](../../../../../VeroScriptGui/Resources/Docs/User/fr-FR/index.md)

## Prise en charge des plateformes et licences

Pris en charge sur Windows, macOS et Linux en tant que bibliothèque de contrat et de garde d’événements. L’intégration d’un moteur WebView natif nécessite un fournisseur enregistré tel que `VeroScriptWebViewBackend`. Sous licence MIT (`LICENSE`) ; les licences des moteurs natifs dépendent du backend actif.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/fr-FR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
