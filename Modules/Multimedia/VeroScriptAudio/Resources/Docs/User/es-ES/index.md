# VeroScriptAudio — Servicios de audio

Audio proporciona contratos nativos independientes y enlaces opcionales `VS::Audio`. Utiliza `find_package(VeroScriptAudio 0.8.1 EXACT CONFIG REQUIRED)` y `VeroScript::Audio`, o el paquete agregado `VeroScriptVisual` con `COMPONENTS Audio`. El contrato base no necesita SDL, Threads, Platform ni Core. Los enlaces de scripts requieren el Core correspondiente y una fábrica de servicios suministrada. Instala el proveedor seleccionado para el acceso al hardware; SDL utiliza `audio/sdl3`, contrato `veroscript.audio`, versión 0.8.1.

Las consultas de capacidades, dispositivos, estado de flujo y búferes inmutables en scripts son métodos `const` y funcionan con capturas por valor de solo lectura. Encolar muestras, consumir datos grabados, cambiar el estado del flujo y cerrar flujos requieren un receptor modificable; utiliza `mutable` o una captura por referencia modificable para esas devoluciones de llamada.

`COMPONENTS Bindings` → `VeroScript::AudioBindings` + `VeroScript::Core`.

## Búferes y reproducción

Las muestras de la aplicación son float32 intercalados finitos, de 1..384000 Hz y de 1..8 canales; los arreglos de scripts usan `array<double>` comprobado. Un fotograma contiene una muestra por canal. Los búferes están acotados a 64 MiB, mientras que los recuentos de fotogramas, índices y presupuestos de cola usan `int64`. `Buffer::Create(rate,channels,samples)` devuelve una copia inmutable con `FrameCount/SampleRate/Channels`, `GetSample(index)` y `GetSamples()`. `Buffer::FromWav(array<uint8>)` decodifica RIFF/WAVE little-endian sin dispositivo en PCM 8/16/24/32 e IEEE float 32/64. Se conserva el orden de canales del archivo; no se infiere ningún mapeo de altavoces. WAV comprimido, extensible/RF64/RIFX, MP3 y Ogg fallan explícitamente.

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

Los flujos comienzan en pausa. El ID de dispositivo cero sigue al predeterminado del sistema operativo; los ID distintos de cero se refieren a una conexión física de la dirección seleccionada. SDL convierte la frecuencia y canales de la aplicación al formato nativo del dispositivo y mezcla flujos independientes. `Queue(buffer)` requiere un formato de aplicación coincidente; `QueueSamples(samples)` acepta un arreglo directamente. El desbordamiento de reproducción falla antes del envío. `Flush()` libera la anticipación del remuestreador y no espera a la finalización audible. `SetGain(0..16)`, `SetPaused(bool)`, `Clear()` y el idempotente `Close()` controlan solo ese flujo.

## Grabación y topología

Abre `Direction::Recording`, reanúdalo y luego llama al no bloqueante `Read(maxFrames)` para obtener un búfer inmutable. Los recuentos están entre 0 y el presupuesto del flujo; una entrada no disponible devuelve vacío. El desbordamiento de captura nativa limpia las muestras no leídas y mantiene bloqueado `Overflowed` hasta `Clear()`, acotando la salida de la aplicación y la entrada sin procesar incluso cuando ningún script sondea. Las devoluciones de llamada de scripts nunca se ejecutan en el hilo de audio. `GetState()` toma instantáneas de `PendingFrames/Gain/Paused/Connected/Overflowed`; los fotogramas de reproducción pendientes excluyen la latencia de hardware/remuestreador.

`GetDevices()` toma instantáneas de `Count` y `Get(index)`; los campos del dispositivo son `Direction/DeviceId/Name/SampleRate/Channels`. `PollEvent()` toma instantáneas de `Type/Device`: `None`, `DeviceAdded`, `DeviceRemoved`, `DeviceChanged` o `TopologyReset`. Los cambios entre sondeos pueden agruparse; la lista inicial es solo enumeración. Vuelve a enumerar después de `TopologyReset`. Audio no consume eventos de Platform ni inicializa vídeo/mandos. Las desconexiones de dispositivos explícitos requieren cerrar y volver a abrir; el enrutamiento predeterminado sigue al backend del host.

Utiliza el hilo propietario de la aplicación; mantén activo el entorno de ejecución/proveedor hasta el `CollectRetired()` final. La liberación final desde hilos ajenos se difiere. El SDK desplegado debe incluir un controlador de audio real; los permisos de micrófono, los gestos de usuario del navegador y la disponibilidad de dispositivos siguen siendo requisitos del destino.

Consulta [VeroScriptSdl3 — Fundamentos — Audio](../../../../../Backend/VeroScriptSdl3/Resources/Docs/User/es-ES/index.md#audio-event-pumping).

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/es-ES/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
