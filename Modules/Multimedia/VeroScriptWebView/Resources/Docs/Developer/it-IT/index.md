# Manutenzione di VeroScriptWebView

## Proprietà del codice e confini

Questo modulo detiene il contratto WebView indipendente dal backend (`FNativeParentHost`, `FBounds`, `FCapabilities`, `FSessionEventGuard`, `ISession`, `IService` e `FProviderRegistry`). La sua API pubblica è dichiarata in [`Public/VeroScriptWebView.h`](../../../../Public/VeroScriptWebView.h) e non deve mai collegare WebView2, WebKit, GTK, GUI o Core.

## Compilazione, target e verifica

Compilato come libreria statica `VeroScriptWebView` (`VeroScript::WebView`) dietro `VEROSCRIPT_BUILD_WEBVIEW=OFF` (abilitato automaticamente da `VEROSCRIPT_BUILD_WEBVIEW_BACKEND` o `VEROSCRIPT_BUILD_GUI_WEBVIEW`). Si installa sotto il componente `VeroScriptWebView` con `VeroScriptWebViewConfig.cmake` a versione esatta. I test di contratto risiedono in [`Resources/Tests/WebViewContractTests.cpp`](../../../Tests/WebViewContractTests.cpp) (`VeroScriptWebViewContractTests`).

I confini condivisi dei provider, i requisiti di ricompilazione, la verifica e la gestione delle risorse legali sono descritti in [Manutenzione multimediale](../../../../../../../Resources/Docs/Developer/it-IT/multimedia.md).

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [Guida utente](../../User/it-IT/index.md)
- [Standard](../../../../../../../Resources/Docs/Standards/it-IT/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/Developer/it-IT/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
