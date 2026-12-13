# VeroScriptGraphics

Vedere [VeroScriptSdl3](../../../../../Backend/VeroScriptSdl3/Resources/Docs/Developer/it-IT/index.md#provider-boundary).

## Compilazione dei contratti nativi

Eseguire questi comandi dalla radice del repository per compilare i contratti pubblici senza adattatori script. L’esecuzione degli script richiede inoltre un provider e un host che registri i corrispondenti adattatori `RegisterScriptBindings` con il Core corrispondente.

```sh
cmake -S . -B build/visual-contracts -DVEROSCRIPT_BUILD_PLATFORM=ON -DVEROSCRIPT_BUILD_GRAPHICS=ON -DVEROSCRIPT_VISUAL_SCRIPT_BINDINGS=OFF
cmake --build build/visual-contracts --config Release --target VeroScriptPlatform VeroScriptGraphics
```

## Manutenzione e verifica

[SDL3](../../../../../Backend/VeroScriptSdl3/Resources/Docs/Developer/it-IT/index.md)

[README](../../../../README.md) · [Guida utente](../../User/it-IT/index.md)

## Ambiti di invio nativi opzionali

`IRenderSubmission2D` è un’interfaccia nativa opzionale, interrogata da `IRenderer2D` con `dynamic_cast`; non modifica la vtable esistente del renderer né l’API script. `SDL_GPU` la supporta e il modulo SDL3 la inoltra. `BeginSubmission` rifiuta l’annidamento; `EndSubmission` invia passaggi consecutivi su quel renderer. `CancelSubmission` è idempotente e deve essere usata anche in caso di errori o eccezioni. Tutte le chiamate rimangono sul thread proprietario e le risorse rimangono aperte fino al termine dell’ambito. Terminare l’ambito prima che un altro renderer ne consumi l’output. Durante un ambito, `bPresented` di `RenderSurface` segnala l’acquisizione dell’immagine; un `EndSubmission` riuscito conferma l’invio, non il completamento GPU né la visualizzazione. L’annullamento dopo l’acquisizione di un’immagine swapchain segue comunque le regole obbligatorie di invio del provider.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/Developer/it-IT/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
