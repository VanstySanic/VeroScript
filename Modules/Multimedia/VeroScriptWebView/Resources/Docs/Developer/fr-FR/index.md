# Maintenance de VeroScriptWebView

## Responsabilités et frontières du module

Ce module maintient le contrat WebView indépendant du moteur (`FNativeParentHost`, `FBounds`, `FCapabilities`, `FSessionEventGuard`, `ISession`, `IService` et `FProviderRegistry`). Sa surface publique est déclarée dans [`Public/VeroScriptWebView.h`](../../../../Public/VeroScriptWebView.h) et ne doit jamais lier WebView2, WebKit, GTK, GUI ou Core.

## Compilation, cibles et vérification

Compilé en bibliothèque statique `VeroScriptWebView` (`VeroScript::WebView`) via `VEROSCRIPT_BUILD_WEBVIEW=OFF` (activé automatiquement par `VEROSCRIPT_BUILD_WEBVIEW_BACKEND` ou `VEROSCRIPT_BUILD_GUI_WEBVIEW`). Installé sous le composant `VeroScriptWebView` avec `VeroScriptWebViewConfig.cmake`. Les tests de contrat se trouvent dans [`Resources/Tests/WebViewContractTests.cpp`](../../../Tests/WebViewContractTests.cpp) (`VeroScriptWebViewContractTests`).

Les frontières communes des fournisseurs, les reconstructions requises, les vérifications et les ressources légales sont décrites dans [Maintenance multimédia](../../../../../../../Resources/Docs/Developer/fr-FR/multimedia.md).

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [Guide utilisateur](../../User/fr-FR/index.md)
- [Standards](../../../../../../../Resources/Docs/Standards/fr-FR/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/Developer/fr-FR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
