# Manutenzione di VeroScriptWebViewBackend

## Proprietà del codice e confini

Questo modulo backend detiene le implementazioni WebView di piattaforma: `Private/VeroScriptWebViewWin32.cpp` (WebView2), `Private/VeroScriptWebViewMacOS.mm` (WKWebView, Objective-C++17 con ARC) e `Private/VeroScriptWebViewLinux.cpp` (WebKitGTK). La sua interfaccia pubblica è dichiarata in [`Public/VeroScriptWebViewBackend.h`](../../../../Public/VeroScriptWebViewBackend.h), mantenendo privati tutti gli header di piattaforma.

## Compilazione, target e verifica

Controllato da `VEROSCRIPT_BUILD_WEBVIEW_BACKEND=OFF`, compila la libreria statica `VeroScriptWebViewBackend` (`VeroScript::WebViewBackend`, collegata a `VeroScript::WebView`). Verifica `VEROSCRIPT_WEBVIEW2_ROOT` (selezionando `x64`/`arm64`/`x86` `WebView2LoaderStatic.lib`) su Windows e `pkg-config` (`webkit2gtk-4.1`, `gtk+-3.0`) su Linux, con fallback diagnostici puliti quando assenti. Si installa sotto il componente `VeroScriptWebViewBackend` insieme a `NOTICE.WebView2.txt` e `NOTICE.WebKitGTK.txt`. I test risiedono in [`Resources/Tests/WebViewBackendTests.cpp`](../../../Tests/WebViewBackendTests.cpp) (`VeroScriptWebViewBackendTests`).

I confini condivisi dei provider, i requisiti di ricompilazione, la verifica e la gestione delle risorse legali sono descritti in [Manutenzione multimediale](../../../../../../../../Resources/Docs/Developer/it-IT/multimedia.md).

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [Guida utente](../../User/it-IT/index.md)
- [Standard](../../../../../../../../Resources/Docs/Standards/it-IT/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/Developer/it-IT/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
