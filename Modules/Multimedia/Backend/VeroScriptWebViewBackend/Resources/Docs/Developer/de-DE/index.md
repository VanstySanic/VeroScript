# Wartung von VeroScriptWebViewBackend

## Quellcode-Verantwortung und Grenzen

Dieses Backend-Modul verwaltet die plattformspezifischen WebView-Implementierungen: `Private/VeroScriptWebViewWin32.cpp` (WebView2), `Private/VeroScriptWebViewMacOS.mm` (WKWebView, Objective-C++17 mit ARC) und `Private/VeroScriptWebViewLinux.cpp` (WebKitGTK). Seine öffentliche Schnittstelle ist in [`Public/VeroScriptWebViewBackend.h`](../../../../Public/VeroScriptWebViewBackend.h) deklariert, wobei sämtliche Plattform-Header privat bleiben.

## Build, Ziele und Verifikation

Gesteuert über `VEROSCRIPT_BUILD_WEBVIEW_BACKEND=OFF`, wird die statische Bibliothek `VeroScriptWebViewBackend` (`VeroScript::WebViewBackend`, gelinkt gegen `VeroScript::WebView`) gebaut. Unter Windows wird `VEROSCRIPT_WEBVIEW2_ROOT` (Auswahl von `x64`/`arm64`/`x86` `WebView2LoaderStatic.lib`) geprüft und unter Linux `pkg-config` (`webkit2gtk-4.1`, `gtk+-3.0`), jeweils mit sauberen Diagnose-Fallbacks bei Fehlen. Die Installation erfolgt unter der Komponente `VeroScriptWebViewBackend` zusammen mit `NOTICE.WebView2.txt` und `NOTICE.WebKitGTK.txt`. Tests befinden sich in [`Resources/Tests/WebViewBackendTests.cpp`](../../../Tests/WebViewBackendTests.cpp) (`VeroScriptWebViewBackendTests`).

Gemeinsame Provider-Grenzen, Rebuild-Anforderungen, Verifikation und der Umgang mit rechtlichen Ressourcen werden in der [Multimedia-Wartung](../../../../../../../../Resources/Docs/Developer/de-DE/multimedia.md) gepflegt.

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [Benutzerhandbuch](../../User/de-DE/index.md)
- [Standards](../../../../../../../../Resources/Docs/Standards/de-DE/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/Developer/de-DE/index.md)

[en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
