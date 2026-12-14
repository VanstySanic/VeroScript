# Media

## Usar o serviço

`VeroScript::Media` define o contrato de serviço de reprodução de mídia independente de backend (`media` / `veroscript.media` / `0.1.0`). Aplicações obtêm um serviço de `Media::GetGlobalProviderRegistry()` (como `gstreamer`) e criam instâncias `ISession` com `FSessionOptions`.

As sessões gerenciam `Load`, `Play`, `Pause`, `Seek`, `SetVolume`, `SetMuted` e `Close`, entregando cargas úteis `FVideoFrame` RGBA8 com alfa não pré-multiplicado de propriedade própria, limitadas a `MaxFrameWidth` / `MaxFrameHeight` (16.384) e `MaxFrameBytes` (128 MiB). Cada quadro separa `MediaPositionNanoseconds` de `PresentationTimestampNanoseconds` e carrega um `SegmentGeneration` imposto por `FSessionDeliveryGuard` ao longo de uma fila limitada de quadros (`MaxQueuedFrames` em 1..32). Hosts podem anexar opcionalmente um `IAudioOutputSink` (`bUseHostAudioSink = true`) com `FAudioClockReading` para reprodução externa de áudio e sincronização de relógio A/V.

## SDK e integração

```cmake
find_package(VeroScriptMedia 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::Media)
```

Nome do pacote: `vs-media`. Habilite em uma compilação raiz do VeroScript com `-DVEROSCRIPT_BUILD_MEDIA=ON` (padrão `OFF`; habilitado automaticamente quando `VEROSCRIPT_BUILD_MEDIA_GSTREAMER=ON` ou `VEROSCRIPT_BUILD_GUI_MEDIA=ON`). O SDK estático nativo C++17 não possui dependência do Core nem de backends de mídia de terceiros e pode ser consumido de forma autônoma.

- [Media GStreamer](../../../../../Backend/VeroScriptMediaGStreamer/Resources/Docs/User/pt-BR/index.md) · [GUI Media](../../../../../VeroScriptGuiMedia/Resources/Docs/User/pt-BR/index.md)
- [Audio](../../../../../VeroScriptAudio/Resources/Docs/User/pt-BR/index.md) · [GUI](../../../../../VeroScriptGui/Resources/Docs/User/pt-BR/index.md)

## Suporte de plataformas e licenciamento

Suportado em todas as plataformas desktop C++17 (Windows, macOS, Linux) como uma biblioteca pura de contrato e guarda de entrega. A decodificação real de codecs/contêineres exige um provedor registrado, como `VeroScriptMediaGStreamer`. Licenciado sob a Licença MIT (`LICENSE`); obrigações de codecs ou pipelines de terceiros são regidas pelo provedor escolhido.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/pt-BR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
