# Multimedia-Pflege

Dieser gemeinsame Maintainer-Leitfaden verantwortet die Anbietergrenzen und Verifikationsverfahren über alle Multimedia-Module hinweg. Öffentliches Verhalten und APIs verbleiben im Benutzerhandbuch jedes Moduls; Implementierungsdetails verbleiben in seinem Entwicklerhandbuch.

Halten Sie öffentliche Header unabhängig von Drittanbietertypen. Generische Verträge gehören zu ihrem jeweiligen Medienmodul; konkrete Bibliotheken und originale Lizenzhinweise gehören zum ausgewählten Backend. Bewahren Sie Fehler-/Ausgabe- und Eigentumsverträge bei der Aktualisierung eines Anbieters. Erstellen Sie Anbieter und Verbraucher nach einer Änderung des Dienstvertrags oder der Core-Identität gemeinsam neu.

Verwenden Sie den CMake-Einstieg des Moduls und die in dessen `CMakeLists.txt` registrierten Tests, sofern eine Ausführung zulässig ist. Validieren Sie installierte CMake-Verbraucher, optionale Skript-/Native-Provider-Verbraucher sowie jede beanspruchte Plattform separat. Statische Dokument- und Ressourcenprüfungen zertifizieren weder Rendering noch Schriftarten, Geräte, mobile Ziele oder IDE-Integration. Halten Sie temporäre Messwerte aus Benutzerhandbüchern fern.

Bewahren Sie die Originallizenzen und gepinnten Quellverzeichnisse jeder weiterverbreiteten Abhängigkeit. Rechtstexte von Drittanbietern behalten ihre Originalsprache.

Für Quell-Builds mit aktivierten Core-Bindungen befolgen Sie die [Core-SDK-Auswahl](../../../../VeroScript/Resources/Docs/Developer/de-DE/build-and-assets.md#source-core-sdk-selection).

## Modulleitfäden

| Modul | Nutzung | Wartung |
| --- | --- | --- |
| VeroScriptPlatform | [Benutzer](../../../../Modules/Multimedia/VeroScriptPlatform/Resources/Docs/User/de-DE/index.md) | [Entwickler](../../../../Modules/Multimedia/VeroScriptPlatform/Resources/Docs/Developer/de-DE/index.md) |
| VeroScriptGraphics | [Benutzer](../../../../Modules/Multimedia/VeroScriptGraphics/Resources/Docs/User/de-DE/index.md) | [Entwickler](../../../../Modules/Multimedia/VeroScriptGraphics/Resources/Docs/Developer/de-DE/index.md) |
| VeroScriptAudio | [Benutzer](../../../../Modules/Multimedia/VeroScriptAudio/Resources/Docs/User/de-DE/index.md) | [Entwickler](../../../../Modules/Multimedia/VeroScriptAudio/Resources/Docs/Developer/de-DE/index.md) |
| VeroScriptImage | [Benutzer](../../../../Modules/Multimedia/VeroScriptImage/Resources/Docs/User/de-DE/index.md) | [Entwickler](../../../../Modules/Multimedia/VeroScriptImage/Resources/Docs/Developer/de-DE/index.md) |
| VeroScriptFont | [Benutzer](../../../../Modules/Multimedia/VeroScriptFont/Resources/Docs/User/de-DE/index.md) | [Entwickler](../../../../Modules/Multimedia/VeroScriptFont/Resources/Docs/Developer/de-DE/index.md) |
| VeroScriptGui | [Benutzer](../../../../Modules/Multimedia/VeroScriptGui/Resources/Docs/User/de-DE/index.md) | [Entwickler](../../../../Modules/Multimedia/VeroScriptGui/Resources/Docs/Developer/de-DE/index.md) |
| VeroScriptSdl3 | [Benutzer](../../../../Modules/Multimedia/Backend/VeroScriptSdl3/Resources/Docs/User/de-DE/index.md) | [Entwickler](../../../../Modules/Multimedia/Backend/VeroScriptSdl3/Resources/Docs/Developer/de-DE/index.md) |
| VeroScriptStb | [Benutzer](../../../../Modules/Multimedia/Backend/VeroScriptStb/Resources/Docs/User/de-DE/index.md) | [Entwickler](../../../../Modules/Multimedia/Backend/VeroScriptStb/Resources/Docs/Developer/de-DE/index.md) |
| VeroScriptFontBackend | [Benutzer](../../../../Modules/Multimedia/Backend/VeroScriptFontBackend/Resources/Docs/User/de-DE/index.md) | [Entwickler](../../../../Modules/Multimedia/Backend/VeroScriptFontBackend/Resources/Docs/Developer/de-DE/index.md) |
| VeroScriptRmlUi | [Benutzer](../../../../Modules/Multimedia/Backend/VeroScriptRmlUi/Resources/Docs/User/de-DE/index.md) | [Entwickler](../../../../Modules/Multimedia/Backend/VeroScriptRmlUi/Resources/Docs/Developer/de-DE/index.md) |
| VeroScriptMedia | [Benutzer](../../../../Modules/Multimedia/VeroScriptMedia/Resources/Docs/User/de-DE/index.md) | [Entwickler](../../../../Modules/Multimedia/VeroScriptMedia/Resources/Docs/Developer/de-DE/index.md) |
| VeroScriptMediaGStreamer | [Benutzer](../../../../Modules/Multimedia/Backend/VeroScriptMediaGStreamer/Resources/Docs/User/de-DE/index.md) | [Entwickler](../../../../Modules/Multimedia/Backend/VeroScriptMediaGStreamer/Resources/Docs/Developer/de-DE/index.md) |
| VeroScriptCEF | [Benutzer](../../../../Modules/Multimedia/VeroScriptCEF/Resources/Docs/User/de-DE/index.md) | [Entwickler](../../../../Modules/Multimedia/VeroScriptCEF/Resources/Docs/Developer/de-DE/index.md) |
| VeroScriptWebView | [Benutzer](../../../../Modules/Multimedia/VeroScriptWebView/Resources/Docs/User/de-DE/index.md) | [Entwickler](../../../../Modules/Multimedia/VeroScriptWebView/Resources/Docs/Developer/de-DE/index.md) |
| VeroScriptWebViewBackend | [Benutzer](../../../../Modules/Multimedia/Backend/VeroScriptWebViewBackend/Resources/Docs/User/de-DE/index.md) | [Entwickler](../../../../Modules/Multimedia/Backend/VeroScriptWebViewBackend/Resources/Docs/Developer/de-DE/index.md) |
| VeroScriptGuiMedia | [Benutzer](../../../../Modules/Multimedia/VeroScriptGuiMedia/Resources/Docs/User/de-DE/index.md) | [Entwickler](../../../../Modules/Multimedia/VeroScriptGuiMedia/Resources/Docs/Developer/de-DE/index.md) |
| VeroScriptGuiCEF | [Benutzer](../../../../Modules/Multimedia/VeroScriptGuiCEF/Resources/Docs/User/de-DE/index.md) | [Entwickler](../../../../Modules/Multimedia/VeroScriptGuiCEF/Resources/Docs/Developer/de-DE/index.md) |
| VeroScriptGuiWebView | [Benutzer](../../../../Modules/Multimedia/VeroScriptGuiWebView/Resources/Docs/User/de-DE/index.md) | [Entwickler](../../../../Modules/Multimedia/VeroScriptGuiWebView/Resources/Docs/Developer/de-DE/index.md) |

Die Installation von GUI- und Foundation-Aggregatkomponenten verwendet `block(SCOPE_FOR VARIABLES ...)`-Gültigkeitsbereiche aus CMake 3.25+. Stellen Sie jede verschachtelte Komponentenauswahl wieder her, während `CMAKE_INSTALL_MANIFEST_FILES` und `CMAKE_ABSOLUTE_DESTINATION_FILES` weitergegeben werden. Dies hält die Abhängigkeitsinstallation und ihr Dateiverzeichnis über verschachtelte Gui-/RmlUi-/Ressourcenkomponenten hinweg intakt; installierte SDK-Verbraucher und die abschließende Release-Filterung bleiben separate Prüfungen.

<!-- docs-navigation -->

---

[Dokumentationspflege](index.md)

[en-US](../en-US/multimedia.md) · [de-DE](multimedia.md) · [es-ES](../es-ES/multimedia.md) · [fr-FR](../fr-FR/multimedia.md) · [it-IT](../it-IT/multimedia.md) · [ja-JP](../ja-JP/multimedia.md) · [ko-KR](../ko-KR/multimedia.md) · [pt-BR](../pt-BR/multimedia.md) · [ru-RU](../ru-RU/multimedia.md) · [zh-CN](../zh-CN/multimedia.md) · [zh-TW](../zh-TW/multimedia.md)
