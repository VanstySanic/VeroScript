# WebView Backend

## Usar o serviço

`VeroScript::WebView::Backend` fornece o provedor nativo de WebView de plataforma para `VeroScript::WebView`: `webview2` (Edge WebView2) no Windows, `wkwebview` (`WKWebView`) no macOS e `webkitgtk` (`WebKitGTK`) no Linux.

Chame `ProbeNativeRuntime(BrowserExecutableFolder)` para inspecionar `FNativeRuntimeInfo` (plataforma suportada, disponibilidade do runtime, ID do provedor, tipo de identificador de host exigido, versão do runtime e diagnósticos). Use `CreateNativeService(Error, BrowserExecutableFolder)` para instanciar o serviço nativo diretamente ou `RegisterNativeProvider()` para registrá-lo em `WebView::GetGlobalProviderRegistry()`.

## SDK e integração

```cmake
find_package(VeroScriptWebViewBackend 0.7.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::WebViewBackend)
```

Nome do pacote: `vs-webview-backend`. Habilite com `-DVEROSCRIPT_BUILD_WEBVIEW_BACKEND=ON` (padrão `OFF`). No Windows, passe `-DVEROSCRIPT_WEBVIEW2_ROOT=<path>` apontando para um pacote NuGet `Microsoft.Web.WebView2` extraído (`WebView2.h` e `WebView2LoaderStatic.lib`); no macOS, vincula os frameworks do sistema `Cocoa` e `WebKit`; no Linux, descobre `webkit2gtk-4.1` e `gtk+-3.0` via `pkg-config`. Quando o SDK da plataforma está ausente no Windows ou no Linux, o módulo compila um fallback diagnóstico (`VEROSCRIPT_WEBVIEW2_HAS_SDK=0` / `VEROSCRIPT_WEBKITGTK_HAS_SDK=0`).

- [WebView](../../../../../../VeroScriptWebView/Resources/Docs/User/pt-BR/index.md) · [GUI WebView](../../../../../../VeroScriptGuiWebView/Resources/Docs/User/pt-BR/index.md)
- [CEF](../../../../../../VeroScriptCEF/Resources/Docs/User/pt-BR/index.md) · [GUI](../../../../../../VeroScriptGui/Resources/Docs/User/pt-BR/index.md)

## Suporte de plataformas e licenciamento

O Windows exige um host pai Win32 STA `HWND` e o Microsoft Edge WebView2 Runtime; o macOS exige uma `NSView` Cocoa na thread principal; o Linux exige um contêiner GTK3 `GtkWidget` com `webkit2gtk-4.1`. O código do VeroScript é licenciado sob MIT (`LICENSE`). O Microsoft Edge WebView2 SDK é regido pelos Termos de Licença do Microsoft WebView2 SDK ([`NOTICE.WebView2.txt`](../../../../Resources/Licenses/NOTICE.WebView2.txt)), e o WebKitGTK / GTK+ 3 são licenciados sob LGPL-2.1-or-later e licenças estilo BSD ([`NOTICE.WebKitGTK.txt`](../../../../Resources/Licenses/NOTICE.WebKitGTK.txt)).

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/User/pt-BR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
