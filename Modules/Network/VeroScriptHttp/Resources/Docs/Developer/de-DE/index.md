# HTTP: Quellcode-Verantwortlichkeit

Http besitzt die Fassadenverträge für Anfragen/Antworten und Client/Server, die Protokoll-Bindings sowie seine Paketkonfiguration. Seine `Internal/`-Hooks verbinden die Provider für Curl-Client und Boost-Server; gemeinsame Transportverträge verbleiben in Network.

Gemeinsame Kontext-/Operations-Eigentümerschaft, Registry-Zusammensetzung, SDK-Grenzen und Build-Optionen werden in [Network](../../../../../VeroScriptNetwork/Resources/Docs/Developer/de-DE/index.md) gepflegt.

[CMakeLists.txt](../../../../CMakeLists.txt) · [README](../../../../README.md) · [Benutzer](../../User/de-DE/index.md)

<!-- docs-navigation -->

---

[Benutzer](../../User/de-DE/index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/de-DE/index.md)

[en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
