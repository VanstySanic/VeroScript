# VeroScriptAudio — Servizi audio

Audio fornisce contratti nativi indipendenti e binding opzionali `VS::Audio`. Usare `find_package(VeroScriptAudio 0.8.1 EXACT CONFIG REQUIRED)` e `VeroScript::Audio`, oppure il pacchetto aggregato `VeroScriptVisual` con `COMPONENTS Audio`. Il contratto di base non richiede SDL, Threads, Platform o Core. Gli script binding richiedono il Core corrispondente e una factory di servizio fornita. Installare il provider selezionato per l’accesso all’hardware; SDL usa `audio/sdl3`, contratto `veroscript.audio`, versione 0.8.1.

Le query script su capacità, dispositivi, stato dei flussi e buffer immutabili sono metodi `const` e funzionano con catture per valore in sola lettura. Accodare campioni, consumare dati registrati, modificare lo stato di un flusso e chiudere flussi richiedono un ricevitore scrivibile; usare `mutable` o una cattura per riferimento scrivibile per tali callback.

`COMPONENTS Bindings` → `VeroScript::AudioBindings` + `VeroScript::Core`.

## Buffer e riproduzione

I campioni dell’applicazione sono float32 interleaved finiti, 1..384000 Hz e 1..8 canali; gli array negli script usano `array<double>` con controllo. Un frame contiene un campione per canale. I buffer sono limitati a 64 MiB, mentre i conteggi di frame, gli indici e i budget delle code usano `int64`. `Buffer::Create(rate,channels,samples)` restituisce una copia immutabile con `FrameCount/SampleRate/Channels`, `GetSample(index)` e `GetSamples()`. `Buffer::FromWav(array<uint8>)` decodifica senza dispositivo file RIFF/WAVE little-endian PCM 8/16/24/32 e IEEE float 32/64. L’ordine dei canali del file viene preservato; non viene dedotta alcuna mappatura degli altoparlanti. WAV compressi, extensible/RF64/RIFX, MP3 e Ogg falliscono esplicitamente.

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

I flussi partono in pausa. L’ID dispositivo zero segue il dispositivo predefinito del sistema operativo; gli ID diversi da zero si riferiscono a una connessione fisica nella direzione selezionata. SDL converte frequenza/canali dell’applicazione nel formato nativo del dispositivo e missa flussi separati. `Queue(buffer)` richiede un formato applicativo corrispondente; `QueueSamples(samples)` accetta direttamente un array. Un overflow in riproduzione fallisce prima dell’invio. `Flush()` rilascia il lookahead del ricampionatore e non attende il completamento udibile. `SetGain(0..16)`, `SetPaused(bool)`, `Clear()` e il `Close()` idempotente controllano solo quel flusso.

## Registrazione e topologia

Aprire `Direction::Recording`, riprenderlo, quindi chiamare `Read(maxFrames)` non bloccante per ottenere un buffer immutabile. I conteggi sono compresi tra 0 e il budget del flusso; un input non disponibile restituisce un buffer vuoto. Un overflow nella cattura nativa cancella i campioni non letti e mantiene attivo `Overflowed` fino a `Clear()`, limitando l’output dell’applicazione e l’input raw anche quando nessuno script effettua polling. Le callback degli script non vengono mai eseguite sul thread audio. `GetState()` acquisisce uno snapshot di `PendingFrames/Gain/Paused/Connected/Overflowed`; i frame di riproduzione in sospeso escludono la latenza hardware e del ricampionatore.

`GetDevices()` acquisisce uno snapshot con `Count` e `Get(index)`; i campi del dispositivo sono `Direction/DeviceId/Name/SampleRate/Channels`. `PollEvent()` acquisisce uno snapshot di `Type/Device`: `None`, `DeviceAdded`, `DeviceRemoved`, `DeviceChanged` o `TopologyReset`. Le modifiche tra un polling e l’altro possono essere aggregate; l’elenco iniziale è solo enumerazione. Rieseguire l’enumerazione dopo `TopologyReset`. Audio non consuma eventi Platform e non inizializza video/controller. Le disconnessioni di dispositivi espliciti richiedono chiusura/riapertura; il routing predefinito segue il backend dell’host.

Usare il thread proprietario dell’applicazione; mantenere attivi il runtime e il provider fino all’ultimo `CollectRetired()`. Il rilascio finale da thread esterni è differito. L’SDK distribuito deve includere un driver audio effettivo; i permessi del microfono, i gesti utente nel browser e la disponibilità dei dispositivi restano requisiti del target.

Vedere [VeroScriptSdl3 — Foundation — Audio](../../../../../Backend/VeroScriptSdl3/Resources/Docs/User/it-IT/index.md#audio-event-pumping).

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/it-IT/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
