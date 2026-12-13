# Wartung von VeroScriptMedia

## Quellcode-Verantwortung und Grenzen

Dieses Modul verwaltet den backendunabhängigen Vertrag für die Medienwiedergabe (`IService`, `ISession`, `FVideoFrame`, `IAudioOutputSink`, `FSessionDeliveryGuard` und `FProviderRegistry`). Seine öffentliche Schnittstelle ist in [`Public/VeroScriptMedia.h`](../../../../Public/VeroScriptMedia.h) deklariert und muss frei von GStreamer-, FFmpeg-, GUI- oder Core-Abhängigkeiten bleiben, damit Provider und UI-Erweiterungen sauber entkoppelt bleiben.

## Build, Ziele und Verifikation

Wird als statische Bibliothek `VeroScriptMedia` (`VeroScript::Media`) gebaut, optional über `VEROSCRIPT_BUILD_MEDIA=OFF` (automatisch aktiviert durch `VEROSCRIPT_BUILD_MEDIA_GSTREAMER` oder `VEROSCRIPT_BUILD_GUI_MEDIA`). Die Installation erfolgt unter der Komponente `VeroScriptMedia` mit der exakt versionierten CMake-Konfiguration `VeroScriptMediaConfig.cmake`. Vertragstests befinden sich in [`Resources/Tests/MediaContractTests.cpp`](../../../Tests/MediaContractTests.cpp) (`VeroScriptMediaContractTests`).

Gemeinsame Provider-Grenzen, Rebuild-Anforderungen, Verifikation und der Umgang mit rechtlichen Ressourcen werden in der [Multimedia-Wartung](../../../../../../../Resources/Docs/Developer/de-DE/multimedia.md) gepflegt.

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [Benutzerhandbuch](../../User/de-DE/index.md)
- [Standards](../../../../../../../Resources/Docs/Standards/de-DE/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/Developer/de-DE/index.md)

[en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
