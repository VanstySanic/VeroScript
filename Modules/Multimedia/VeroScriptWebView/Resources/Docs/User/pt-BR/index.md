# WebView

## Usar o serviço

`VeroScript::WebView` define o contrato de serviço de WebView nativo independente de backend (`webview` / `veroscript.webview` / `0.1.0`). Hosts selecionam um provedor via `WebView::GetGlobalProviderRegistry()` e anexam sessões a um identificador pai nativo (`FNativeParentHost` com `EHostHandleKind::Win32Hwnd`, `CocoaNSView` ou `GtkWidget`).

`ISession` cobre `Navigate`, `Reload`, `Stop`, `GoBack`, `GoForward`, `PostMessageToPage`, `ExecuteScript`, `SetBounds` (com `FBounds::DisplayScale`), `SetVisible`, `Focus`, `NotifyParentClosing` e `Close`. `FCapabilities` expõe restrições de plataforma (incluindo `bRequiresMainUiThread` e `bSupportsOverlayComposition`), enquanto `FSessionEventGuard` impõe filtragem de navegação obsoleta e supressão de callbacks após o fechamento.

## SDK e integração

```cmake
find_package(VeroScriptWebView 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::WebView)
```

Nome do pacote: `vs-webview`. Habilite com `-DVEROSCRIPT_BUILD_WEBVIEW=ON` (padrão `OFF`; habilitado automaticamente quando `VEROSCRIPT_BUILD_WEBVIEW_BACKEND=ON` ou `VEROSCRIPT_BUILD_GUI_WEBVIEW=ON`). A biblioteca estática nativa C++17 não possui dependência de Core, GUI nem de SDK de navegador de plataforma e pode ser usada de forma autônoma.

- [WebView Backend](../../../../../Backend/VeroScriptWebViewBackend/Resources/Docs/User/pt-BR/index.md) · [GUI WebView](../../../../../VeroScriptGuiWebView/Resources/Docs/User/pt-BR/index.md)
- [CEF](../../../../../VeroScriptCEF/Resources/Docs/User/pt-BR/index.md) · [GUI](../../../../../VeroScriptGui/Resources/Docs/User/pt-BR/index.md)

## Suporte de plataformas e licenciamento

Suportado em todas as plataformas desktop C++17 (Windows, macOS, Linux) como uma biblioteca pura de contrato e guarda de eventos. A incorporação concreta de navegador nativo exige um provedor registrado, como `VeroScriptWebViewBackend`. Licenciado sob a Licença MIT (`LICENSE`); os termos do runtime do navegador de plataforma são regidos pelo backend ativo.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/pt-BR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
