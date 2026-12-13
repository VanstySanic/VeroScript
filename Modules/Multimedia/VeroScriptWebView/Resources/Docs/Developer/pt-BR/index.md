# Manutenção do VeroScriptWebView

## Propriedade do código-fonte e limites

Este módulo é responsável pelo contrato de WebView independente de backend (`FNativeParentHost`, `FBounds`, `FCapabilities`, `FSessionEventGuard`, `ISession`, `IService` e `FProviderRegistry`). Sua API pública é declarada em [`Public/VeroScriptWebView.h`](../../../../Public/VeroScriptWebView.h) e nunca deve vincular WebView2, WebKit, GTK, GUI nem Core.

## Compilação, alvos e verificação

Compilado como biblioteca estática `VeroScriptWebView` (`VeroScript::WebView`) atrás de `VEROSCRIPT_BUILD_WEBVIEW=OFF` (habilitado automaticamente por `VEROSCRIPT_BUILD_WEBVIEW_BACKEND` ou `VEROSCRIPT_BUILD_GUI_WEBVIEW`). É instalado sob o componente `VeroScriptWebView` com o `VeroScriptWebViewConfig.cmake` de versão exata. Os testes de contrato ficam em [`Resources/Tests/WebViewContractTests.cpp`](../../../Tests/WebViewContractTests.cpp) (`VeroScriptWebViewContractTests`).

Limites compartilhados de provedores, requisitos de recompilação, verificação e tratamento de recursos legais são mantidos em [Manutenção de Multimídia](../../../../../../../Resources/Docs/Developer/pt-BR/multimedia.md).

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [Guia do usuário](../../User/pt-BR/index.md)
- [Padrões](../../../../../../../Resources/Docs/Standards/pt-BR/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/Developer/pt-BR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
