# Embedding mobile sperimentale

Gli adattatori Android e iOS restano sperimentali. Usa artefatti SDK corrispondenti al tuo target e valida la tua applicazione nel suo ambiente di distribuzione effettivo. `FSessionOptions` fornisce una directory assoluta della libreria standard e uno snapshot delle risorse sorgente. Sono consentiti percorsi reali o virtuali purché ogni sorgente virtuale sia fornita tramite `Sources`; usa le stesse etichette assolute per l'ingresso e gli import relativi. Una directory cache opzionale deve essere reale, scrivibile e assoluta; un valore vuoto la disabilita. Ricrea il runner dopo aver aggiornato le risorse.

```cpp
VeroScript::Mobile::FSessionOptions options;
options.StdlibDirectory = "/app/resources/stdlib";
VeroScript::Mobile::FRunner runner(std::move(options));
auto result = runner.Execute("int main(){ print(42); return 0; }", "/app/scripts/main.vs");
```

`FRunner` consente una sola esecuzione alla volta e crea una nuova sessione per ogni chiamata, quindi le variabili globali non persistono. Le chiamate di esecuzione sono sincrone. Su piattaforme Android e Apple, l'esecuzione può usare un worker interno; i callback dell'host non devono presupporre il thread chiamante o il thread UI. La costruzione e l'esecuzione possono leggere risorse o compilare: pianificale fuori dal thread UI. Un altro thread può richiedere l'annullamento finché l'oggetto rimane in vita. Attendi il completamento delle chiamate di esecuzione/annullamento prima della distruzione. La creazione, le chiamate ordinarie e la distruzione di `FSession` appartengono al suo thread creatore, per il quale l'host deve fornire almeno 8 MiB di stack nativo del compilatore; il suo annullamento rimane bloccato (latched). I callback devono applicare i propri permessi e il proprio annullamento. L'annullamento non interrompe preventivamente la compilazione né termina forzatamente un callback nativo bloccato.

Quando la cache è abilitata, il contenuto dei sorgenti di ingresso e importati partecipa all'invalidazione. Un hit riutilizza il bytecode ma può comunque caricare e analizzare le risorse per verificarne l'identità corrente; non presupporre zero lavoro iniziale di compilazione. Le cache inutilizzabili o corrotte eseguono il fallback al normale percorso di compilazione.

Valori predefiniti: VM, 1.000.000 istruzioni, 100 ms e profondità di chiamata 256. È consentito solo l'output su console; input, file, accesso all'ambiente, cambi di directory e task sono disabilitati. Output e diagnostica condividono 1 MiB; gli errori trattengono al massimo 64 KiB. Le risorse sorgente e ciascun ingresso hanno un budget di 16 MiB, con al massimo 4096 risorse e percorsi di 4096 byte. Questi sono limiti di input/output, non una quota dell'heap della VM o una sandbox completa. Gli host mobile caricano esplicitamente i cataloghi estratti con `vs_interop_locale_load_catalog_directory` e selezionano una lingua; non esiste scoperta automatica delle risorse tramite ambiente, cwd o directory adiacente all'eseguibile. Senza cataloghi, la diagnostica resta in inglese. I dispositivi e i simulatori iOS vietano librerie JIT dinamiche ed emissione nativa.

Quando colleghi l'SDK CMake mobile, seleziona il pacchetto per la tua piattaforma e usa la slice corrispondente e i componenti inclusi. `mobile-native-sdk.json` registra le relative versioni in `bundledNativeVersions`. Un SDK C++ o Interop può richiedere una versione di Bytecode VM distinta dalla propria versione Core. Usa la versione VM registrata dal pacchetto.

## Localizzazione mobile esplicita

Gli SDK mobile forniscono cataloghi localizzati ma non li caricano implicitamente. Estrai/copia l'intero albero dei cataloghi in una directory reale di proprietà dell'app e caricalo prima di creare motori o eseguire script; non passare un percorso di asset APK o di sorgente virtuale. Le risorse AAR Android si trovano sotto `veroscript/localization`; le risorse SDK iOS si trovano sotto `assets/localization`. Android espone `VeroScriptEngine.loadCatalogDirectory(path)` e `setLanguage(tag)`; entrambi restituiscono un booleano di successo. iOS/C++ usano `vs_interop_locale_load_catalog_directory` e `vs_interop_locale_set_language`. Rilascia i buffer di errore con `vs_interop_buffer_destroy`. Controlla ogni valore restituito. La selezione vale per l'intero processo, non per singolo motore, e un errore preserva la selezione precedente. Senza cataloghi, i messaggi sconosciuti restano in inglese. La diagnostica di compilazione e gli errori di validazione dell'adattatore usano la stessa selezione; l'output del programma rimane invariato. Gli errori di allocazione possono mantenere il fallback in inglese. I dettagli degli errori del sistema operativo possono seguire la lingua della libreria di sistema anche quando il contesto dell'adattatore è tradotto.

## Limiti di archiviazione byte gestita

Il valore predefinito è 16 MiB per buffer e 32 MiB di byte trattenuti. Le opzioni mobile del Core espongono `MaxBufferBytes` e `MaxRetainedBytes`; zero significa illimitato. Queste quote coprono la capacità posseduta e lo storage di byte esterno, inclusi i picchi di crescita, non l'intero heap della VM. Gli indirizzi nativi sono disabilitati dalla policy predefinita solo console.

## Esecuzione nativa controllata e AOT statico

<a id="mobile-jit-selection"></a>

La VM rimane il valore predefinito su mobile. Android può selezionare esplicitamente un AAR `vs-asmjit` opzionale con un file o una directory JIT. Mantieni esattamente una `libc++_shared.so` corrispondente; un'app che usa un percorso JIT su filesystem deve estrarre le librerie native (`jniLibs.useLegacyPackaging = true` nell'app). I dispositivi e i simulatori iOS vietano il JIT dinamico.

<a id="mobile-core-aot"></a>

`CompileSourceToCoreAot` / `GenerateCoreAotSourceBundle` in `VeroScriptCppCoreAot.h` producono C++ target, byte esatti `.vsapp` / `.vsbc` e JSON di copertura. Compila l'output con l'SDK target, seleziona Mixed ed esegui il pacchetto esatto. Funzioni non supportate, inizializzazione di moduli e campi usano la VM; la modalità nativa rigorosa rifiuta il lavoro non coperto. Questo profilo mantiene la semantica del Core e differisce dall'esportazione sorgente autonoma.

API di piattaforma: [Android](../../../../../VeroScriptAndroid/Resources/Docs/User/it-IT/index.md#android-native-selection) · [iOS](../../../../../VeroScriptIOS/Resources/Docs/User/it-IT/index.md#ios-native-selection).

Consulta [Backend JIT opzionale — Esecuzione nativa controllata e AOT statico](../../../../../../../../Modules/Execution/VeroScriptAsmJit/Resources/Docs/User/it-IT/index.md#controlled-native-execution).

Il pacchetto SDK mobile completo fornisce `aot/include` per compilare il C++ generato: header pubblici dei servizi Core e l'identità di build target corrispondente. Aggiungilo insieme agli header Interop. Si tratta di un bundle di header; mantieni un solo runtime Interop collegato. Un'installazione solo AAR necessita separatamente di questo bundle corrispondente.

La selezione della VM è indipendente da `ExecutionBackend` e JIT. Un valore vuoto di `FSessionOptions.VmBackendPath` mantiene la VM statica assemblata esplicitamente; un valore non vuoto deve indicare un file/directory di libreria nativa assoluto, e un errore non effettua mai fallback. Il costruttore Android completo accetta `vmBackendPath`; iOS espone `VSMConfiguration.vmBackendPath` e mantiene per impostazione predefinita l'assemblaggio statico.

## Embedding mobile multilinguaggio

Oltre agli host nativi C++, Android e iOS, l'embedding mobile è disponibile per altri linguaggi host:

- **C# / MAUI**: [C# / MAUI su Android e iOS](../../../../../../../Language/CSharp/Resources/Docs/User/it-IT/mobile.md) (`VeroScript.CSharp` su `net10.0-android` e `net10.0-ios`).
- **Python**: [Python su Android e iOS](../../../../../../../Language/Python/Resources/Docs/User/it-IT/mobile.md) (SDK di embedding mobile CPython 3.13/3.14/3.15).
- **JavaScript / TypeScript, Lua, Rust e Visual Basic**: [Adattatori di linguaggio](../../../../../../../../Resources/Docs/User/it-IT/toolchain/source-adapters.md) ([JavaScript](../../../../../../../../Resources/Docs/User/it-IT/toolchain/source-adapters.md#javascript) / [TypeScript](../../../../../../../../Resources/Docs/User/it-IT/toolchain/source-adapters.md#typescript) tramite `veroscript-react-native`, [Lua](../../../../../../../../Resources/Docs/User/it-IT/toolchain/source-adapters.md#lua) CMake statico, [Rust](../../../../../../../../Resources/Docs/User/it-IT/toolchain/source-adapters.md#rust) `veroscript-sys` e [Visual Basic](../../../../../../../../Resources/Docs/User/it-IT/toolchain/source-adapters.md#visual-basic) `net10.0-android` / `net10.0-ios`).
- **Java**: l'SDK Java desktop non è una distribuzione mobile. Per Android, usa [VeroScriptAndroid](../../../../../VeroScriptAndroid/Resources/Docs/User/it-IT/index.md); iOS non dispone di un runtime JVM.

<!-- docs-navigation -->

---

[Documentazione utente](../../../../../../../../Resources/Docs/User/it-IT/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
