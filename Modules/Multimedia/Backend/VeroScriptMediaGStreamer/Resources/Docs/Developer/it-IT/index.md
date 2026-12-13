# Manutenzione di VeroScriptMediaGStreamer

## Proprietà del codice e confini

Questo modulo backend detiene l’implementazione `gstreamer` di `VeroScript::Media`. La sua interfaccia pubblica è dichiarata in [`Public/VeroScriptMediaGStreamer.h`](../../../../Public/VeroScriptMediaGStreamer.h), mentre tutti gli header e le librerie GStreamer rimangono privati in `Private/VeroScriptMediaGStreamer.cpp`. Il rilevamento dell’SDK verifica `VEROSCRIPT_GSTREAMER_ROOT`, le variabili Windows `GSTREAMER_1_0_ROOT_MSVC_{X86_64,ARM64,X86}`, `pkg-config` (`gstreamer-1.0`, `gstreamer-app-1.0`, `gstreamer-video-1.0`, `gstreamer-audio-1.0`, `gstreamer-pbutils-1.0`) e i prefissi framework/Homebrew su macOS.

## Compilazione, target e verifica

Compilato come libreria statica `VeroScriptMediaGStreamer` (`VeroScript::MediaGStreamer`, collegata a `VeroScript::Media`) dietro `VEROSCRIPT_BUILD_MEDIA_GSTREAMER=OFF`, compila correttamente sia con SDK presente (`VEROSCRIPT_GSTREAMER_HAS_SDK=1`) sia in modalità diagnostica di fallback (`0`). Si installa sotto il componente `VeroScriptMediaGStreamer` insieme a `Resources/Licenses/NOTICE.txt` (`licenses/GStreamer`). I test risiedono in [`Resources/Tests/MediaGStreamerTests.cpp`](../../../Tests/MediaGStreamerTests.cpp) (`VeroScriptMediaGStreamerTests`), con `PATH` e `GST_PLUGIN_PATH` configurati automaticamente sui test Windows quando l’SDK viene rilevato.

I confini condivisi dei provider, i requisiti di ricompilazione, la verifica e la gestione delle risorse legali sono descritti in [Manutenzione multimediale](../../../../../../../../Resources/Docs/Developer/it-IT/multimedia.md).

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [Guida utente](../../User/it-IT/index.md)
- [Standard](../../../../../../../../Resources/Docs/Standards/it-IT/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/Developer/it-IT/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
