# Wartung von VeroScriptMediaGStreamer

## Quellcode-Verantwortung und Grenzen

Dieses Backend-Modul enthält die `gstreamer`-Implementierung für `VeroScript::Media`. Seine öffentliche Schnittstelle ist in [`Public/VeroScriptMediaGStreamer.h`](../../../../Public/VeroScriptMediaGStreamer.h) deklariert, und sämtliche GStreamer-Header und -Bibliotheken bleiben privat in `Private/VeroScriptMediaGStreamer.cpp`. Die SDK-Erkennung prüft `VEROSCRIPT_GSTREAMER_ROOT`, unter Windows `GSTREAMER_1_0_ROOT_MSVC_{X86_64,ARM64,X86}`, `pkg-config` (`gstreamer-1.0`, `gstreamer-app-1.0`, `gstreamer-video-1.0`, `gstreamer-audio-1.0`, `gstreamer-pbutils-1.0`) sowie macOS-Framework- und Homebrew-Präfixe.

## Build, Ziele und Verifikation

Das Modul wird als statische Bibliothek `VeroScriptMediaGStreamer` (`VeroScript::MediaGStreamer`, gelinkt gegen `VeroScript::Media`) hinter `VEROSCRIPT_BUILD_MEDIA_GSTREAMER=OFF` gebaut und kompiliert sauber sowohl im SDK-gestützten Modus (`VEROSCRIPT_GSTREAMER_HAS_SDK=1`) als auch im Diagnose-Fallback-Modus (`0`). Die Installation erfolgt unter der Komponente `VeroScriptMediaGStreamer` zusammen mit `Resources/Licenses/NOTICE.txt` (`licenses/GStreamer`). Tests befinden sich in [`Resources/Tests/MediaGStreamerTests.cpp`](../../../Tests/MediaGStreamerTests.cpp) (`VeroScriptMediaGStreamerTests`); unter Windows werden `PATH` und `GST_PLUGIN_PATH` für die Tests automatisch konfiguriert, wenn das SDK gefunden wird.

Gemeinsame Provider-Grenzen, Rebuild-Anforderungen, Verifikation und der Umgang mit rechtlichen Ressourcen werden in der [Multimedia-Wartung](../../../../../../../../Resources/Docs/Developer/de-DE/multimedia.md) gepflegt.

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [Benutzerhandbuch](../../User/de-DE/index.md)
- [Standards](../../../../../../../../Resources/Docs/Standards/de-DE/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/Developer/de-DE/index.md)

[en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
