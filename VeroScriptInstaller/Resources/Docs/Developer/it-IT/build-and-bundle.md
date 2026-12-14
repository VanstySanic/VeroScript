# Contratto di build e bundle dell'installer

## Prodotti di build

L'app Installer e il Tool hanno come target .NET 10 e utilizzano `VeroScriptInstaller.Core`. L'app grafica incorpora i propri cataloghi di localizzazione come risorse e trasporta normalmente il bundle come contenuto autoestraente nell'eseguibile. Il Tool compila o ispeziona l'archivio del bundle senza l'host grafico.

Tutti i comandi seguenti vengono eseguiti dalla radice del repository. Compilare ed eseguire l'eseguibile di
regressione dell'installer con:

`VeroScriptInstaller/global.json` seleziona l'SDK .NET `10.0.100` con roll-forward `latestFeature`. Avviare gli snippet dalla radice del repository; il loro `Push-Location` fa sì che la risoluzione dell'SDK utilizzi la directory Installer.

```powershell
Push-Location VeroScriptInstaller
try
{
	dotnet build App/VeroScriptInstaller.csproj -c Release -warnaserror
	dotnet build Tool/VeroScriptInstaller.Tool.csproj -c Release -warnaserror
	dotnet run --project Tests/VeroScriptInstaller.Tests.csproj -c Release
}
finally
{
	Pop-Location
}
```

Il progetto Tests è un runner di test da console; usare `dotnet run`, non un presunto
risultato di rilevamento di `dotnet test`. La compilazione della sola App non incorpora un payload
di rilascio; usare uno script di impacchettamento per l'installer distribuibile.

## Rilascio Windows completo

La pipeline completa supporta Release per `win-x64` e `win-arm64`. Richiede CMake, un'installazione
MSVC supportata, gli SDK .NET 8/9 per il set completo di prodotti, Node.js/npm, le dipendenze
per i test Web ed Emscripten per ricompilare WebAssembly. Preparare le dipendenze dei test Web
con `npm ci` in `Extensions/Platform/WebAssembly/VeroScriptWebAssembly`; gli smoke test del browser
richiedono inoltre un browser disponibile (ad esempio Playwright Chromium).

```powershell
.\Resources\Tools\Packaging\package-veroscript-all.ps1 `
  -ConfigurePreset windows-msvc-vs2026 -Runtime win-x64
```

Per Windows ARM64, usare `-Runtime win-arm64` con un preset corrispondente come `-ConfigurePreset windows-msvc-vs2026-arm64`, e installare gli strumenti MSVC ARM64 e Windows SDK. La pubblicazione completa esegue controlli di esecuzione nativi, inclusa la matrice dei wheel Python, quindi usare un host Windows ARM64 nativo con tutti gli interpreti CPython ARM64 richiesti. La cross-compilazione degli artefatti nativi su x64 non completa tali controlli. `win-arm64` indica ARM64 nativo, non ARM64EC o x64 emulato.

Selezionare il preset corrispondente a Visual Studio oppure ometterlo per la selezione automatica. `-OutRoot` ha come valore predefinito `Release`. Vedere [rilasci di business](release-layout.md) per versioni indipendenti, layout di output, manifest e pubblicazione.

`-SkipBuild` salta la ricompilazione degli output nativi e Web, ma pubblica comunque le
app/installer gestiti e convalida l'SDK WebAssembly predisposto. Usarlo solo quando tali
output nativi/Web esistenti corrispondono con certezza ai sorgenti e alla configurazione previsti.
Non costituisce una verifica di build pulita. Il rilascio normale contiene:

- Archivi e installer nelle directory di versione separate per Runtime, CoreSDK, Interop, Cpp, CSharp, Python e WebAssembly.
- Simboli nativi comuni sotto CoreSDK e risorse sciolte sotto Resources.
- Manifest/checksum target per business e indici della raccolta.

Gli artefatti usano `Release/<business-route>/<target>/<version>/`, con `archives/`, `sdks/`, `packages/`, `installers/` e `symbols/` creati secondo necessità in ciascuna versione. Le distribuzioni condivise usano `any`; gli SDK WebAssembly usano `wasm32`. Gli intermedi di build rimangono in `build/` e `.tmp/`. Vedere [regole di pubblicazione](release-layout.md) per lock, pulizia delle versioni e rollback.

## Dipendenze runtime native Windows

L'impacchettamento Release MSVC installa le DLL ridistribuibili della toolchain selezionata tramite `vs_install_windows_runtime`. Il componente `VeroScriptWindowsRuntime` fornisce la radice del Runtime; Interop, gli strumenti C++ e Python usano i corrispondenti componenti di installazione. L'assemblaggio del pacchetto posiziona inoltre le DLL accanto ai punti di ingresso nativi nei layout SDK e runtime gestito. Usare i file ridistribuibili della toolchain, non DLL copiate dalle directory di sistema; la CRT di debug e la Universal CRT non vengono incluse.

Il verificatore del rilascio controlla l'architettura nativa e richiede `msvcp140.dll` e `vcruntime140.dll` accanto a ogni punto di ingresso nativo distribuito, più `vcruntime140_1.dll` per i target x64. ARM64 utilizza la propria CRT nativa ed esclude la `vcruntime140_1.dll` x64 fornita nel componente ridistribuibile ARM64. Richiede inoltre `licenses/MicrosoftVisualCpp/NOTICE.txt` in tale directory. Preservare il sorgente `Resources/Tools/CMake/WindowsRuntimeNotice.txt` come avviso di terze parti separato; la licenza MIT del progetto non lo sostituisce. Dipendenze mancanti fanno fallire la pubblicazione e ridistribuibili MSVC mancanti fanno fallire la configurazione dei wheel Windows. La Universal CRT rimane un prerequisito del sistema operativo.

## Prerequisiti per la pubblicazione Python

Quando Python è selezionato per un rilascio completo, preparare l'intera matrice di interpreti CPython 3.11–3.15 prima di invocare la pipeline. `-SkipBuild` / `--skip-build` compila e convalida comunque i wheel e la distribuzione sorgente. Vedere il [contratto della matrice Python](../../../../../Extensions/Language/Python/Resources/Docs/Developer/it-IT/toolchain-and-packaging.md) per selezione degli interpreti, controlli preliminari e distinzione tra ABI dei wheel e singola ABI nativa dell'SDK.

## Contratto di input del bundle

Il manifest del bundle è la fonte per identità del prodotto, piattaforma e
architettura, ID dei componenti, percorsi relativi dei file, hash e componenti selezionabili
del prodotto. L'installer non deve ricostruire i contenuti del rilascio
dall'albero corrente del repository durante l'installazione o la riparazione.

Un bundle dell'installer è una directory espansa contenente `manifest.json` e
`payload/`. È diverso da uno ZIP portatile di runtime/SDK. Compilarlo, verificarlo e
archiviarlo con il Tool; i nomi `--source-*` devono corrispondere al profilo selezionato:

```powershell
Push-Location VeroScriptInstaller
try
{
	$tool = 'Tool/VeroScriptInstaller.Tool.csproj'
	dotnet run --project $tool -c Release -- build-bundle --output ../.tmp/runtime-installer-bundle --version 0.8.1 --profile runtime --source-runtime D:/Packages/Runtime
	dotnet run --project $tool -c Release -- verify --bundle ../.tmp/runtime-installer-bundle
	dotnet run --project $tool -c Release -- pack-bundle --bundle ../.tmp/runtime-installer-bundle --output ../.tmp/runtime-installer-bundle.zip
}
finally
{
	Pop-Location
}
```

`D:/Packages/Runtime` sopra è un segnaposto per un payload runtime preparato,
comprensivo dei file richiesti per CLI/LSP/DAP, libreria standard e localizzazione.
Vedere [definizioni di prodotto](../../../Examples/Products/README.md) per prodotti personalizzati e il
publisher generico per singolo prodotto.

## Trasporto del bundle a file singolo

`App/InstallerBundleContent.targets` suddivide `InstallerBundleArchive` in al massimo 32 parti di contenuto, ciascuna non più grande di 1 GiB, denominate `VeroScriptInstaller.EmbeddedBundle.zip.0000` e numeri successivi. Il publisher a file singolo include queste parti con `IncludeAllContentForSelfExtract`; non sono download separati. I metadati dell'assembly registrano `VeroScriptInstaller.BundleSha256` per lo ZIP completo e `VeroScriptInstaller.BundlePartCount`.

`EmbeddedInstallerBundle` apre le parti estratte, rifiuta collegamenti e conteggi/dimensioni non validi, verifica lo SHA-256 dello ZIP completo ed espone uno stream posizionabile (seekable) senza caricare in buffer l'intero archivio né copiarlo in un altro ZIP. Su Linux il bundle espanso usa `AppContext.BaseDirectory/VeroScriptInstaller.Unpack`; altrove usa `Path.GetTempPath()/VeroScriptInstaller`. Continuano ad applicarsi l'estrazione del bundle e la convalida del manifest. Il target di pubblicazione rifiuta un eseguibile a file singolo mancante o vuoto; queste protezioni non dimostrano che un installer di grandi dimensioni abbia superato l'accettazione sul target.

Gli errori rimuovono normalmente la directory di staging di rilascio di proprietà. `-KeepFailedStage` sul publisher completo Windows o `--keep-failed-stage` sul publisher completo Unix conserva uno stage fallito e ne stampa il percorso a fini diagnostici. Uno staging riuscito viene comunque rimosso. I file conservati sono candidati; ricontrollare sorgenti, configurazione e hash prima di qualsiasi riutilizzo.

## Verifica e firma opzionale

Un bundle incorporato e un bundle esterno devono superare le stesse convalide su manifest, percorsi,
hash, componenti e piattaforma. Una modifica di build che altera il layout dell'archivio,
l'impronta del manifest o lo schema del record di installazione richiede di aggiornare insieme
i test di riparazione, rilocazione, disinstallazione e pacchetto.

Le modifiche alle API pubbliche devono inoltre aggiornare il contratto del payload dei componenti. L'attuale
componente Core richiede gli header pubblici umbrella, JIT, value e VM; C++
richiede il proprio header di sessione e il pacchetto CMake; il runtime Python Windows
richiede il proprio punto di ingresso del pacchetto, lo stub di tipo, il marcatore `py.typed` e la DLL Interop.
Il verificatore finale del rilascio controlla inoltre i marcatori dell'API della cache di sessione negli
archivi Core/C++/Interop/Python e negli assembly target-framework C# sia sciolti sia contenuti in NuGet.
Richiede inoltre tutti i pacchetti NuGet/simboli C#,
più entrambe le varianti e dichiarazioni dell'SDK WebAssembly.
Questi controlli fanno intenzionalmente fallire un pacchetto assemblato da output obsoleti pre-API.

La pipeline di impacchettamento esegue `--verify-localization` e
`--verify-embedded-bundle` sull'eseguibile prodotto, anche dopo il
passaggio opzionale di firma. Verificare i codici di uscita: queste opzioni eseguono controlli automatici,
non un'installazione interattiva né un test manuale di accettazione della GUI.

La verifica della localizzazione controlla ogni catalogo integrato registrato, ogni profilo di
prodotto e le relative chiavi di risorsa dei componenti, valori non vuoti e corrispondenza dei
segnaposto di formato. Verifica inoltre overlay esterni parziali, cambio lingua per
avanzamento, risultati ed errori comuni, e fallback della scrittura cinese con un insieme fisso
di cataloghi. Le traduzioni integrate mancanti non possono superare silenziosamente il controllo ripiegando sull'inglese.

Le chiavi di risorsa della localizzazione fanno parte dell'impronta del manifest. Ricompilare insieme
bundle ed eseguibili dell'installer quando vengono modificate. Conservare l'installer originale
per riparare un'installazione esistente: un pacchetto ricompilato della stessa versione
con impronta diversa viene intenzionalmente rifiutato per la riparazione. La modalità di aggiornamento
normale supporta l'installazione del pacchetto ricompilato sopra la stessa versione.

La firma è opzionale per il rilascio corrente. Senza un certificato configurato,
gli script Windows emettono un avviso e continuano. Per abilitare successivamente la firma obbligatoria, configurare
`VEROSCRIPT_SIGNING_CERTIFICATE_THUMBPRINT` e `VEROSCRIPT_TIMESTAMP_SERVER`,
quindi usare `-RequireSignedInstallers` per la pipeline completa o `-RequireSignature`
per uno script a singolo prodotto. I checksum finali vengono generati dopo la firma. La
pipeline completa passa `-RequireSignedInstallers` al proprio verificatore finale del rilascio;
usare tale opzione anche lì quando si verifica autonomamente un rilascio in staging. Essa
richiede che ogni installer pubblicato abbia uno stato Authenticode pari a `Valid`.

Compilare manualmente il rilascio Windows completo con
`Resources/Tools/Packaging/package-veroscript-all.ps1`.
Per Linux/macOS, usare `Resources/Tools/Packaging/package-veroscript-all.sh`
su un host nativo corrispondente e convalidare le directory di rilascio di business della piattaforma selezionata. I soli
controlli autonomi su Windows non certificano l'output Unix. Vedere la
[procedura di convalida del rilascio](release-validation.md) per i controlli richiesti e i limiti di piattaforma,
la [guida utente](../../User/it-IT/index.md) per installazione, riparazione e disinstallazione grafiche,
e [automazione](automation.md) per i comandi Tool di installazione e rilocazione.

## Rilasci nativi Linux/macOS

I rilasci completi e i componenti autonomi seguono le [regole di rilascio di business](release-layout.md). Gli archivi nativi Runtime/SDK preservano i permessi eseguibili in `.tar.gz`; WebAssembly rimane ZIP. Gli installer Linux usano `.tar.gz`; gli installer macOS usano `.dmg` contenenti un `.app` standard. Gli installer sono autonomi. Linux rispetta una variabile `XDG_DATA_HOME` assoluta. L'ABI Python e la compatibilità Linux dipendono dall'ambiente di build registrato.

```bash
bash Resources/Tools/Packaging/package-veroscript-all.sh --target linux-x64
python3 Resources/Tools/Packaging/verify-veroscript-release.py \
  --release-directory Release --target linux-x64
```

`target`: `linux-x64`, `linux-arm64`, `macos-x64`, `macos-arm64`.

Per l'assemblaggio cross-target desktop, incluso `win-x86`, usare `Resources/Tools/Packaging/package-veroscript-desktop-cross.py --help` e fornire una build target reale con dipendenze corrispondenti. La verifica di build/archivio e l'accettazione del runtime target vengono registrate separatamente.


## Pacchetti di documentazione e viste integrate

Vedere [Manutenzione della documentazione — Convalida e pubblicazione](../../../../../Resources/Docs/Developer/it-IT/index.md#integrated-publication-views).

I rilasci completi pubblicano la vista Utente tramite Resources in `Resources/Docs/`, accanto a `Resources/Scripts` e `Resources/Assets`. Gli attuali archivi e installer di Runtime/SDK/estensioni omettono documentazione ed esempi originali. Leggere `release-layout.md` nella guida per sviluppatori dell'Installer per la policy sul payload.

Le guide di ingresso condivise, Panoramica, Standard e Tutorial rimangono sotto `Resources/Docs`; gli originali dettagliati restano in `Resources/Docs` di ciascun modulo. La pubblicazione assembla e verifica una raccolta temporanea `.tmp/docs-collection-*`, quindi la rimuove. Nessuna raccolta generata viene conservata nei sorgenti `Docs`.

## Avvisi di licenza incorporati

Il progetto Core incorpora il file `LICENSE` completo del repository e `VeroScriptInstaller/Resources/Licenses/THIRD-PARTY-NOTICES.txt`. App e Tool accettano `--license` o `--third-party-licenses` come singolo argomento autonomo ed escono prima dell'inizializzazione della GUI o del bundle. Questi avvisi sono testo originale di risorsa, non cataloghi di localizzazione; non tradurli né abbreviarli. I publisher Windows e Unix confrontano entrambi gli output dei comandi con gli avvisi sorgente prima di pubblicare un installer. Aggiornare le [fonti degli avvisi e il registro di manutenzione](../../../Licenses/README.md) al cambiare delle dipendenze, ricompilare l'eseguibile e rieseguire entrambi i controlli sugli avvisi. Un installer più vecchio mantiene i precedenti avvisi incorporati.

La creazione di prodotti personalizzati usa il Tool con `--definition`; il publisher PowerShell di business richiede un nome di business VeroScript configurato. `InstallerProductDefinition.ReleaseGroup` (JSON `releaseGroup`) uguale a `Modules` rifiuta la creazione di nuovi installer/bundle. Vedere la guida alle definizioni di prodotto per un esempio completo di payload personalizzato e la policy separata sugli archivi dei moduli.

- [Layout di rilascio e regole di pubblicazione](release-layout.md)

<a id="publication-paths"></a>

`veroscript_business_release.guard_tree` rifiuta radici e voci di pubblicazione collegate simbolicamente. Solo su macOS, consente `/tmp`, `/var` e `/etc` di proprietà di root come directory antenate quando i relativi bersagli risolti sono esattamente `/private/tmp`, `/private/var` e `/private/etc`. Ciò consente normali percorsi temporanei di pubblicazione senza permettere una radice di output collegata simbolicamente o collegamenti all'interno della raccolta pubblicata. Preservare la distinzione tra antenato e radice quando si modificano i controlli sui percorsi.

## Download autonomi dell'installer

Usare `package-veroscript-installer.ps1` per un installer Runtime Windows e `package-veroscript-installer.sh` su un host Linux o macOS corrispondente. Con l'output gestito predefinito, l'archivio Runtime sorgente viene letto da `Release/Runtime/<target>/<version>/archives/`. Un payload espanso preparato può essere fornito tramite `-RuntimePackageDir` o `--runtime-package-dir`. I nomi dei download seguono `VeroScript<business>Installer-<version>-<target>` con `.exe` su Windows, `.tar.gz` su Linux e `.dmg` su macOS. Linux pubblica un unico archivio contenente l'eseguibile e macOS pubblica un'unica immagine disco contenente l'app. Seguire [convalida dei download dell'installer](release-validation.md#installer-download-validation) per l'audit del payload incorporato. I download Linux di grandi dimensioni possono aggiungere lo ZIP fisso adiacente, verificato rispetto allo SHA-256 nell'assembly dell'installer.

## Input delle icone degli eseguibili Windows

Le build Windows di `veroscript`, `veroscript-runtime`, `veroscript-launcher`, `veroscript-lsp` e `veroscript-dap` incorporano `Resources/Assets/icons/veroscript-icon.ico` tramite l'helper CMake sorgente `vs_use_product_icon`. Le dichiarazioni dei target CLI aderiscono con `PRODUCT_ICON`. Questi target eseguibili richiedono il linguaggio RC e un compilatore di risorse Windows. Il progetto radice rileva e abilita RC quando disponibile. Un progetto padre che riutilizza l'helper sorgente deve abilitare RC per i propri target eseguibili Windows. I profili di sole librerie possono essere configurati senza RC.

Le modifiche al file ICO richiedono la ricompilazione degli eseguibili interessati. `VeroScriptProductIcon.rc.in` registra lo SHA-256 dell'icona in modo che anche le modifiche agli input RC generati attivino le ricompilazioni incrementali di Visual Studio. Mantenere i flag C/C++ separati da RC. L'app Installer utilizza separatamente l'ICO e il PNG da 256px tramite le proprie risorse di progetto, mentre il bundle dell'installer macOS usa ICNS. La [guida agli asset](../../../../../Resources/Assets/icons/README.md) gestisce i dettagli di generazione e formato. `python Resources/Tools/Packaging/veroscript_icons.py check --require-tracked` verifica i file sorgente mantenuti. Gli audit di rilascio possono leggere i gruppi di icone PE Windows e confrontarne i frame con l'ICO mantenuto su qualsiasi host di build, senza avviare l'eseguibile target. Registrare separatamente la presentazione effettiva nella shell e l'accettazione sulla piattaforma target.

<!-- docs-navigation -->

---

[Documentazione per sviluppatori](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/it-IT/index.md)

Lingua: [en-US](../en-US/build-and-bundle.md) · [de-DE](../de-DE/build-and-bundle.md) · [es-ES](../es-ES/build-and-bundle.md) · [fr-FR](../fr-FR/build-and-bundle.md) · [it-IT](build-and-bundle.md) · [ja-JP](../ja-JP/build-and-bundle.md) · [ko-KR](../ko-KR/build-and-bundle.md) · [pt-BR](../pt-BR/build-and-bundle.md) · [ru-RU](../ru-RU/build-and-bundle.md) · [zh-CN](../zh-CN/build-and-bundle.md) · [zh-TW](../zh-TW/build-and-bundle.md)
