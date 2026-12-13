# Mantenimiento de VeroScriptWebView

## Propiedad del código fuente y límites

Este módulo es propietario del contrato de WebView independiente del backend (`FNativeParentHost`, `FBounds`, `FCapabilities`, `FSessionEventGuard`, `ISession`, `IService` y `FProviderRegistry`). Su API pública está declarada en [`Public/VeroScriptWebView.h`](../../../../Public/VeroScriptWebView.h) y nunca debe enlazar con WebView2, WebKit, GTK, GUI ni Core.

## Compilación, objetivos y verificación

Se compila como biblioteca estática `VeroScriptWebView` (`VeroScript::WebView`) detrás de `VEROSCRIPT_BUILD_WEBVIEW=OFF` (habilitada automáticamente por `VEROSCRIPT_BUILD_WEBVIEW_BACKEND` o `VEROSCRIPT_BUILD_GUI_WEBVIEW`). Se instala bajo el componente `VeroScriptWebView` con `VeroScriptWebViewConfig.cmake` de versión exacta. Las pruebas de contrato residen en [`Resources/Tests/WebViewContractTests.cpp`](../../../Tests/WebViewContractTests.cpp) (`VeroScriptWebViewContractTests`).

Los límites compartidos de proveedores, los requisitos de recompilación, la verificación y el manejo de recursos legales se mantienen en [Mantenimiento de Multimedia](../../../../../../../Resources/Docs/Developer/es-ES/multimedia.md).

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [Guía de usuario](../../User/es-ES/index.md)
- [Estándares](../../../../../../../Resources/Docs/Standards/es-ES/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/Developer/es-ES/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
