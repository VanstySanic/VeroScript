# VeroScriptPlatform

Vedere [VeroScriptSdl3](../../../../../Backend/VeroScriptSdl3/Resources/Docs/Developer/it-IT/index.md#provider-boundary).

## Compilazione dei contratti nativi

Eseguire questi comandi dalla radice del repository per compilare i contratti pubblici senza adattatori script. L’esecuzione degli script richiede inoltre un provider e un host che registri i corrispondenti adattatori `RegisterScriptBindings` con il Core corrispondente.

```sh
cmake -S . -B build/visual-contracts -DVEROSCRIPT_BUILD_PLATFORM=ON -DVEROSCRIPT_VISUAL_SCRIPT_BINDINGS=OFF
cmake --build build/visual-contracts --config Release --target VeroScriptPlatform
```

## Manutenzione e verifica

[SDL3](../../../../../Backend/VeroScriptSdl3/Resources/Docs/Developer/it-IT/index.md)

[README](../../../../README.md) · [Guida utente](../../User/it-IT/index.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/Developer/it-IT/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
