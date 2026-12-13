# iOS — Embedding mobile sperimentale

L'XCFramework statico sperimentale supporta iOS 15+, arm64 per dispositivo e arm64/x86_64 per simulatore. Importa `VeroScriptIOS` e collega Foundation/libc++; non incorporarlo come framework dinamico. Preserva la gerarchia `assets/stdlib` nel bundle dell'app e verifica gli URL delle risorse. `VSMConfiguration` copia le impostazioni e `sourceResources`; ricrea il motore per gli aggiornamenti. Usa etichette di file assolute corrispondenti agli import e una cache scrivibile di proprietà dell'app, mai il bundle in sola lettura. Esegui su una coda worker; ARC deve mantenere vivo il motore per tutta la durata di esecuzione/annullamento. Ogni chiamata crea uno stato nuovo; annulla e attendi il completamento prima del rilascio. `outputUTF8`/`diagnosticsUTF8` sono `NSData`, preservano NUL e possono terminare a metà carattere in caso di troncamento. Questo SDK resta sperimentale. Verifica l'integrazione della tua applicazione sui simulatori e sui dispositivi fisici previsti prima della distribuzione.

[Embedding mobile sperimentale](../../../../../../Mobile/VeroScriptMobile/Resources/Docs/User/it-IT/index.md)

## Localizzazione mobile esplicita

[Localizzazione mobile esplicita](../../../../../../Mobile/VeroScriptMobile/Resources/Docs/User/it-IT/index.md)

## Limiti di archiviazione byte gestita

`VSMConfiguration.maxBufferBytes` limita un singolo buffer di byte gestito; `VSMConfiguration.maxRetainedBytes` limita lo storage di supporto trattenuto. I valori predefiniti sono rispettivamente 16 MiB e 32 MiB; zero disabilita il limite corrispondente. Impostali prima di creare `VSMEngine`; il motore copia la propria configurazione.

## Esecuzione nativa controllata e AOT statico

Consulta [Embedding mobile sperimentale — Esecuzione nativa controllata e AOT statico](../../../../../VeroScriptMobile/Resources/Docs/User/it-IT/index.md#mobile-jit-selection).

Consulta [Embedding mobile sperimentale — Esecuzione nativa controllata e AOT statico](../../../../../VeroScriptMobile/Resources/Docs/User/it-IT/index.md#mobile-core-aot).

<a id="ios-native-selection"></a>

Su iOS, crea un programma tramite `VSMAotProgram.programWithFactory:error:` e configura `VSMConfiguration.aotPrograms` / `aotProgramId`; esegui il pacchetto generato con `executePackage`. I cataloghi trattengono i propri programmi; il codice di ingresso deve rimanere collegato staticamente e gli ID non contengono mai indirizzi di funzione. `VSMAotProgramFactory` riceve puntatori di output non nulli i cui puntatori di programma/errore possono essere nulli. La factory restituisce `vs_interop_status`; il metodo Objective-C restituisce un programma nullable e può fornire un NSError tramite il parametro di errore opzionale. Controlla il programma restituito prima dell'uso; se è nil, ispeziona l'NSError quando è stato fornito un output di errore.

## Risorse del bundle ed esecuzione

<a id="ios-application-resources"></a>

Per un'applicazione compilata, usa la CLI desktop corrispondente per creare il contenitore pubblico `.vsapp`. Includilo nel bundle dell'app e passa i suoi byte come `NSData` a `executePackage:fileLabel:error:` sulla coda worker. Usa un'etichetta di file assoluta. Consulta [Pacchetti e distribuzione](../../../../../../../../VeroScriptCli/Resources/Docs/User/it-IT/packages.md).

Collega il `VeroScriptIOS.xcframework` statico con Foundation/libc++; il suo modulo espone anche `VeroScriptInterop.h` per i consumer C ABI. Copia la libreria standard senza appiattire le sue directory. Nell'esempio, `stdlibURL` è l'URL verificato di tale directory distribuita e `cacheURL` è una directory esistente, scrivibile e di proprietà dell'app. Chiama su una coda worker dell'host. Il motore copia la configurazione, inclusi `sourceResources`; le etichette virtuali assolute devono corrispondere agli import. Ricrea il motore quando le risorse cambiano.

```objc
@import VeroScriptIOS;

// Call on a host worker queue after validating both URLs.
static VSMExecutionResult* RunExample(NSURL* stdlibURL, NSURL* cacheURL, NSError** error)
{
	VSMConfiguration* config = [VSMConfiguration new];
	config.stdlibDirectory = stdlibURL.path;
	config.cacheDirectory = cacheURL.path;
	VSMEngine* engine = [[VSMEngine alloc] initWithConfiguration:config error:error];
	if (!engine)
	{
		return nil;
	}
	NSData* source = [@"void main(){print(42);}" dataUsingEncoding:NSUTF8StringEncoding];
	return [engine executeSource:source fileLabel:@"/veroscript/scripts/main.vs" error:error];
}
```

Per questo sorgente, un risultato riuscito ha `success == YES`, codice di uscita 0 e byte `outputUTF8` `0x34 0x32 0x0A`. Un risultato nil indica un errore API: ispeziona l'NSError quando richiesto. Un risultato non nil con `success == NO` trasporta diagnostica o informazioni di errore dello script. Mantieni l'output come NSData quando è importante preservare NUL o un suffisso UTF-8 troncato. Questi esempi descrivono il comportamento atteso e non sostituiscono l'accettazione dell'applicazione.

## SDK opzionali P2P, DataChannel e GUI mobile

- **P2P e DataChannel (`MOBILE-01`)**: l'SDK mobile iOS P2P/DataChannel opzionale distribuisce un XCFramework statico a 3 slice (`arm64` dispositivo, `arm64` simulatore, `x86_64` simulatore) compatibile con `VeroScriptIOS` e la Bytecode VM.
- **App GUI mobile / RmlUi / SDL3 (`MOBILE-03`)**: le app GUI iOS integrano le slice mobile RmlUi/SDL3 tramite il target host `VeroScriptIOSGuiApp`. La validazione cross-build, l'esecuzione su iOS Simulator e l'esecuzione su dispositivo fisico sono tracciate separatamente (`MOBILE-02`).

<!-- docs-navigation -->

---

[Documentazione utente](../../../../../../../../Resources/Docs/User/it-IT/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
