# VeroScriptAudio — Serviços de áudio

Audio fornece contratos nativos independentes e ligações opcionais `VS::Audio`. Use `find_package(VeroScriptAudio 0.7.1 EXACT CONFIG REQUIRED)` e `VeroScript::Audio`, ou o pacote agregado `VeroScriptVisual` com `COMPONENTS Audio`. O contrato base não precisa de SDL, Threads, Platform nem Core. Ligações de script exigem o Core correspondente e uma fábrica de serviço fornecida. Instale o provedor selecionado para acesso ao hardware; o SDL usa `audio/sdl3`, contrato `veroscript.audio`, versão 0.7.1.

Consultas de script de capacidade, dispositivo, estado de fluxo e buffer imutável são métodos const e funcionam com capturas de valor somente leitura. Enfileirar amostras, consumir dados gravados, alterar o estado do fluxo e fechar fluxos exigem um receptor gravável; use `mutable` ou uma captura de referência gravável para esses callbacks.

`COMPONENTS Bindings` → `VeroScript::AudioBindings` + `VeroScript::Core`.

## Buffers e reprodução

Amostras da aplicação são float32 intercalados finitos, 1..384000 Hz e 1..8 canais; arrays de script usam `array<double>` verificado. Um quadro contém uma amostra por canal. Buffers são limitados a 64 MiB, enquanto contagens de quadros, índices e orçamentos de fila usam `int64`. `Buffer::Create(rate,channels,samples)` retorna uma cópia imutável com `FrameCount/SampleRate/Channels`, `GetSample(index)` e `GetSamples()`. `Buffer::FromWav(array<uint8>)` decodifica RIFF/WAVE little-endian PCM 8/16/24/32 e IEEE float 32/64 sem dispositivo. A ordem dos canais do arquivo é preservada; nenhum mapeamento de alto-falantes é inferido. WAV comprimido, extensible/RF64/RIFX, MP3 e Ogg falham explicitamente.

```veroscript
VS::Audio::Service audio = VS::Audio::Service::Create("sdl3");
array<double> samples = {0.0, 0.1, -0.1, 0.0};
VS::Audio::Buffer buffer = VS::Audio::Buffer::Create(48000, 1, samples);
VS::Audio::Stream stream = audio.OpenStream(VS::Audio::Direction::Playback, 0u64, 48000, 1, 96000);
stream.Queue(buffer);
stream.SetGain(0.5);
stream.Flush();
stream.SetPaused(false);
```

Fluxos iniciam pausados. O ID de dispositivo zero segue o padrão do sistema operacional; IDs diferentes de zero referem-se a uma conexão física da direção selecionada. O SDL converte taxa/canais da aplicação para o formato nativo do dispositivo e mixa fluxos separados. `Queue(buffer)` exige um formato de aplicação correspondente; `QueueSamples(samples)` aceita um array diretamente. Estouro na reprodução falha antes do envio. `Flush()` libera o lookahead do reamostrador e não aguarda a conclusão audível. `SetGain(0..16)`, `SetPaused(bool)`, `Clear()` e `Close()` idempotente controlam apenas esse fluxo.

## Gravação e topologia

Abra `Direction::Recording`, retome-o e então chame `Read(maxFrames)` não bloqueante para obter um buffer imutável. As contagens são de 0 até o orçamento do fluxo; entrada indisponível retorna vazio. Estouro na captura nativa limpa amostras não lidas e trava `Overflowed` até `Clear()`, limitando a saída da aplicação e a entrada bruta mesmo quando nenhum script faz polling. Callbacks de script nunca são executados na thread de áudio. `GetState()` gera um snapshot de `PendingFrames/Gain/Paused/Connected/Overflowed`; quadros de reprodução pendentes excluem a latência de hardware/reamostrador.

`GetDevices()` gera um snapshot de `Count` e `Get(index)`; os campos do dispositivo são `Direction/DeviceId/Name/SampleRate/Channels`. `PollEvent()` gera um snapshot de `Type/Device`: None, DeviceAdded, DeviceRemoved, DeviceChanged ou TopologyReset. Alterações entre chamadas de polling podem ser coalescidas; a lista inicial é apenas enumeração. Re-enumere após TopologyReset. Audio não consome eventos de Platform nem inicializa vídeo/controles. Desconexões de dispositivo explícito exigem fechamento/reabertura; o roteamento padrão segue o backend do host.

Use a thread proprietária da aplicação; mantenha o runtime/provedor ativo até o `CollectRetired()` final. Liberação final em thread estrangeira é adiada. O SDK implantado deve incluir um driver de áudio real; permissões de microfone, gestos de usuário no navegador e disponibilidade de dispositivos permanecem requisitos do alvo.

Consulte [VeroScriptSdl3 — Fundação — Áudio](../../../../../Backend/VeroScriptSdl3/Resources/Docs/User/pt-BR/index.md#audio-event-pumping).

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/pt-BR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
