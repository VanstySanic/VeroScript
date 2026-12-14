# VeroScriptAudio — Audiodienste

Audio stellt unabhängige native Verträge sowie optionale `VS::Audio`-Bindings bereit. Verwenden Sie `find_package(VeroScriptAudio 0.8.1 EXACT CONFIG REQUIRED)` und `VeroScript::Audio` oder das Sammelpaket `VeroScriptVisual` mit `COMPONENTS Audio`. Der Basisvertrag benötigt weder SDL noch Threads, Platform oder Core. Skript-Bindings erfordern den passenden Core und eine bereitgestellte Service-Factory. Installieren Sie den gewählten Provider für den Hardwarezugriff; SDL verwendet `audio/sdl3`, Vertrag `veroscript.audio`, Version 0.8.1.

Skriptabfragen für Fähigkeiten, Geräte, Stream-Zustände und unveränderliche Puffer sind `const`-Methoden und funktionieren mit schreibgeschützten Wert-Captures. Das Einreihen von Samples, das Auslesen aufgenommener Daten, das Ändern des Stream-Zustands und das Schließen von Streams erfordern einen beschreibbaren Empfänger; verwenden Sie für solche Callbacks `mutable` oder eine beschreibbare Referenz-Capture.

`COMPONENTS Bindings` → `VeroScript::AudioBindings` + `VeroScript::Core`.

## Puffer und Wiedergabe

Anwendungs-Samples sind endliche, verschachtelte `float32`-Werte mit 1..384000 Hz und 1..8 Kanälen; Skript-Arrays verwenden geprüfte `array<double>`. Ein Frame enthält ein Sample pro Kanal. Puffer sind auf 64 MiB begrenzt, während Frame-Anzahlen, Indizes und Warteschlangenbudgets `int64` verwenden. `Buffer::Create(rate,channels,samples)` gibt eine unveränderliche Kopie mit `FrameCount/SampleRate/Channels`, `GetSample(index)` und `GetSamples()` zurück. `Buffer::FromWav(array<uint8>)` decodiert geräteunabhängig Little-Endian-RIFF/WAVE-Daten als PCM 8/16/24/32 und IEEE-Float 32/64. Die Kanalreihenfolge der Datei bleibt erhalten; es wird keine Lautsprecherzuordnung abgeleitet. Komprimiertes WAV, Extensible/RF64/RIFX, MP3 und Ogg schlagen explizit fehl.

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

Streams starten pausiert. Die Geräte-ID null folgt dem Betriebssystem-Standard; IDs ungleich null verweisen auf eine physische Verbindung der gewählten Richtung. SDL konvertiert Anwendungs-Abtastrate und -Kanäle in das native Geräteformat und mischt getrennte Streams. `Queue(buffer)` erfordert ein passendes Anwendungsformat; `QueueSamples(samples)` akzeptiert direkt ein Array. Ein Wiedergabeüberlauf schlägt bereits vor der Übermittlung fehl. `Flush()` gibt das Resampler-Lookahead frei und wartet nicht auf den hörbaren Abschluss. `SetGain(0..16)`, `SetPaused(bool)`, `Clear()` und idempotentes `Close()` steuern ausschließlich den jeweiligen Stream.

## Aufnahme und Topologie

Öffnen Sie `Direction::Recording`, setzen Sie die Aufnahme fort und rufen Sie anschließend nicht-blockierend `Read(maxFrames)` auf, um einen unveränderlichen Puffer zu erhalten. Die Anzahl liegt zwischen 0 und dem Stream-Budget; nicht verfügbare Eingaben liefern einen leeren Puffer zurück. Ein nativer Aufnahmeüberlauf löscht ungelesene Samples und hält `Overflowed` bis zum Aufruf von `Clear()` gespeichert, sodass Anwendungsausgabe und Roheingabe auch dann begrenzt bleiben, wenn kein Skript abfragt. Skript-Callbacks werden niemals auf dem Audio-Thread ausgeführt. `GetState()` liefert einen Snapshot von `PendingFrames/Gain/Paused/Connected/Overflowed`; ausstehende Wiedergabe-Frames schließen Hardware- und Resampler-Latenz aus.

`GetDevices()` liefert einen Snapshot mit `Count` und `Get(index)`; Gerätefelder sind `Direction/DeviceId/Name/SampleRate/Channels`. `PollEvent()` liefert einen Snapshot von `Type/Device`: `None`, `DeviceAdded`, `DeviceRemoved`, `DeviceChanged` oder `TopologyReset`. Änderungen zwischen Abfragen können zusammengefasst werden; die anfängliche Liste dient nur der Aufzählung. Führen Sie nach `TopologyReset` eine erneute Aufzählung durch. Audio konsumiert keine Platform-Ereignisse und initialisiert weder Video noch Controller. Bei Trennung explizit gewählter Geräte ist ein Schließen und Neuöffnen erforderlich; das Standard-Routing folgt dem Host-Backend.

Verwenden Sie den Owner-Thread der Anwendung und halten Sie Laufzeit und Provider bis zum abschließenden `CollectRetired()` aktiv. Eine abschließende Freigabe auf fremden Threads wird verzögert. Das ausgelieferte SDK muss einen echten Audiotreiber enthalten; Mikrofonberechtigungen, Browser-Benutzergesten und Geräteverfügbarkeit bleiben Anforderungen der Zielplattform.

Siehe [VeroScriptSdl3 — Grundlagen — Audio](../../../../../Backend/VeroScriptSdl3/Resources/Docs/User/de-DE/index.md#audio-event-pumping).

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/de-DE/index.md)

[en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
