# Wartung von VeroScriptFont

## Quellcode-Verantwortung und Verifikation

Dieses Modul verwaltet Verträge für Schriftarten, Shaping und Text-Layout. Seine öffentliche Schnittstelle ist in [`Public/VeroScriptFontLayout.h`](../../../../Public/VeroScriptFontLayout.h) deklariert; die modulspezifischen Eingaben befinden sich in [`Resources/Tests`](../../../Tests).

Gemeinsame Provider-Grenzen, Rebuild-Anforderungen, Verifikation und der Umgang mit rechtlichen Ressourcen werden in der [Multimedia-Wartung](../../../../../../../Resources/Docs/Developer/de-DE/multimedia.md) gepflegt.

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [Benutzerhandbuch](../../User/de-DE/index.md)
- [Standards](../../../../../../../Resources/Docs/Standards/de-DE/GENERAL.md)

<a id="font-layout-maintenance"></a>

Unveränderliche Layouts behalten ihren Text und den gewählten Dienst bei. Ihr synchronisierter Zeilen-Run-Cache fasst höchstens vier unveränderliche Analysen; gestaltete Fragmente wählen sich schneidende logische Runs aus. Überspringen Sie die UTF-8-Validierung nur dann, wenn ein validiertes Layout exakt diesen Puffer und diese Länge besitzt. Bewahren Sie die Cluster-Bereichsvalidierung und Glyphenreihenfolge beim Fallback-Shaping. `VeroScriptFontContractTests` und `VeroScriptFontLayoutContractTests` verwenden Mocks ohne konkreten Provider; Backend-Korpus- und Skripttests gehören zu FontBackend. Bindings müssen explizit eine VM auswählen, statt von Core-privaten Test-Headern abzuhängen.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/Developer/de-DE/index.md)

[en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
