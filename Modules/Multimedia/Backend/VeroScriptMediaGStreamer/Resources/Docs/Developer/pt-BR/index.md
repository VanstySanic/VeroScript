# Manutenção do VeroScriptMediaGStreamer

## Propriedade do código-fonte e limites

Este módulo de backend é responsável pela implementação `gstreamer` de `VeroScript::Media`. Sua superfície pública é declarada em [`Public/VeroScriptMediaGStreamer.h`](../../../../Public/VeroScriptMediaGStreamer.h), e todos os cabeçalhos e bibliotecas do GStreamer permanecem privados em `Private/VeroScriptMediaGStreamer.cpp`. A descoberta do SDK verifica `VEROSCRIPT_GSTREAMER_ROOT`, `GSTREAMER_1_0_ROOT_MSVC_{X86_64,ARM64,X86}` no Windows, `pkg-config` (`gstreamer-1.0`, `gstreamer-app-1.0`, `gstreamer-video-1.0`, `gstreamer-audio-1.0`, `gstreamer-pbutils-1.0`) e prefixos de framework/Homebrew no macOS.

## Compilação, alvos e verificação

Compilado como biblioteca estática `VeroScriptMediaGStreamer` (`VeroScript::MediaGStreamer`, vinculando `VeroScript::Media`) atrás de `VEROSCRIPT_BUILD_MEDIA_GSTREAMER=OFF`, compilando de forma limpa tanto no modo com suporte ao SDK (`VEROSCRIPT_GSTREAMER_HAS_SDK=1`) quanto no modo de fallback diagnóstico (`0`). É instalado sob o componente `VeroScriptMediaGStreamer` junto com `Resources/Licenses/NOTICE.txt` (`licenses/GStreamer`). Os testes ficam em [`Resources/Tests/MediaGStreamerTests.cpp`](../../../Tests/MediaGStreamerTests.cpp) (`VeroScriptMediaGStreamerTests`), com `PATH` e `GST_PLUGIN_PATH` de teste no Windows configurados automaticamente quando o SDK é encontrado.

Limites compartilhados de provedores, requisitos de recompilação, verificação e tratamento de recursos legais são mantidos em [Manutenção de Multimídia](../../../../../../../../Resources/Docs/Developer/pt-BR/multimedia.md).

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [Guia do usuário](../../User/pt-BR/index.md)
- [Padrões](../../../../../../../../Resources/Docs/Standards/pt-BR/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/Developer/pt-BR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
