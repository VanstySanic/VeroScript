# Android — Embedding mobile sperimentale

L'AAR sperimentale supporta `arm64-v8a` e `x86_64`, API 26+, con VM e `c++_shared` dell'NDK. Aggiungi l'AAR fornito all'app e mantieni dipendenze native compatibili. Include `assets/veroscript/stdlib`, header Prefab C ABI e asset di licenza; inserisci gli script applicativi sotto `src/main/assets/scripts`. `scripts/helper.vs` corrisponde a `/veroscript/scripts/helper.vs`. Crea, esegui e chiudi su un thread worker; mantieni il riferimento al motore per `requestCancel()`. `executeAsset` legge il punto di ingresso, oppure usa `execute(source, absoluteLabel)`. Ogni esecuzione ha uno stato nuovo; l'esecuzione concorrente fallisce. `close()` attende ed è ripetibile; non chiamarlo in modo sincrono dal callback stesso del motore. Gli array di byte UTF-8 preservano NUL e i caratteri supplementari; controlla `outputTruncated`.

<a id="script-asset-labels"></a>

La libreria standard dell'SDK possiede le etichette virtuali sotto `/veroscript/stdlib/`. Scegli una radice separata per gli asset applicativi come `scripts`. Un asset in `assets/veroscript/scripts/helper.vs` corrisponde a `/veroscript/scripts/helper.vs`. Se percorsi di asset distinti corrispondono alla stessa etichetta, oppure un asset applicativo tenta di usare un'etichetta riservata, la costruzione del motore solleva una `IOException` con le informazioni sull'etichetta e sul percorso dell'asset in conflitto. Quando la radice applicativa si sovrappone all'albero degli asset dell'SDK, gli asset dell'SDK vengono letti una sola volta.

Importa il tipo [VeroScriptEngine](https://github.com/VanstySanic/VeroScript/blob/main/Extensions/Platform/Mobile/VeroScriptAndroid/src/main/java/com/vanstysanic/veroscript/android/VeroScriptEngine.java) dell'SDK. Il seguente frammento di metodo viene eseguito su un worker e presuppone che un `context` Android sia disponibile.

```java
try (VeroScriptEngine engine = new VeroScriptEngine(context.getAssets(), "scripts"))
{
	VeroScriptEngine.Result result = engine.executeAsset("scripts/main.vs");
	// Inspect result.success, output, diagnostics and outputTruncated.
}
```

[Embedding mobile sperimentale](../../../../../../Mobile/VeroScriptMobile/Resources/Docs/User/it-IT/index.md)

## Localizzazione mobile esplicita

[Localizzazione mobile esplicita](../../../../../../Mobile/VeroScriptMobile/Resources/Docs/User/it-IT/index.md)

## Limiti di archiviazione byte gestita

Android espone questi budget come argomenti finali `maxBufferBytes` / `maxRetainedBytes` del costruttore completo di `VeroScriptEngine`. Il tipo Java `long` trasporta il pattern di bit uint64; usa conteggi di byte positivi per i budget ordinari. I valori predefiniti sono 16 MiB / 32 MiB; zero è illimitato.

## Esecuzione nativa controllata e AOT statico

Consulta [Embedding mobile sperimentale — Esecuzione nativa controllata e AOT statico](../../../../../VeroScriptMobile/Resources/Docs/User/it-IT/index.md#mobile-jit-selection).

<a id="android-native-selection"></a>

Android accetta `ExecutionBackend`, `jitBackendPath`, un catalogo `AotPrograms` creato dall'applicazione e `aotProgramId`; usa `executePackage` per le applicazioni generate. Il bootstrap nativo utilizza `VeroScriptAndroid.h`. I cataloghi trattengono i propri programmi; il codice di ingresso generato deve rimanere collegato staticamente e gli ID non contengono mai indirizzi di funzione.

## SDK opzionali P2P, DataChannel e GUI mobile

- **P2P e DataChannel (`MOBILE-01`)**: l'SDK mobile Android P2P/DataChannel opzionale distribuisce slice native a 2 ABI (`arm64-v8a` / `x86_64`) allineate a 16 KiB compatibili con l'SDK Android di base e la Bytecode VM.
- **App GUI mobile / RmlUi / SDL3 (`MOBILE-03`)**: le applicazioni GUI Android combinano le slice native mobile RmlUi/SDL3 con i sorgenti host Java `SDLActivity` Android (`org.libsdl.app`) in un APK con pagine allineate a 16 KiB. La validazione cross-build, l'esecuzione su emulatore e l'esecuzione su dispositivo fisico sono tracciate separatamente (`MOBILE-02`).

<!-- docs-navigation -->

---

[Documentazione utente](../../../../../../../../Resources/Docs/User/it-IT/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
