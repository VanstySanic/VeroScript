# Mantenimiento de VeroScriptWebViewBackend

## Propiedad del código fuente y límites

Este módulo backend es propietario de las implementaciones de WebView por plataforma: `Private/VeroScriptWebViewWin32.cpp` (WebView2), `Private/VeroScriptWebViewMacOS.mm` (WKWebView, Objective-C++17 con ARC) y `Private/VeroScriptWebViewLinux.cpp` (WebKitGTK). Su superficie pública está declarada en [`Public/VeroScriptWebViewBackend.h`](../../../../Public/VeroScriptWebViewBackend.h), manteniendo privadas todas las cabeceras de plataforma.

## Compilación, objetivos y verificación

Controlado por `VEROSCRIPT_BUILD_WEBVIEW_BACKEND=OFF`, compila la biblioteca estática `VeroScriptWebViewBackend` (`VeroScript::WebViewBackend`, enlazando con `VeroScript::WebView`). Sondea `VEROSCRIPT_WEBVIEW2_ROOT` (seleccionando `WebView2LoaderStatic.lib` para `x64`/`arm64`/`x86`) en Windows y `pkg-config` (`webkit2gtk-4.1`, `gtk+-3.0`) en Linux, con reservas diagnósticas limpias cuando están ausentes. Se instala bajo el componente `VeroScriptWebViewBackend` junto con `NOTICE.WebView2.txt` y `NOTICE.WebKitGTK.txt`. Las pruebas residen en [`Resources/Tests/WebViewBackendTests.cpp`](../../../Tests/WebViewBackendTests.cpp) (`VeroScriptWebViewBackendTests`).

Los límites compartidos de proveedores, los requisitos de recompilación, la verificación y el manejo de recursos legales se mantienen en [Mantenimiento de Multimedia](../../../../../../../../Resources/Docs/Developer/es-ES/multimedia.md).

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [Guía de usuario](../../User/es-ES/index.md)
- [Estándares](../../../../../../../../Resources/Docs/Standards/es-ES/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/Developer/es-ES/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
