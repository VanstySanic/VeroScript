# Maintenance de VeroScriptWebViewBackend

## Responsabilités et frontières du module

Ce module backend maintient les implémentations natives : `Private/VeroScriptWebViewWin32.cpp` (WebView2), `Private/VeroScriptWebViewMacOS.mm` (WKWebView, Objective-C++17 ARC) et `Private/VeroScriptWebViewLinux.cpp` (WebKitGTK). Sa surface publique est déclarée dans [`Public/VeroScriptWebViewBackend.h`](../../../../Public/VeroScriptWebViewBackend.h), en gardant tous les en-têtes plateforme privés.

## Compilation, cibles et vérification

Contrôlé par `VEROSCRIPT_BUILD_WEBVIEW_BACKEND=OFF`, compilant `VeroScriptWebViewBackend` (`VeroScript::WebViewBackend`, lié à `VeroScript::WebView`). Sonde `VEROSCRIPT_WEBVIEW2_ROOT` sous Windows et `pkg-config` (`webkit2gtk-4.1`, `gtk+-3.0`) sous Linux avec repli diagnostique. Installé sous le composant `VeroScriptWebViewBackend` avec `NOTICE.WebView2.txt` et `NOTICE.WebKitGTK.txt`. Les tests se trouvent dans [`Resources/Tests/WebViewBackendTests.cpp`](../../../Tests/WebViewBackendTests.cpp) (`VeroScriptWebViewBackendTests`).

Les frontières communes des fournisseurs, les reconstructions requises, les vérifications et les ressources légales sont décrites dans [Maintenance multimédia](../../../../../../../../Resources/Docs/Developer/fr-FR/multimedia.md).

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [Guide utilisateur](../../User/fr-FR/index.md)
- [Standards](../../../../../../../../Resources/Docs/Standards/fr-FR/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/Developer/fr-FR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
