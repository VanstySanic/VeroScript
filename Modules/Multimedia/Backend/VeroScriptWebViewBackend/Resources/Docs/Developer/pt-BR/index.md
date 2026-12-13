# Manutenção do VeroScriptWebViewBackend

## Propriedade do código-fonte e limites

Este módulo de backend é responsável pelas implementações de WebView por plataforma: `Private/VeroScriptWebViewWin32.cpp` (WebView2), `Private/VeroScriptWebViewMacOS.mm` (WKWebView, Objective-C++17 com ARC) e `Private/VeroScriptWebViewLinux.cpp` (WebKitGTK). Sua superfície pública é declarada em [`Public/VeroScriptWebViewBackend.h`](../../../../Public/VeroScriptWebViewBackend.h), mantendo privados todos os cabeçalhos de plataforma.

## Compilação, alvos e verificação

Controlado por `VEROSCRIPT_BUILD_WEBVIEW_BACKEND=OFF`, compilando a biblioteca estática `VeroScriptWebViewBackend` (`VeroScript::WebViewBackend`, vinculando `VeroScript::WebView`). Sonda `VEROSCRIPT_WEBVIEW2_ROOT` (selecionando `WebView2LoaderStatic.lib` para `x64`/`arm64`/`x86`) no Windows e `pkg-config` (`webkit2gtk-4.1`, `gtk+-3.0`) no Linux, com fallbacks diagnósticos limpos quando ausentes. É instalado sob o componente `VeroScriptWebViewBackend` junto com `NOTICE.WebView2.txt` e `NOTICE.WebKitGTK.txt`. Os testes ficam em [`Resources/Tests/WebViewBackendTests.cpp`](../../../Tests/WebViewBackendTests.cpp) (`VeroScriptWebViewBackendTests`).

Limites compartilhados de provedores, requisitos de recompilação, verificação e tratamento de recursos legais são mantidos em [Manutenção de Multimídia](../../../../../../../../Resources/Docs/Developer/pt-BR/multimedia.md).

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [Guia do usuário](../../User/pt-BR/index.md)
- [Padrões](../../../../../../../../Resources/Docs/Standards/pt-BR/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/Developer/pt-BR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
