# CSharp — SDK mobile

Questa pagina è rivolta ai manutentori che compilano e pubblicano l'SDK mobile C#. Utilizza la stessa identità di progetto `VeroScriptCSharp.csproj` e di pacchetto `VeroScript.CSharp` per desktop e mobile. I target predefiniti sono .NET 8/9; `VeroScriptIncludeMobile=true` aggiunge entrambi i target .NET 10 Android/iOS. Android richiede API 26 con arm64-v8a/x86_64; iOS richiede 15.0 con dispositivo arm64 e simulatore arm64/x86_64. Il packaging abilitato per mobile richiede tutti e quattro i target gestiti, i workload corrispondenti e una radice nativa completa e verificata.

`prepare-native.py` consuma un AAR Android e l'SDK statico `VeroScriptIOS.xcframework` provenienti da questa revisione dei sorgenti. Questi input contengono Core/C++/Interop. L'applicazione C# non richiede un SDK CPython né il producer mobile Python. Non utilizza il wrapper JNI Java né un modulo JIT nativo. Prepara i file in una nuova directory, validala e poi crea il pacchetto.

## Preparazione dell'SDK nativo

```sh
gradle --project-dir Extensions/Platform/Mobile/VeroScriptAndroid --no-daemon assembleRelease
python3 Resources/Tools/Packaging/package-veroscript-mobile.py ios \
  --cmake /path/to/cmake --out-root dist/mobile/ios
python3 Extensions/Language/CSharp/Resources/Tools/Mobile/prepare-native.py prepare \
  --android-aar Extensions/Platform/Mobile/VeroScriptAndroid/build/outputs/aar/VeroScriptAndroid-release.aar \
  --ios-sdk dist/mobile/ios --output dist/csharp-mobile/native
python3 Extensions/Language/CSharp/Resources/Tools/Mobile/prepare-native.py verify \
  dist/csharp-mobile/native
dotnet pack Extensions/Language/CSharp/VeroScriptCSharp/VeroScriptCSharp.csproj \
  -c Release -p:VeroScriptIncludeMobile=true \
  -p:VeroScriptMobileNativeRoot=/absolute/path/to/native \
  -o /absolute/path/to/mobile-nuget
```

Utilizza il nome effettivo del file AAR di output se Gradle sceglie un nome diverso. Android richiede la toolchain SDK/NDK/Gradle configurata; iOS richiede macOS e Xcode completo. I target gestiti mobile richiedono i workload .NET 10 Android/iOS. `VeroScriptMobilePython` seleziona l'interprete di preparazione se non si chiama `python3`. La preparazione non scarica SDK né firma le applicazioni.

## Contratti di integrazione

La preparazione verifica gli header originali, la libreria standard, i cataloghi localizzati, gli avvisi di ridistribuzione e l'inventario SHA-256. Controlla l'identità/API di Android e l'allineamento ELF LOAD a 16 KB, conservando `libVeroScriptInterop.so` e la corrispondente `libc++_shared.so` per entrambe le ABI. Esamina gli oggetti degli archivi statici iOS per verificare architettura di dispositivo/simulatore e versione minima del sistema operativo. L'SDK iOS richiede Foundation/libc++. Le directory di output già esistenti vengono rifiutate.

NuGet importa automaticamente `buildTransitive/VeroScript.CSharp.targets`. I consumer con `ProjectReference` dai sorgenti devono importare quel file targets e fornire `VeroScriptMobileNativeRoot`. Preserva le librerie native e gli asset Android, nonché `__Internal`, `NativeReference`, `ForceLoad` e la conservazione di `ReferenceNativeSymbol` generata su iOS. Dopo la risoluzione dei riferimenti, verifica l'assembly di binding iOS effettivo, inclusi i riferimenti transitivi; rifiuta gli assembly di binding desktop/Android. La libreria standard e i cataloghi sono risorse dell'app; la cache bytecode usa una directory scrivibile di proprietà dell'app.

NuGet preserva il layout relativo della radice preparata sotto `native/`, inclusi `android/<abi>`, `ios`, `assets` e `licenses`; non duplicare questi componenti di percorso durante il packaging. I target MSBuild riconoscono un'applicazione tramite `OutputType=Exe`, oppure su Android tramite `AndroidApplication=true` dopo l'inferenza dell'SDK. Mantieni attiva la selezione delle librerie native e degli asset MAUI per le applicazioni Android il cui tipo di output inferito è `Library`, escludendo al contempo i normali consumer di librerie di classi.

L'installazione delle risorse controlla percorsi e digest, richiede il file `stdlib/core.vs` con corrispondenza esatta di maiuscole e minuscole, elimina gli stream e ripara i file obsoleti al nuovo tentativo. L'installazione può lasciare file verificati dopo un errore; riprova prima dell'esecuzione. Le sessioni devono essere create, configurate, utilizzate ed eliminate su un singolo thread worker dopo il completamento dell'installazione asincrona delle risorse. Seleziona esplicitamente la VM. Il pacchetto non fornisce un JIT nativo.

[Integrazione nelle applicazioni](../../User/it-IT/mobile.md)

## Verifica del rilascio

I test C# portabili verificano i profili di importazione dinamici e statici `IOS` rispetto al manifest delle esportazioni native. Testano corruzione delle risorse, attraversamento dei percorsi, annullamento, eliminazione degli stream, riparazione dei file obsoleti e installazione effettiva della libreria standard e dei cataloghi. Le fixture Python testano preparazione dell'SDK, selezione degli asset MSBuild, RID/livelli OS incompatibili, matrici di target incomplete e rifiuto degli assembly iOS risolti. Si tratta di test eseguiti sull'host.

Prima di un rilascio mobile stabile, compila ed esegui l'esempio MAUI in configurazione Release su emulatore/dispositivo Android e simulatore/dispositivo iOS. Includi sistemi Android con pagine da 16 KB, dipendenze e allineamento ZIP dell'APK, firma/linking iOS, AOT/trimming, annullamento, callback, importazione delle risorse e avvio a freddo. Registra le versioni della toolchain, l'ispezione dei pacchetti e i risultati effettivi. Il supporto mobile rimane sperimentale finché questi gate sulle piattaforme di destinazione non sono completati.
## Documenti di pubblicazione

I pacchetti mobile contengono file funzionali, risorse runtime e note legali. Omettono README, manuali ed esempi; ottieni la documentazione utente integrata dalla distribuzione separata di Resources. I percorsi delle risorse native e i requisiti di accettazione sui dispositivi rimangono invariati.

## Feed NuGet condiviso desktop e mobile

Il comando precedente prepara il pacchetto `VeroScript.CSharp` abilitato per mobile. Quando pubblichi il pacchetto CSharp in una raccolta desktop o mobile, prepara un unico feed canonico contenente tutti e sei gli ID pacchetto C# registrati e i corrispondenti file `.nupkg` e `.snupkg`. Seleziona il feed con `VEROSCRIPT_CSHARP_PACKAGE_DIRECTORY`. Per riutilizzare quel pacchetto con `package-veroscript-mobile-release.py`, passa lo stesso file `VeroScript.CSharp` abilitato per mobile tramite `--csharp-package`. Riutilizza gli stessi byte tra i target. Gli input completi del producer e l'esempio sono mantenuti nella [procedura di pubblicazione mobile](../../../../../../../Resources/Tools/Packaging/README.md#mobile-sdk-tooling).

<!-- docs-navigation -->

---

[Documentazione per sviluppatori](../../../../../../../Resources/Docs/Developer/it-IT/index.md)

[en-US](../en-US/mobile.md) · [de-DE](../de-DE/mobile.md) · [es-ES](../es-ES/mobile.md) · [fr-FR](../fr-FR/mobile.md) · [it-IT](mobile.md) · [ja-JP](../ja-JP/mobile.md) · [ko-KR](../ko-KR/mobile.md) · [pt-BR](../pt-BR/mobile.md) · [ru-RU](../ru-RU/mobile.md) · [zh-CN](../zh-CN/mobile.md) · [zh-TW](../zh-TW/mobile.md)
