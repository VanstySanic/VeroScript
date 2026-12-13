# Wartung von VeroScriptWebView

## Quellcode-Verantwortung und Grenzen

Dieses Modul verwaltet den backendunabhängigen WebView-Vertrag (`FNativeParentHost`, `FBounds`, `FCapabilities`, `FSessionEventGuard`, `ISession`, `IService` und `FProviderRegistry`). Seine öffentliche API ist in [`Public/VeroScriptWebView.h`](../../../../Public/VeroScriptWebView.h) deklariert und darf niemals WebView2, WebKit, GTK, GUI oder Core linken.

## Build, Ziele und Verifikation

Wird als statische Bibliothek `VeroScriptWebView` (`VeroScript::WebView`) hinter `VEROSCRIPT_BUILD_WEBVIEW=OFF` gebaut (automatisch aktiviert durch `VEROSCRIPT_BUILD_WEBVIEW_BACKEND` oder `VEROSCRIPT_BUILD_GUI_WEBVIEW`). Die Installation erfolgt unter der Komponente `VeroScriptWebView` mit exakt versioniertem `VeroScriptWebViewConfig.cmake`. Vertragstests befinden sich in [`Resources/Tests/WebViewContractTests.cpp`](../../../Tests/WebViewContractTests.cpp) (`VeroScriptWebViewContractTests`).

Gemeinsame Provider-Grenzen, Rebuild-Anforderungen, Verifikation und der Umgang mit rechtlichen Ressourcen werden in der [Multimedia-Wartung](../../../../../../../Resources/Docs/Developer/de-DE/multimedia.md) gepflegt.

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [Benutzerhandbuch](../../User/de-DE/index.md)
- [Standards](../../../../../../../Resources/Docs/Standards/de-DE/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/Developer/de-DE/index.md)

[en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
