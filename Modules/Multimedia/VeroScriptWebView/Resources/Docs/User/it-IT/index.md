# WebView

## Uso del servizio

`VeroScript::WebView` definisce il contratto del servizio WebView nativo indipendente dal backend (`webview` / `veroscript.webview` / `0.1.0`). Gli host selezionano un provider tramite `WebView::GetGlobalProviderRegistry()` e collegano le sessioni a un handle genitore nativo (`FNativeParentHost` con `EHostHandleKind::Win32Hwnd`, `CocoaNSView` o `GtkWidget`).

`ISession` copre `Navigate`, `Reload`, `Stop`, `GoBack`, `GoForward`, `PostMessageToPage`, `ExecuteScript`, `SetBounds` (con `FBounds::DisplayScale`), `SetVisible`, `Focus`, `NotifyParentClosing` e `Close`. `FCapabilities` espone i vincoli di piattaforma (inclusi `bRequiresMainUiThread` e `bSupportsOverlayComposition`), mentre `FSessionEventGuard` applica il filtro delle navigazioni obsolete e la soppressione delle callback post-chiusura.

## SDK e integrazione

```cmake
find_package(VeroScriptWebView 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::WebView)
```

Nome del pacchetto: `vs-webview`. Abilitare con `-DVEROSCRIPT_BUILD_WEBVIEW=ON` (predefinito `OFF`; abilitato automaticamente quando `VEROSCRIPT_BUILD_WEBVIEW_BACKEND=ON` o `VEROSCRIPT_BUILD_GUI_WEBVIEW=ON`). La libreria statica nativa C++17 non ha dipendenze da Core, GUI né da SDK browser di piattaforma e può essere usata in modo autonomo.

- [WebView Backend](../../../../../Backend/VeroScriptWebViewBackend/Resources/Docs/User/it-IT/index.md) · [GUI WebView](../../../../../VeroScriptGuiWebView/Resources/Docs/User/it-IT/index.md)
- [CEF](../../../../../VeroScriptCEF/Resources/Docs/User/it-IT/index.md) · [GUI](../../../../../VeroScriptGui/Resources/Docs/User/it-IT/index.md)

## Supporto piattaforme e licenze

Supportato su tutte le piattaforme desktop C++17 (Windows, macOS, Linux) come pura libreria di contratto ed event-guard. L’incorporamento concreto del browser nativo richiede un provider registrato come `VeroScriptWebViewBackend`. Distribuito con licenza MIT (`LICENSE`); i termini del runtime browser di piattaforma sono regolati dal backend attivo.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/it-IT/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
