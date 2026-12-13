# Manutenção do VeroScriptGuiCEF

## Propriedade do código-fonte e limites

Esta extensão de GUI é responsável por `FCefViewWidget` ([`Public/VeroScriptGuiCef.h`](../../../../Public/VeroScriptGuiCef.h)), pelo ponto de entrada do módulo dinâmico (`Private/VeroScriptGuiCefModule.cpp`, `PackageName = "vs-gui-cef"`), pelas declarações de script (`Resources/Scripts/GuiCEF/VeroScriptGuiCEF.vs`) e pelos metadados de ligação (`Resources/Metadata/bindings.json`). Ela consome `VeroScript::CEF` estritamente por meio de seu contrato de serviço público, sem incluir cabeçalhos brutos do CEF.

## Compilação, alvos e verificação

Controlado por `VEROSCRIPT_BUILD_GUI_CEF=OFF` (exige `VEROSCRIPT_BUILD_GUI=ON`), compilando `VeroScriptGuiCEF` (`VeroScript::GuiCEF`) e `VeroScriptGuiCEFModule` (`VeroScript::GuiCEFModule`). Instala bibliotecas, cabeçalhos, scripts, metadados e o `VeroScriptGuiCEFConfig.cmake` de versão exata sob o componente `VeroScriptGuiCEF`. Os testes ficam em [`Resources/Tests/GuiCefTests.cpp`](../../../Tests/GuiCefTests.cpp) (`VeroScriptGuiCefTests`) e verificam tanto os caminhos com SDK quanto os caminhos de fallback.

Limites compartilhados de provedores, requisitos de recompilação, verificação e tratamento de recursos legais são mantidos em [Manutenção de Multimídia](../../../../../../../Resources/Docs/Developer/pt-BR/multimedia.md).

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [Guia do usuário](../../User/pt-BR/index.md)
- [Padrões](../../../../../../../Resources/Docs/Standards/pt-BR/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/Developer/pt-BR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
