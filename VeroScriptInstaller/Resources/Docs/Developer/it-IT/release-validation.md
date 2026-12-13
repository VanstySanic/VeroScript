# Procedura di convalida del rilascio

Questa pagina segue l'unico [standard di impacchettamento e pubblicazione](../../../../../Resources/Docs/Standards/it-IT/PACKAGING.md). Non supportare né convertire layout precedenti. Rimuovere i vecchi output `Release` e i candidati obsoleti, quindi ricompilare secondo le nuove regole. Le versioni dei prodotti sono definite dal registro dei rilasci.

<a id="release-source-preparation"></a>

## Preparare i sorgenti del rilascio

Prima di pubblicare, esaminare `git status --short` e `git diff --cached --stat`. Verificare che la revisione sorgente contenga il codice richiesto, gli header pubblici, le risorse, i test, gli esempi, la documentazione, gli script di build e impacchettamento, i workflow CI, i file di lock delle dipendenze, i sorgenti vendored e gli avvisi di licenza. L'inventario del repository è descritto in [Struttura dei sorgenti](../../../../../Resources/Docs/source-layout.md).

Usare `.tmp/` per gli esperimenti locali, `build/` per gli output di build e `Release/` per le raccolte di rilascio. Esaminare [.gitignore](../../../../../.gitignore) e l'inventario tracciato, poiché le regole di esclusione lasciano in Git i file già tracciati. Esaminare le interfacce condivise insieme ai loro consumatori.

Compilare e convalidare il rilascio dalla stessa revisione sorgente con commit. Runtime, SDK, moduli e prodotti editor hanno versioni registrate indipendenti. Usare il [registro delle versioni](../../../../../Resources/Tools/Packaging/ReleaseVersions.json), il [layout di rilascio](release-layout.md) e gli [strumenti di impacchettamento](../../../../../Resources/Tools/Packaging/README.md) per preparare il candidato. Distribuire i pacchetti verificati tramite GitHub Releases o i corrispondenti registri di pacchetti.

## Fasi di convalida

Partire dai sorgenti/configurazione previsti e dal profilo target selezionato. Usare [build e bundle](build-and-bundle.md) per i prerequisiti dei produttori. Convalidare l'inventario del candidato, quindi eseguire i controlli richiesti per consumatori, applicazioni e ciclo di vita dell'installer sul target. La sola cross-compilazione non equivale a un superamento a runtime. Vincolare i risultati agli hash finali esatti degli artefatti dopo la firma o altri passaggi che modificano i byte.

## Controlli di inventario e sui sorgenti correnti

Gli esempi seguenti verificano una raccolta esistente dalla radice del repository. Sostituire `win-x64` con il target consumatore effettivo. Un solo indice condiviso `any`/`wasm32` non può stabilire la completezza di un rilascio nativo o mobile.

```text
python Resources/Tools/Packaging/verify-veroscript-release.py --release-directory Release --target win-x64 --require-complete --check-source
```

`--require-complete` verifica l'insieme di business richiesto dal target e rifiuta business parziali; non esegue né certifica accettazione di runtime/dispositivo, grafica, ciclo di vita dell'installer, firma o notarizzazione. `--check-source` confronta inoltre i payload pubblici di proprietà dei sorgenti coperti dal verificatore con gli originali correnti; non dimostra che i binari siano stati ricompilati da quei sorgenti. Ometterlo solo durante l'audit del contratto registrato di una precedente raccolta valida nel nuovo formato. `--version` richiede che ogni riferimento di business selezionato abbia quella versione effettiva; non è una versione comune della raccolta.

```powershell
./Resources/Tools/Packaging/verify-veroscript-release.ps1 -ReleaseDirectory Release -Target win-x64 -RequireComplete -CheckSource
```

## Evidenze di accettazione e revisione finale

Registrare `passed`, `failed`, `not-run` o `not-applicable` con motivazioni, identità dei sorgenti, strumenti, configurazione, identità di target/dispositivo e digest finali. Mantenere separati i risultati di cross-linking, emulatore/simulatore, dispositivi fisici, AOT/trimming C#, applicazioni Python e installazione/riparazione/disinstallazione dell'installer. Ambienti mancanti e artefatti non firmati restano lacune esplicite. Il wrapper Windows può inoltre imporre Authenticode con `-RequireSignedInstallers`; non firma gli installer né sostituisce i controlli del ciclo di vita.

Prima di distribuire i payload, richiedere una build reale riuscita e il superamento dei controlli di payload, identità target, dipendenze, manifest e hash. Eseguire l'accettazione del runtime target e del ciclo di vita dell'installer ove disponibile e registrare come tali eventuali errori o controlli non eseguiti; tali lacune non escludono dalla distribuzione artefatti validi già compilati. Ispezionare i [record di inventario e accettazione](release-layout.md#release-qualification) per distinguere `complete` da `qualified`. Dopo la distribuzione, ricontrollare inventario finale e digest; input modificati invalidano le evidenze interessate. Le modifiche limitate agli standard eseguono solo i controlli sulla documentazione seguenti, senza build né impacchettamento dei prodotti.

```text
python Resources/Tools/Packaging/veroscript_docs.py check
python Resources/Tools/Packaging/veroscript_docs.py check-collection
```

<a id="installer-download-validation"></a>

## Convalida statica dei download dell'installer

`veroscript_installer.py` verifica il nome del download selezionato e l'architettura target, legge il bundle single-file .NET e confronta le parti di contenuto incorporate con lo SHA-256 del bundle e il numero di parti nell'assembly. L'assemblaggio cross-target confronta inoltre tale digest con lo ZIP verificato durante lo staging. La convalida Linux controlla l'eseguibile e i suoi permessi all'interno del `.tar.gz`. La convalida macOS controlla l'app e il payload incorporato all'interno del `.dmg`. L'ispezione DMG su Windows o Linux richiede 7-Zip tramite `VEROSCRIPT_7ZIP` o `PATH`. Registrare separatamente i controlli del runtime target e del ciclo di vita dell'installazione. Per il layout esterno Linux, richiede inoltre un membro regolare `VeroScriptInstaller.Payload.zip` con permessi `0644`, ne verifica lo SHA-256 rispetto all'assembly e ne convalida manifest e inventario.

Il controllo statico del download verifica inoltre lo schema del `manifest.json` incorporato e fa corrispondere profilo, ID prodotto, versione prodotto, piattaforma e architettura al download selezionato.

<!-- docs-navigation -->

---

[Documentazione per sviluppatori](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/it-IT/index.md)

Lingua: [en-US](../en-US/release-validation.md) · [de-DE](../de-DE/release-validation.md) · [es-ES](../es-ES/release-validation.md) · [fr-FR](../fr-FR/release-validation.md) · [it-IT](release-validation.md) · [ja-JP](../ja-JP/release-validation.md) · [ko-KR](../ko-KR/release-validation.md) · [pt-BR](../pt-BR/release-validation.md) · [ru-RU](../ru-RU/release-validation.md) · [zh-CN](../zh-CN/release-validation.md) · [zh-TW](../zh-TW/release-validation.md)
