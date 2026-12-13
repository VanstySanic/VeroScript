# Media GStreamer

## Uso del servizio

`VeroScript::Media::GStreamer` fornisce il provider `gstreamer` per `VeroScript::Media` utilizzando una pipeline `playbin3` con `videoconvert ! video/x-raw,format=RGBA ! appsink` e gestione degli eventi sul message bus.

Chiamare `ProbeRuntime()` per ispezionare `FRuntimeDiagnostics` (disponibilità dell’SDK, versione inizializzata di GStreamer ed eventuali plugin mancanti), `CreateService(Options, Error)` per istanziare direttamente un servizio oppure `RegisterProvider()` per registrare `gstreamer` in `Media::GetGlobalProviderRegistry()`. `FProviderOptions` configura `AudioSinkElementName`, `AppSinkMaxBuffers` (predefinito 3) e `bSyncVideoToClock` (predefinito `true`). Quando una sessione fornisce un `IAudioOutputSink`, l’audio PCM decodificato viene instradato al sink dell’host invece che al sink audio predefinito di GStreamer.

## SDK e integrazione

```cmake
find_package(VeroScriptMediaGStreamer 0.7.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::MediaGStreamer)
```

Nome del pacchetto: `vs-media-gstreamer`. Abilitare con `-DVEROSCRIPT_BUILD_MEDIA_GSTREAMER=ON` (predefinito `OFF`) e specificare `-DVEROSCRIPT_GSTREAMER_ROOT=<path>` per collegare un SDK GStreamer isolato (oppure lasciare che `pkg-config` / i framework macOS rilevino un’installazione di sistema). Quando nessun SDK GStreamer è presente in fase di configurazione, il modulo compila un fallback diagnostico a runtime (`VEROSCRIPT_GSTREAMER_HAS_SDK=0`) che segnala chiaramente gli errori di SDK mancante senza interrompere la build.

- [Media](../../../../../../VeroScriptMedia/Resources/Docs/User/it-IT/index.md) · [GUI Media](../../../../../../VeroScriptGuiMedia/Resources/Docs/User/it-IT/index.md)
- [Audio](../../../../../../VeroScriptAudio/Resources/Docs/User/it-IT/index.md) · [GUI](../../../../../../VeroScriptGui/Resources/Docs/User/it-IT/index.md)

## Supporto piattaforme e licenze

Supporta Windows (MSVC `x86_64` / `arm64` / `x86` tramite `VEROSCRIPT_GSTREAMER_ROOT` o `GSTREAMER_1_0_ROOT_MSVC_*`), Linux (`pkg-config`) e macOS (`pkg-config`, `/Library/Frameworks/GStreamer.framework`, Homebrew o `VEROSCRIPT_GSTREAMER_ROOT`). Il codice wrapper di VeroScript è distribuito con licenza MIT (`LICENSE`). Il core e i plugin di GStreamer sono distribuiti principalmente sotto licenza LGPL-2.1-or-later (con set di plugin opzionali sotto altre licenze open source); le applicazioni che includono binari GStreamer devono rispettare i termini di licenza della distribuzione GStreamer scelta (vedere [`NOTICE.txt`](../../../../Resources/Licenses/NOTICE.txt)).

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/User/it-IT/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
