# Manutenção do VeroScriptGuiMedia

## Propriedade do código-fonte e limites

Esta extensão de GUI é responsável por `FMediaPlayerWidget` ([`Public/VeroScriptGuiMedia.h`](../../../../Public/VeroScriptGuiMedia.h)), pelo ponto de entrada do módulo dinâmico (`Private/VeroScriptGuiMediaModule.cpp`, `PackageName = "vs-gui-media"`), pelas declarações de script (`Resources/Scripts/GuiMedia/VeroScriptGuiMedia.vs`) e pelos metadados de ligação (`Resources/Metadata/bindings.json`). Ela deve permanecer independente de vinculação em relação a `VeroScriptMediaGStreamer` e a qualquer outro provedor de mídia concreto.

## Compilação, alvos e verificação

Controlado por `VEROSCRIPT_BUILD_GUI_MEDIA=OFF` (exige `VEROSCRIPT_BUILD_GUI=ON`), compilando `VeroScriptGuiMedia` (`VeroScript::GuiMedia`) e `VeroScriptGuiMediaModule` (`VeroScript::GuiMediaModule`). Instala bibliotecas, cabeçalhos, scripts, metadados e o `VeroScriptGuiMediaConfig.cmake` de versão exata sob o componente `VeroScriptGuiMedia`. Os testes ficam em [`Resources/Tests/GuiMediaTests.cpp`](../../../Tests/GuiMediaTests.cpp) (`VeroScriptGuiMediaTests`), exercitando opcionalmente o GStreamer quando `VeroScript::MediaGStreamer` também está habilitado.

Limites compartilhados de provedores, requisitos de recompilação, verificação e tratamento de recursos legais são mantidos em [Manutenção de Multimídia](../../../../../../../Resources/Docs/Developer/pt-BR/multimedia.md).

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [Guia do usuário](../../User/pt-BR/index.md)
- [Padrões](../../../../../../../Resources/Docs/Standards/pt-BR/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/Developer/pt-BR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
