# GUI WebView

## Uso del servizio

`VeroScript::Gui::WebViewExt` fornisce `FWebViewWidget` (`WebView`), un widget di regione GUI che ospita una vista figlia nativa `VeroScript::WebView` allineata ai limiti di layout e alla scala DPI della viewport.

Creare istanze con `FWebViewWidget::Create(Host, Options, Error)`, mantenere la geometria sincronizzata con `SyncBoundsFromLayout` o `ApplyBounds` e controllare navigazione e messaggistica con `Navigate`, `Reload`, `Stop`, `GoBack`, `GoForward`, `PostMessageToPage`, `ExecuteScript`, `SetVisible` e `Focus`. Quando finestre di dialogo modali occludono la regione su backend senza composizione overlay, `SetModalOccluded(true)` nasconde la vista figlia nativa finché non viene ripristinata, e `ReturnFocusToBaseGui` / `FocusFallbackTarget` restituiscono in modo pulito il focus Tab ai widget GUI di base. Negli script UI VeroScript (`VeroScriptGuiWebView.vs`), usare `VS::Gui::WebView::WebView`.

## SDK e integrazione

```cmake
find_package(VeroScriptGuiWebView 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::GuiWebView)
```

Nome del pacchetto: `vs-gui-webview`. Abilitare con `-DVEROSCRIPT_BUILD_GUI=ON -DVEROSCRIPT_BUILD_GUI_WEBVIEW=ON` (predefinito `OFF`; abilita automaticamente `VeroScriptWebView`). Dipende solo da `VeroScript::Gui` e `VeroScript::WebView`, rimanendo indipendente a livello di linking da WebView2, WKWebView e WebKitGTK. Compila inoltre l’estensione GUI dinamica `VeroScriptGuiWebViewModule` (`VeroScript::GuiWebViewModule`) che esporta `veroscript_gui_extension_query` per `FGuiExtensionRegistry`.

- [WebView](../../../../../VeroScriptWebView/Resources/Docs/User/it-IT/index.md) · [WebView Backend](../../../../../Backend/VeroScriptWebViewBackend/Resources/Docs/User/it-IT/index.md)
- [GUI CEF](../../../../../VeroScriptGuiCEF/Resources/Docs/User/it-IT/index.md) · [GUI](../../../../../VeroScriptGui/Resources/Docs/User/it-IT/index.md)

## Supporto piattaforme e licenze

Supportato su desktop Windows, macOS e Linux dove sono abilitati `VeroScriptGui` e `VeroScriptWebView`. Il rendering browser nativo richiede un provider `WebView::IService` registrato (come `VeroScriptWebViewBackend`) e un `FNativeParentHost` valido. Il codice VeroScript è distribuito con licenza MIT (`LICENSE`); gli avvisi WebView di piattaforma si applicano tramite `VeroScriptWebViewBackend`.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/it-IT/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
