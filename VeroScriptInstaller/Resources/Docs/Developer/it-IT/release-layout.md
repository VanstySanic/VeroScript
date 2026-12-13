# Rilasci di business e versioni indipendenti

Questa pagina segue l'unico [standard di impacchettamento e pubblicazione](../../../../../Resources/Docs/Standards/it-IT/PACKAGING.md). Non supportare né convertire layout precedenti. Rimuovere i vecchi output `Release` e i candidati obsoleti, quindi ricompilare secondo le nuove regole. Le versioni dei prodotti sono definite dal registro dei rilasci.

Utilizzare la struttura business-first `Release/<business-route>/<target>/<version>/`. Classificare i contenuti della versione per scopo in `archives/`, `sdks/`, `packages/`, `installers/` e `symbols/`. I pacchetti condivisi usano `any`, gli SDK WebAssembly usano `wasm32` e i programmi nativi mantengono il proprio sistema operativo e architettura reali. Il file radice `release-index.json` punta a `indexes/<target>.json`; un business target può fare riferimento insieme a manifest condivisi e nativi. Lo standard definisce campi completi, proprietà, payload e pulizia dei riferimenti.

Il registro condiviso e gli script di rilascio implementano percorsi classificati, controlli di formato e tracciamento dell'accettazione. La distribuzione richiede una build reale riuscita e audit di payload/inventario superati. Registrare separatamente gli esiti del runtime di destinazione e del ciclo di vita dell'installer, inclusi errori o controlli non eseguiti. La sola pianificazione e i controlli statici non forniscono alcuna evidenza di accettazione di build o runtime.

Pulire solo output di proprietà verificati e dati temporanei riproducibili privi di utenti attivi, proteggendo sorgenti, credenziali, toolchain utili e dischi. Le modifiche di formato non migrano le vecchie raccolte; gli aggiornamenti di nuove raccolte valide richiedono comunque lock, commit ripristinabili, chiusura dei riferimenti e hash. Le attività limitate agli standard eseguono i controlli sulla documentazione senza impacchettamento effettivo.

```text
Release/
  release-index.json
  indexes/<target>.json
  <business-route>/<target>/<version>/
    archives/
    sdks/
    packages/
    installers/
    symbols/
    release-manifest.json
    checksums.txt
```

```text
python Resources/Tools/Packaging/veroscript_docs.py check
python Resources/Tools/Packaging/veroscript_docs.py check-collection
```

Registrare i target effettivi del payload in `supportedTargets` e i target di rilascio consumatori consentiti in `consumerTargets`. Un SDK `wasm32` può essere referenziato dagli indici di host nativi. Gli artefatti composti nativi/condivisi mantengono le versioni effettive corrispondenti dell'ecosistema.

I rilasci incrementali possono conservare versioni precedenti in un indice target o come dipendenze di un altro prodotto. I manifest degli SDK desktop della famiglia Json e Network registrano il requisito Core dei propri `Bindings` opzionali come `bindingCoreVersion`. Per un manifest precedente privo di tale campo, il verificatore legge il requisito Core esatto dall'esportazione CMake installata. Pubblicazione e potatura preservano il CoreSDK richiesto per lo stesso target. Laddove è registrato un ID di build esplicito, la verifica controlla anche tale build.

<a id="sdk-module-versions"></a>

## Versioni di prodotto dei moduli SDK

Le build sorgente desktop complete passano a CMake le versioni configurate dei moduli SDK. Le build sorgente mobile passano le versioni per i moduli SDK selezionati e le relative dipendenze di moduli incluse.

`package-veroscript-modules.py --version` si applica ai business passati tramite `--business`, oppure alla selezione predefinita quando `--business` viene omesso. Le dipendenze aggiunte automaticamente usano le proprie voci in `ReleaseVersions.json` oppure il registro completo fornito con `--versions-file`.

Riutilizzare solo build prodotte con le versioni selezionate quando si usa `--skip-build` o si predispone un SDK compilato in cross-build. Per configurare una versione diversa del modulo, usare `VS_VEROSCRIPT_<MODULE>_VERSION` con l'ID business registrato in maiuscolo, ad esempio `VS_VEROSCRIPT_RMLUI_VERSION`. Vedere il [requisito di versione Gui](../../../../../Modules/Multimedia/VeroScriptGui/Resources/Docs/Developer/it-IT/index.md#gui-release-version).

## Punti di ingresso per pianificazione e implementazione

Eseguire dalla radice del repository. `configuration` legge versioni registrate, percorsi, copertura dei prodotti e versioni di formato; il piano utilizza le stesse funzioni di instradamento senza compilare, predisporre o pubblicare artefatti. Ripetere `--target` e `--business` per restringere il piano. Le relative `indexSelections` possono fare riferimento sia a manifest nativi sia a manifest condivisi; voci opzionali e tag wheel richiedono comunque output reali dei produttori.

Per gli input sorgente e i comandi di build, vedere [build e bundle](build-and-bundle.md). Per la verifica finale dell'inventario e i suoi limiti, vedere [convalida del rilascio](release-validation.md). I comandi seguenti ispezionano solo i metadati; le modifiche limitate agli standard si fermano dopo i controlli sulla documentazione indicati sopra.

```text
python Resources/Tools/Packaging/veroscript_business_release.py configuration
python Resources/Tools/Packaging/veroscript_release_plan.py --target win-x64 --business Python --business Resources
```

<a id="rebuild-local-resources"></a>

## Ricompilare Resources locali non pubblicate

Eseguire `veroscript_business_release.py publish` con `--business Resources --rebuild-local-resources`. Usare `--candidate` per selezionare un candidato solo Resources verificato e completo. Passare `--shared-consumer` una volta per ciascun altro indice desktop che fa riferimento alla versione sostituita. Il candidato fornisce il target primario.

La transazione sostituisce il payload locale e aggiorna l'indice `any` e gli indici desktop consumatori con il nuovo hash del manifest. Usare una nuova versione di Resources per modifiche ai contenuti successive alla distribuzione.

<a id="release-qualification"></a>

## Record di inventario e accettazione

Il campo `complete` dell'indice target descrive l'inventario di business richiesto. `qualificationStatus` riassume l'accettazione registrata; `qualified` richiede inoltre inventario completo e controlli obbligatori soddisfatti. Errori di runtime o di dispositivo e controlli non eseguiti non bloccano la distribuzione di payload compilati e verificati nell'integrità. Leggere lo stato registrato prima di dichiarare pronto un target; l'assenza di record indica `not-recorded`.

Ogni voce di business può contenere `qualification` con `schemaVersion` 1, vincolata ai relativi percorsi `manifests[]` e SHA-256. `--records` fornisce un oggetto JSON che associa gli ID di business pubblicati a oggetti con `checks`. Ogni controllo ha uno `status` reale e un `reason` non vuoto; `required` è `true` per impostazione predefinita ed `evidenceSha256` è opzionale. Sono obbligatori un controllo `build` riuscito e un controllo `target-runtime` esplicitamente richiesto. Usare risultati effettivi, inclusi `failed` o `not-run`; le modifiche al payload invalidano i record precedenti. Il registratore aggiorna l'indice selezionato e il digest radice sotto il lock della raccolta.

```text
python Resources/Tools/Packaging/veroscript_qualification.py --repo-root . --release-directory Release --target win-x64 --records .tmp/acceptance-records.json
```

## Controllo preliminare delle raccolte esistenti

Prima della pubblicazione, gli indici target esistenti devono registrare `requiredBusinesses` esattamente come definito dal registro corrente dei prodotti. Se tale insieme è cambiato, scegliere una nuova directory di output dedicata e vuota sotto `.tmp` o `dist` e ricompilare la raccolta dai sorgenti. L'output predefinito `Release` è verificato dallo stesso controllo preliminare. Le anteprime del piano includono tutti i target desktop e mobile registrati, incluso `win-x86`, a meno che `--target` non restringa la selezione.

<!-- docs-navigation -->

---

[Documentazione per sviluppatori](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/it-IT/index.md)

[en-US](../en-US/release-layout.md) · [de-DE](../de-DE/release-layout.md) · [es-ES](../es-ES/release-layout.md) · [fr-FR](../fr-FR/release-layout.md) · [it-IT](release-layout.md) · [ja-JP](../ja-JP/release-layout.md) · [ko-KR](../ko-KR/release-layout.md) · [pt-BR](../pt-BR/release-layout.md) · [ru-RU](../ru-RU/release-layout.md) · [zh-CN](../zh-CN/release-layout.md) · [zh-TW](../zh-TW/release-layout.md)
