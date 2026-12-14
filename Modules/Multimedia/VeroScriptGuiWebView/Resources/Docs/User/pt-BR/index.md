# GUI WebView

## Usar o serviço

`VeroScript::Gui::WebViewExt` fornece `FWebViewWidget` (`WebView`), um widget de região de GUI que hospeda uma view filha nativa de `VeroScript::WebView` alinhada aos limites de layout e à escala de DPI da viewport.

Crie instâncias com `FWebViewWidget::Create(Host, Options, Error)`, mantenha a geometria sincronizada com `SyncBoundsFromLayout` ou `ApplyBounds` e controle navegação e mensagens com `Navigate`, `Reload`, `Stop`, `GoBack`, `GoForward`, `PostMessageToPage`, `ExecuteScript`, `SetVisible` e `Focus`. Quando diálogos modais ocluem a região em backends sem composição de sobreposição, `SetModalOccluded(true)` oculta a view filha nativa até ser limpa, e `ReturnFocusToBaseGui` / `FocusFallbackTarget` devolvem o foco de Tab aos widgets base da GUI de forma limpa. Em scripts de UI do VeroScript (`VeroScriptGuiWebView.vs`), use `VS::Gui::WebView::WebView`.

## SDK e integração

```cmake
find_package(VeroScriptGuiWebView 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::GuiWebView)
```

Nome do pacote: `vs-gui-webview`. Habilite com `-DVEROSCRIPT_BUILD_GUI=ON -DVEROSCRIPT_BUILD_GUI_WEBVIEW=ON` (padrão `OFF`; habilita automaticamente `VeroScriptWebView`). Depende apenas de `VeroScript::Gui` e `VeroScript::WebView`, permanecendo independente de vinculação em relação a WebView2, WKWebView e WebKitGTK. Também compila a extensão dinâmica de GUI `VeroScriptGuiWebViewModule` (`VeroScript::GuiWebViewModule`) exportando `veroscript_gui_extension_query` para `FGuiExtensionRegistry`.

- [WebView](../../../../../VeroScriptWebView/Resources/Docs/User/pt-BR/index.md) · [WebView Backend](../../../../../Backend/VeroScriptWebViewBackend/Resources/Docs/User/pt-BR/index.md)
- [GUI CEF](../../../../../VeroScriptGuiCEF/Resources/Docs/User/pt-BR/index.md) · [GUI](../../../../../VeroScriptGui/Resources/Docs/User/pt-BR/index.md)

## Suporte de plataformas e licenciamento

Suportado em desktop Windows, macOS e Linux onde `VeroScriptGui` e `VeroScriptWebView` estão habilitados. A renderização nativa de navegador exige um provedor `WebView::IService` registrado (como `VeroScriptWebViewBackend`) e um `FNativeParentHost` válido. O código do VeroScript é licenciado sob MIT (`LICENSE`); os avisos de WebView de plataforma aplicam-se por meio de `VeroScriptWebViewBackend`.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/pt-BR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
