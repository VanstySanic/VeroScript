# Manutenção do VeroScriptMedia

## Propriedade do código-fonte e limites

Este módulo é responsável pelo contrato de reprodução de mídia independente de backend (`IService`, `ISession`, `FVideoFrame`, `IAudioOutputSink`, `FSessionDeliveryGuard` e `FProviderRegistry`). Sua superfície pública é declarada em [`Public/VeroScriptMedia.h`](../../../../Public/VeroScriptMedia.h) e deve permanecer livre de dependências de GStreamer, FFmpeg, GUI ou Core para que provedores e extensões de UI permaneçam desacoplados de forma limpa.

## Compilação, alvos e verificação

Compilado como biblioteca estática `VeroScriptMedia` (`VeroScript::Media`), opcional via `VEROSCRIPT_BUILD_MEDIA=OFF` (habilitado automaticamente por `VEROSCRIPT_BUILD_MEDIA_GSTREAMER` ou `VEROSCRIPT_BUILD_GUI_MEDIA`). É instalado sob o componente `VeroScriptMedia` com o arquivo de configuração CMake de versão exata `VeroScriptMediaConfig.cmake`. Os testes de contrato ficam em [`Resources/Tests/MediaContractTests.cpp`](../../../Tests/MediaContractTests.cpp) (`VeroScriptMediaContractTests`).

Limites compartilhados de provedores, requisitos de recompilação, verificação e tratamento de recursos legais são mantidos em [Manutenção de Multimídia](../../../../../../../Resources/Docs/Developer/pt-BR/multimedia.md).

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [Guia do usuário](../../User/pt-BR/index.md)
- [Padrões](../../../../../../../Resources/Docs/Standards/pt-BR/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/Developer/pt-BR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
