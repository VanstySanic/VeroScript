# GUI WebView

## Utiliser le service

`VeroScript::Gui::WebViewExt` fournit `FWebViewWidget` (`WebView`), un widget de région GUI hébergeant une vue `VeroScript::WebView` native alignée sur la mise en page et l’échelle DPI.

Créez la vue avec `FWebViewWidget::Create(Host, Options, Error)`, synchronisez les bornes via `SyncBoundsFromLayout` ou `ApplyBounds`, et pilotez la session avec `Navigate`, `Reload`, `Stop`, `GoBack`, `GoForward`, `PostMessageToPage`, `ExecuteScript`, `SetVisible` et `Focus`. Lorsqu’un dialogue modal recouvre la région sur un backend sans composition superposée, `SetModalOccluded(true)` masque la vue native jusqu’à libération, et `ReturnFocusToBaseGui` / `FocusFallbackTarget` rendent proprement le focus Tab à la GUI. En script (`VeroScriptGuiWebView.vs`), utilisez `VS::Gui::WebView::WebView`.

## SDK et intégration

```cmake
find_package(VeroScriptGuiWebView 0.7.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::GuiWebView)
```

Nom du paquet : `vs-gui-webview`. Activez avec `-DVEROSCRIPT_BUILD_GUI=ON -DVEROSCRIPT_BUILD_GUI_WEBVIEW=ON` (`OFF` par défaut ; active automatiquement `VeroScriptWebView`). Dépend uniquement de `VeroScript::Gui` et `VeroScript::WebView`, sans liaison envers WebView2, WKWebView ou WebKitGTK. Compile également le module dynamique `VeroScriptGuiWebViewModule` (`VeroScript::GuiWebViewModule`) pour `FGuiExtensionRegistry`.

- [WebView](../../../../../VeroScriptWebView/Resources/Docs/User/fr-FR/index.md) · [WebView Backend](../../../../../Backend/VeroScriptWebViewBackend/Resources/Docs/User/fr-FR/index.md)
- [GUI CEF](../../../../../VeroScriptGuiCEF/Resources/Docs/User/fr-FR/index.md) · [GUI](../../../../../VeroScriptGui/Resources/Docs/User/fr-FR/index.md)

## Prise en charge des plateformes et licences

Pris en charge sur Windows, macOS et Linux lorsque `VeroScriptGui` et `VeroScriptWebView` sont activés. Le rendu natif nécessite un fournisseur `WebView::IService` enregistré (tel que `VeroScriptWebViewBackend`) et un `FNativeParentHost` valide. Code VeroScript sous licence MIT (`LICENSE`) ; les notices WebView natives s’appliquent via `VeroScriptWebViewBackend`.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/fr-FR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
