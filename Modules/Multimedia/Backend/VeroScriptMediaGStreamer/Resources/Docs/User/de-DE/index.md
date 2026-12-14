# Media GStreamer

## Dienst verwenden

`VeroScript::Media::GStreamer` stellt den `gstreamer`-Provider für `VeroScript::Media` über eine `playbin3`-Pipeline mit `videoconvert ! video/x-raw,format=RGBA ! appsink` und Ereignisverarbeitung über den Message-Bus bereit.

Rufen Sie `ProbeRuntime()` auf, um `FRuntimeDiagnostics` zu prüfen (SDK-Verfügbarkeit, initialisierte GStreamer-Version und etwaige fehlende Plugins), `CreateService(Options, Error)`, um direkt einen Dienst zu instanziieren, oder `RegisterProvider()`, um `gstreamer` in `Media::GetGlobalProviderRegistry()` zu registrieren. `FProviderOptions` konfiguriert `AudioSinkElementName`, `AppSinkMaxBuffers` (Standard: 3) und `bSyncVideoToClock` (Standard: `true`). Wenn eine Sitzung einen `IAudioOutputSink` bereitstellt, werden decodierte PCM-Daten an die Host-Senke statt an die Standard-Audio-Senke von GStreamer geleitet.

## SDK und Integration

```cmake
find_package(VeroScriptMediaGStreamer 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::MediaGStreamer)
```

Paketname: `vs-media-gstreamer`. Aktivieren Sie das Modul mit `-DVEROSCRIPT_BUILD_MEDIA_GSTREAMER=ON` (Standard `OFF`) und geben Sie `-DVEROSCRIPT_GSTREAMER_ROOT=<path>` an, um gegen ein isoliertes GStreamer-SDK zu linken (oder lassen Sie `pkg-config` bzw. macOS-Frameworks eine Systeminstallation erkennen). Ist zur Konfigurationszeit kein GStreamer-SDK vorhanden, baut das Modul einen Laufzeit-Diagnose-Fallback (`VEROSCRIPT_GSTREAMER_HAS_SDK=0`), der klare Fehlermeldungen zum fehlenden SDK liefert, ohne den Build zu unterbrechen.

- [Media](../../../../../../VeroScriptMedia/Resources/Docs/User/de-DE/index.md) · [GUI Media](../../../../../../VeroScriptGuiMedia/Resources/Docs/User/de-DE/index.md)
- [Audio](../../../../../../VeroScriptAudio/Resources/Docs/User/de-DE/index.md) · [GUI](../../../../../../VeroScriptGui/Resources/Docs/User/de-DE/index.md)

## Plattformunterstützung und Lizenzierung

Unterstützt Windows (MSVC `x86_64` / `arm64` / `x86` über `VEROSCRIPT_GSTREAMER_ROOT` oder `GSTREAMER_1_0_ROOT_MSVC_*`), Linux (`pkg-config`) und macOS (`pkg-config`, `/Library/Frameworks/GStreamer.framework`, Homebrew oder `VEROSCRIPT_GSTREAMER_ROOT`). Der VeroScript-Wrapper-Code steht unter der MIT-Lizenz (`LICENSE`). GStreamer-Kern und -Plugins stehen überwiegend unter der LGPL-2.1-or-later (mit optionalen Plugin-Sammlungen unter anderen Open-Source-Lizenzen); Anwendungen, die GStreamer-Binärdateien bündeln, müssen die Lizenzbedingungen ihrer gewählten GStreamer-Distribution einhalten (siehe [`NOTICE.txt`](../../../../Resources/Licenses/NOTICE.txt)).

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/User/de-DE/index.md)

[en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
