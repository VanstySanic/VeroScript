# Manutenção do VeroScriptGuiWebView

## Propriedade do código-fonte e limites

Esta extensão de GUI é responsável por `FWebViewWidget` ([`Public/VeroScriptGuiWebView.h`](../../../../Public/VeroScriptGuiWebView.h)), pelo ponto de entrada do módulo dinâmico (`Private/VeroScriptGuiWebViewModule.cpp`, `PackageName = "vs-gui-webview"`), pelas declarações de script (`Resources/Scripts/GuiWebView/VeroScriptGuiWebView.vs`) e pelos metadados de ligação (`Resources/Metadata/bindings.json`). Ela deve permanecer independente de vinculação em relação a `VeroScriptWebViewBackend` e a todos os SDKs de WebView de plataforma.

## Compilação, alvos e verificação

Controlado por `VEROSCRIPT_BUILD_GUI_WEBVIEW=OFF` (exige `VEROSCRIPT_BUILD_GUI=ON`), compilando `VeroScriptGuiWebView` (`VeroScript::GuiWebView`) e `VeroScriptGuiWebViewModule` (`VeroScript::GuiWebViewModule`). Instala bibliotecas, cabeçalhos, scripts, metadados e o `VeroScriptGuiWebViewConfig.cmake` de versão exata sob o componente `VeroScriptGuiWebView`. Os testes ficam em [`Resources/Tests/GuiWebViewTests.cpp`](../../../Tests/GuiWebViewTests.cpp) (`VeroScriptGuiWebViewTests`) e [`Resources/Tests/GuiExtensionsCombinedTests.cpp`](../../../Tests/GuiExtensionsCombinedTests.cpp) (`VeroScriptGuiExtensionsCombinedTests` quando todas as três extensões de GUI estão habilitadas).

Limites compartilhados de provedores, requisitos de recompilação, verificação e tratamento de recursos legais são mantidos em [Manutenção de Multimídia](../../../../../../../Resources/Docs/Developer/pt-BR/multimedia.md).

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [Guia do usuário](../../User/pt-BR/index.md)
- [Padrões](../../../../../../../Resources/Docs/Standards/pt-BR/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/Developer/pt-BR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
