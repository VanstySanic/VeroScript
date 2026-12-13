# VeroScriptGraphics

Siehe [VeroScriptSdl3](../../../../../Backend/VeroScriptSdl3/Resources/Docs/Developer/de-DE/index.md#provider-boundary).

## Build der nativen Verträge

Führen Sie diese Befehle im Stammverzeichnis des Repositorys aus, um die öffentlichen Verträge ohne Skript-Adapter zu bauen. Die Ausführung von Skripten erfordert zusätzlich einen Provider und einen Host, der die entsprechenden `RegisterScriptBindings`-Adapter beim passenden Core registriert.

```sh
cmake -S . -B build/visual-contracts -DVEROSCRIPT_BUILD_PLATFORM=ON -DVEROSCRIPT_BUILD_GRAPHICS=ON -DVEROSCRIPT_VISUAL_SCRIPT_BINDINGS=OFF
cmake --build build/visual-contracts --config Release --target VeroScriptPlatform VeroScriptGraphics
```

## Wartung und Verifikation

[SDL3](../../../../../Backend/VeroScriptSdl3/Resources/Docs/Developer/de-DE/index.md)

[README](../../../../README.md) · [Benutzerhandbuch](../../User/de-DE/index.md)

## Optionale native Submission-Scopes

`IRenderSubmission2D` ist eine optionale native Schnittstelle, die über `dynamic_cast` von `IRenderer2D` abgefragt wird; sie ändert weder die bestehende Renderer-Vtable noch die Skript-API. `SDL_GPU` unterstützt sie, und das SDL3-Modul leitet sie weiter. `BeginSubmission` lehnt Verschachtelung ab; `EndSubmission` übermittelt aufeinanderfolgende Durchläufe auf diesem Renderer. `CancelSubmission` ist idempotent und muss auch bei Fehlern oder Ausnahmen aufgerufen werden. Alle Aufrufe bleiben auf dem Owner-Thread, und Ressourcen bleiben geöffnet, bis der Scope endet. Beenden Sie den Scope, bevor ein anderer Renderer dessen Ausgabe konsumiert. Innerhalb eines Scopes meldet `bPresented` von `RenderSurface` den Erwerb des Bildes; ein erfolgreiches `EndSubmission` bestätigt die Übermittlung, nicht den Abschluss auf der GPU oder die Anzeige. Ein Abbruch nach dem Erwerb eines Swapchain-Bildes folgt weiterhin den verbindlichen Übermittlungsregeln des Providers.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/Developer/de-DE/index.md)

[en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
