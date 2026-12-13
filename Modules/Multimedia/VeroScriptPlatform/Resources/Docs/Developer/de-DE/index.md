# VeroScriptPlatform

Siehe [VeroScriptSdl3](../../../../../Backend/VeroScriptSdl3/Resources/Docs/Developer/de-DE/index.md#provider-boundary).

## Build der nativen Verträge

Führen Sie diese Befehle im Stammverzeichnis des Repositorys aus, um die öffentlichen Verträge ohne Skript-Adapter zu bauen. Die Ausführung von Skripten erfordert zusätzlich einen Provider und einen Host, der die entsprechenden `RegisterScriptBindings`-Adapter beim passenden Core registriert.

```sh
cmake -S . -B build/visual-contracts -DVEROSCRIPT_BUILD_PLATFORM=ON -DVEROSCRIPT_VISUAL_SCRIPT_BINDINGS=OFF
cmake --build build/visual-contracts --config Release --target VeroScriptPlatform
```

## Wartung und Verifikation

[SDL3](../../../../../Backend/VeroScriptSdl3/Resources/Docs/Developer/de-DE/index.md)

[README](../../../../README.md) · [Benutzerhandbuch](../../User/de-DE/index.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/Developer/de-DE/index.md)

[en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
