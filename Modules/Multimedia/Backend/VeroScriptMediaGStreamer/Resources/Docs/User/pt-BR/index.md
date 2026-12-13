# Media GStreamer

## Usar o serviço

`VeroScript::Media::GStreamer` fornece o provedor `gstreamer` para `VeroScript::Media` usando um pipeline `playbin3` com `videoconvert ! video/x-raw,format=RGBA ! appsink` e tratamento de eventos do barramento de mensagens.

Chame `ProbeRuntime()` para inspecionar `FRuntimeDiagnostics` (disponibilidade do SDK, versão inicializada do GStreamer e quaisquer plugins ausentes), `CreateService(Options, Error)` para instanciar um serviço diretamente ou `RegisterProvider()` para registrar `gstreamer` em `Media::GetGlobalProviderRegistry()`. `FProviderOptions` configura `AudioSinkElementName`, `AppSinkMaxBuffers` (padrão 3) e `bSyncVideoToClock` (padrão `true`). Quando uma sessão fornece um `IAudioOutputSink`, o PCM decodificado é roteado para o coletor do host em vez do coletor de áudio padrão do GStreamer.

## SDK e integração

```cmake
find_package(VeroScriptMediaGStreamer 0.7.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::MediaGStreamer)
```

Nome do pacote: `vs-media-gstreamer`. Habilite com `-DVEROSCRIPT_BUILD_MEDIA_GSTREAMER=ON` (padrão `OFF`) e forneça `-DVEROSCRIPT_GSTREAMER_ROOT=<path>` para vincular a um SDK do GStreamer isolado (ou deixe o `pkg-config` / frameworks do macOS descobrirem uma instalação do sistema). Quando nenhum SDK do GStreamer está presente no momento da configuração, o módulo compila um fallback de diagnóstico em tempo de execução (`VEROSCRIPT_GSTREAMER_HAS_SDK=0`) que relata erros claros de SDK ausente sem quebrar a compilação.

- [Media](../../../../../../VeroScriptMedia/Resources/Docs/User/pt-BR/index.md) · [GUI Media](../../../../../../VeroScriptGuiMedia/Resources/Docs/User/pt-BR/index.md)
- [Audio](../../../../../../VeroScriptAudio/Resources/Docs/User/pt-BR/index.md) · [GUI](../../../../../../VeroScriptGui/Resources/Docs/User/pt-BR/index.md)

## Suporte de plataformas e licenciamento

Suporta Windows (MSVC `x86_64` / `arm64` / `x86` via `VEROSCRIPT_GSTREAMER_ROOT` ou `GSTREAMER_1_0_ROOT_MSVC_*`), Linux (`pkg-config`) e macOS (`pkg-config`, `/Library/Frameworks/GStreamer.framework`, Homebrew ou `VEROSCRIPT_GSTREAMER_ROOT`). O código wrapper do VeroScript é licenciado sob MIT (`LICENSE`). O núcleo e os plugins do GStreamer são licenciados principalmente sob LGPL-2.1-or-later (com conjuntos opcionais de plugins sob outras licenças de código aberto); aplicações que empacotam binários do GStreamer devem cumprir os termos de licença da distribuição GStreamer escolhida (consulte [`NOTICE.txt`](../../../../Resources/Licenses/NOTICE.txt)).

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/User/pt-BR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
