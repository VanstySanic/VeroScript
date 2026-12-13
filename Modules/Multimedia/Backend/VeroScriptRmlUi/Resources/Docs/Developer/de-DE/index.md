# Wartung von VeroScriptRmlUi

## Quellcode-Verantwortung und Verifikation

Dieses Modul verwaltet den GUI-Rendering-, Layout- und Eingabe-Adapter sowie dessen eingebettete Abhängigkeiten. Seine öffentliche Schnittstelle ist in [`Public/VeroScriptRmlUi.h`](../../../../Public/VeroScriptRmlUi.h) deklariert; die modulspezifischen Eingaben befinden sich in [`Resources/Tests`](../../../Tests).

Gemeinsame Provider-Grenzen, Rebuild-Anforderungen, Verifikation und der Umgang mit rechtlichen Ressourcen werden in der [Multimedia-Wartung](../../../../../../../../Resources/Docs/Developer/de-DE/multimedia.md) gepflegt.

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [Benutzerhandbuch](../../User/de-DE/index.md)
- [Standards](../../../../../../../../Resources/Docs/Standards/de-DE/GENERAL.md)

Die Textmessung nutzt begrenzte Inhalts-Caches: Breiten umfassen Absatz- und Zeilenbereiche, Schreibrichtung, Sprache, Abstände, Kerning und die Revision des Fallback-Face; die Absatzanalyse verwendet zusätzlich den tatsächlichen Text-Layout-Dienst als Schlüssel. Das Neuerstellen eines unveränderlichen Absatzbesitzers erfordert keine erneute Analyse. Der Breiten-Cache pro Face ist auf 1.024 Einträge / 512 KiB begrenzt, die Absatzanalyse auf 2.048 Einträge / 8 MiB Text. Vollständiges Glyphen-, Caret- und Auswahl-Layout behält den regulären Shaping-Pfad bei.

Verschachtelte vertikale Container mit automatischer Höhe nutzen Block-Fluss mit privaten Gap-Elementen, um wiederholte intrinsische Messungen in verschachtelten Flex-Layouts zu vermeiden. Verborgene Kindelemente behalten ihren Platz; eingeklappte und schwebende Kindelemente treten nicht in diesen Fluss ein. Horizontale, Grid-, Wrap-, Splitter- und bearbeitbare Inhalts-Layouts behalten ihre spezialisierten Pfade bei. Affine lineare Farbverläufe mit zwei Stopps können Vertex-Farben verwenden; andere Farbverläufe bleiben bei der Rasterung. Isolierte Clip-Mask-Durchläufe nutzen begrenzte Scratch-Ziele und fallen bei unzureichendem Budget auf den allgemeinen Compositor zurück. Verschachtelte, weiche und invertierte Masken behalten die premultiplied Source-Over-Semantik bei.

Die zuletzt berechnete Absatzanalyse bleibt während ihrer Messung verfügbar, einschließlich einzelner Absätze, die größer als das LRU-Textbudget sind; sie wird durch die nächste Absatzanalyse ersetzt oder zusammen mit den Schriftressourcen freigegeben.

<a id="native-provider-maintenance"></a>

Das optionale `VeroScriptRmlUiModule` liefert den nativen GUI-Provider und muss zum Core-/Gui-Build passen. Halten Sie lokal gepatchte RmlUi-Header, die kompilierte Bibliothek sowie das Patch- und Hinweisverzeichnis synchron; mischen Sie keinen System-RmlUi-Build mit diesen Adapter-Headern. Der Datenpfad des nativen SDK benötigt den optionalen Core-Binding-Provider nicht. Font, Text-Layout, Image und Graphics bleiben auswählbare Abhängigkeiten; die Lebensdauer von Dienstinstanzen und Atlas-Fehler folgen dem öffentlichen RmlUi-Handbuch. Bewahren Sie diese Grenzen bei Änderungen an Ressourcen-Caches oder Synchronisation.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/Developer/de-DE/index.md)

[en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
