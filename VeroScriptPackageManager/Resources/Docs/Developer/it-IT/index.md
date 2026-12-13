# Manutenzione del gestore pacchetti

Il client gestisce acquisizione, gestione ZIP, risoluzione, ricevute, transazioni, pubblicazione e composizione dell'ambiente. Core gestisce i contratti risolti di moduli/risorse/estensioni native e rimane indipendente da HTTP/archivi/risoluzione. I server gestiscono account, autorizzazione, archiviazione immutabile degli artefatti, policy e indicizzazione.

## Build e proprietà

Su desktop il valore predefinito è VEROSCRIPT_BUILD_PACKAGE_MANAGER=ON; le build embedded/mobile/Wasm/solo-Python hanno valore predefinito off. Mantenere locali proprietà e licenze di curl, miniz, nlohmann/json e PicoSHA2 statici fissati. VEROSCRIPT_PACKAGE_MANAGER_USE_SYSTEM_CURL o un target CURL esistente richiede CURL 7.85+ e le corrispondenti dipendenze di distribuzione. Il sorgente curl incluso è fissato tramite SHA-256.

Il componente di installazione VeroScriptPackageManager esporta header, librerie, schemi, identità delle dipendenze e note legali. Esempi e README non vengono installati; pubblicare la documentazione localizzata tramite Resources. Con curl incluso, installare anche il suo componente di build; il packaging dell'SDK Core esegue entrambi i passaggi. Il packaging ufficiale finalizza quindi la dipendenza dalla versione pubblicata dell'SDK Core e dallo SHA-256 della libreria Core effettivamente in staging, anche dopo lo stripping; controllare solo la versione nativa del prodotto o un hash di build precedente non è sufficiente. Il consumer esterno dell'SDK Core crea inoltre il trasporto HTTP in modo da esercitare le dipendenze di collegamento ZIP/HTTP del gestore pacchetti. Preservare il messaggio diagnostico in inglese e il contratto strutturato dei codici dell'API sorgente indipendentemente dagli snapshot di visualizzazione del pacchetto.

<a id="native-module-compatibility"></a>

## Compatibilità dei moduli nativi

Un pacchetto nativo dinamico può dichiarare `target.abis["native-extension-compat"]` e `requires.core`. Il campo `coreBuild` della voce registra la build di Core usata per produrre il binario. Il caricatore verifica l'ABI effettiva dell'host e la voce di pacchetto verificata. Un `target.coreBuild` dichiarato vincola la build dell'host. I caricamenti diretti di librerie e le registrazioni statiche richiedono la build di Core corrispondente.

Dichiarare le versioni supportate di ciascuna dipendenza in `dependencies.<name>.version`. Per un target che necessita di una specifica dipendenza nativa, registrare lo SHA-256 dell'archivio della dipendenza diretta in `extensions["veroscript.native-dependencies"]`. Installazione, composizione dell'ambiente e distribuzione validano l'identità dell'archivio selezionato.

Dopo l'aggiornamento di Core sulla stessa piattaforma, `install` rivalida il grafo e conferma un lock aggiornato. Gli archivi compatibili mantengono le proprie versioni e i propri digest. `--locked` richiede il target registrato nel lock originale.

## Transazioni e ciclo di vita

Preparare in staging gli snapshot dei sorgenti e i dati generati, quindi pubblicare contenuti immutabili e confermare requisiti/lock/stato/proprietà con journal ripristinabili. Il precommit rivalida tutti gli input di pianificazione e l'identità dello storage; preservare le modifiche esterne e rifiutare piani obsoleti. Ripristino e rollback non devono ereditare un token già cancellato. Un lettore deve rifiutare una transazione incompleta.

Ogni generazione mantiene un lease di file tra processi. clean verifica ricevute, tutte le configurazioni di target, proprietà, contenuti e lease attivi; preservare file modificati o estranei. Il ripristino può raccogliere generazioni orfane pubblicate solo con ricevute di proprietà complete e metadati di lease. Gli host gestiscono separatamente lo staging abbandonato. I callback sono accessi sincroni presi in prestito; evitare il rientro nello stesso ambiente. Le implementazioni native conservano i lease di snapshot/moduli fino ai distruttori finali.

Il replay della transazione valida l'intero journal (destinazioni consentite univoche, dati stringa/null e budget per record) e i byte correnti dei file prima di scrivere. Ogni file deve corrispondere al valore `old` o `new` del journal; altri contenuti restituiscono `recovery-conflict` e conservano il journal e la modifica esterna. Il replay ricontrolla a ogni scrittura e salta i valori già ripristinati. Se il rollback non può procedere, `recovery-required` preserva la transazione pendente. Eseguire il backup delle modifiche esterne, ripristinare un valore registrato corrispondente, completare il ripristino, quindi riapplicare le modifiche. `JournalRecoveryTests` copre commit parziali, rollback, file mancanti, log malformati, percorsi duplicati e modifiche durante l'applicazione.

## Compilazione degli hook

`PackageInstallProcessing.cpp` usa i servizi pubblici di compilazione, controllo dell'analisi e VM di Core. `FLimits.HookConstantEvaluationLimits` viene passato a `FCompileOptions.ConstantEvaluationLimits` per ogni compilazione di preflight/esecuzione; è una policy host, non un campo JSON del pacchetto né del lockfile. I limiti di lavoro, profondità di chiamata, profondità di espressione e memoria devono essere positivi; è supportata una cache pari a zero. Mantenere la compilazione entro la scadenza/cancellazione dell'operazione sul pacchetto preservando l'osservatore di analisi e la diagnostica di cancellazione del chiamante. Le policy di runtime per istruzioni, tempo, memoria e numeri rimangono indipendenti. `ConstantHookTests` copre importazioni di sorgenti e librerie binarie, rami generici scartati, costanti uint64 esatte, limiti, cancellazione one-shot, nuovo tentativo senza cache e disinstallazione transazionale.

## Verifica

Compilare VeroScriptPackageManagerTests ed eseguire VeroScriptPackageManagerCliTests e VeroScriptPackageManagerSdkTests. Coprire sorgenti immutabili, cache offline, risoluzione dei target, utilizzo opzionale, archivi e nomi, credenziali con ambito, validazione lingua/formato, input tipizzati/segreti, budget degli hook, transazioni interrotte, modifiche concorrenti, lease di pulizia, analisi nativa/registrazione statica e dinamica, JIT esplicito e chiusure distribuite. Eseguire il consumer SDK installato contro un core non corrispondente come caso negativo; l'accettazione su piattaforma/dispositivo rimane separata.

```sh
cmake -S . -B build/package-manager -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON -DVEROSCRIPT_BUILD_PACKAGE_MANAGER=ON
cmake --build build/package-manager --config Release --target VeroScriptPackageManagerTests VeroScriptCli
ctest --test-dir build/package-manager -C Release --output-on-failure -R VeroScriptPackageManager
python Resources/Tools/Packaging/veroscript_docs.py check
python Resources/Tools/Packaging/veroscript_docs.py check-collection
```

[Protocollo del registro](registry-protocol.md) · [Utente](../../User/it-IT/index.md) · [Schemi](../../../Schemas) · [Esempi](../../../Examples)

## File elenco dipendenze

`PackageRequirements.cpp` espande gli argomenti posizionali di installazione e `FRequest.RequirementFiles` prima della mutazione dell'ambiente. Preservare validazione UTF-8, rilevamento cicli di inclusione, diagnostica con file sorgente/riga iniziale e i budget MaxManifestBytes/MaxMetadataBytes/MaxFiles/MaxDependencyDepth/MaxEdges. Unire vincoli ripetuti solo con sorgente/impostazioni compatibili. Conservare gli hash degli input e ricontrollarli prima del commit; una modifica concorrente restituisce requirements-changed. Il contenuto del file non può abilitare hook né alterare la policy del registro. Coprire opzioni CLI brevi/lunghe, richieste C++, percorsi locali annidati e tra virgolette, risoluzione con vincoli da registro e replay locked/offline. I campi di protocollo e i valori dei codici diagnostici restano stabili; le voci del file sono input utente e non cataloghi di localizzazione.

## Servizio elenco dipendenze

`FRequest.RequirementFiles` espone lo stesso servizio solo per installazione delle opzioni CLI `-r` / `--requirement`. I percorsi relativi di primo livello richiedono `Environment.WorkingDirectory`; i percorsi annidati usano il file contenitore. `Private/PackageRequirements.cpp` analizza gli input prima delle scritture di gestione e delimita letture UTF-8, inclusioni, voci e metadati aggregati tramite `FLimits` / `FWork`. Gli hash dei sorgenti vengono verificati prima del commit dell'installazione; elenchi invariati non devono essere distribuiti con un progetto bloccato perché dipendenze canoniche e sorgenti sono memorizzati in `veroscript-project.json` / `veroscript.lock`. Usare di nuovo esplicitamente `-r` richiede che gli elenchi selezionati e le sorgenti di archivi locali restino disponibili. Non è necessaria alcuna modifica a core, endpoint del registro o versione del formato. Includere i [casi degli elenchi di dipendenze](../../User/it-IT/index.md) nell'accettazione di libreria, CLI e SDK installato.

## Integrità dell'ambiente e dell'output

La selezione in sola lettura rifiuta una prima installazione interrotta anche quando non esiste alcun record di progetto/stato. Un journal `committed` residuo è leggibile solo dopo aver validato identità, destinazioni e ogni file corrente rispetto a `new`; i lettori non lo rimuovono mai. Calcolare il budget della fase di journal più lunga prima della prima scrittura.

L'aggiornamento online tratta le `signatures` dell'artefatto come metadati immutabili del lock. `pack` e `deploy` pubblicano l'output in staging atomicamente senza sostituire una destinazione esistente. I file possono usare un fallback sicuro basato su hard link; le directory richiedono supporto nativo per la rinomina senza sostituzione. Le operazioni non supportate falliscono senza fallback di sovrascrittura.

La composizione usa gli archi di dipendenza verificati dello snapshot, inclusi i grafi di distribuzione con dipendenze solo-compilazione omesse. I pacchetti elaborati richiedono configurazione corrispondente e contesto di dipendenza selezionato completo. I caricatori nativi senza elaborazione di installazione richiedono identità immutabili corrispondenti solo per i provider di librerie esterne a cui fanno effettivamente riferimento. Altrimenti restituire `combine-processing` e installare il grafo desiderato insieme. Dipendenze script non correlate non invalidano un caricatore.

Le distribuzioni conservano la configurazione di ciascun pacchetto sia nel relativo valore di pacchetto sia nello snapshot del progetto, anche quando riutilizzate come overlay. Le directory di output di distribuzione accettano un separatore finale. `list` e `show` rifiutano una prima installazione interrotta anche prima della creazione dello stato. Prima del commit, verificare ogni record di gestione scritto e conservato senza ulteriori callback host, mantenendo la scadenza originale. Il rollback preserva le modifiche esterne; i conflitti con i record scritti conservano il journal di ripristino.

## Integrazione applicativa e di build

`VeroScriptPackageRuntime` esporta il caricamento di ambienti congelati, la registrazione di risorse/estensioni native e il consumo di distribuzioni senza curl, risoluzione, installazione, hook o pubblicazione. Il gestore completo lo collega. Il decoder opzionale di artefatti di Core può essere fornito tramite `FClientOptions.ArtifactDecoder` per la fiducia sugli archivi e tramite `FCoreEnvironmentOptions.ArtifactDecoder` per importazioni protette di librerie. Chiavi native e callback non vengono mai serializzati nei lock. Il consumo di archivi firmati senza un servizio di fiducia corrispondente fallisce. Una policy configurata che richiede la firma rifiuta anche gli input non firmati. Gli hit di cache sono soggetti alla stessa verifica prima dell'estrazione.

La distribuzione esporta l'utilizzo runtime per impostazione predefinita; le applicazioni sorgente conservano esplicitamente l'utilizzo runtime e di compilazione. Pubblicazione della distribuzione e consumer cooperano tramite `AcquireDeploymentDirectoryLease`; i publisher devono detenere un lease esclusivo per la sostituzione e i consumer conservano lease condivisi. I binding e le risorse native conservano i propri proprietari di ambiente immutabili. `Build::FServices` fornisce entrambi i callback `Deploy` e `LeaseDeployment`, senza mai invocare install come fallback.

### Modifiche al backend del registro per distribuzioni firmate

Gli endpoint esistenti rimangono invariati: ricerca, dettagli pacchetto/versione, download artefatti, allocazione/PUT di caricamento e pubblicazione in append. Aggiungere il campo opzionale `signatures` sull'artefatto con l'array comune non vuoto di al massimo 16 record. Ogni record associa il tipo `distribution`, lo SHA-256 finale dell'archivio, la lunghezza decimale canonica in byte, l'algoritmo e ID/versione della chiave pubblica. Lo stesso array viene inviato nell'allocazione di caricamento e nella pubblicazione, restituito nei record degli artefatti di versione, salvato nei record di ripristino/lock e preservato attraverso i mirror. Non viene inviata alcuna chiave privata. Firme omesse sono diverse da un array null o vuoto non valido.

Il server deve calcolare autonomamente lunghezza e digest dell'archivio, validare la struttura del record e l'associazione del soggetto, preservare esattamente i record e mantenere immutabili digest/lunghezza/manifest/target/requisiti/firme di un artefatto esistente. L'append sulla stessa versione continua a richiedere metadati di pacchetto identici e target disgiunti, rifiuta atomicamente le sovrapposizioni e utilizza la chiave di idempotenza esistente. La conferma del ripristino include le firme; scartarle o sostituirle non costituisce un commit riuscito. Autenticazione e autorizzazione del publisher rimangono indipendenti dalla fiducia del client sulla firma. I backend non supportati devono rifiutare chiaramente il campo opzionale anziché scartarlo silenziosamente. I contenitori di distribuzione per l'installazione rimangono ZIP standard; i contenitori applicativi non sono accettati implicitamente dal registro.

CLI: `veroscript install name --application-options /absolute/trust-options.json` configura il servizio nativo opzionale. Le opzioni host usano lo schema Application e percorsi assoluti; `requireSignature` è una policy del consumer. Gli archivi locali usano `<archive>.sig.json`. Le installazioni da URL diretto non indovinano un secondo URL di download per le firme; usare i metadati dell'artefatto del registro oppure scaricare localmente l'archivio e il suo sidecar fornito esplicitamente. Gli hook di installazione rimangono autorizzati separatamente.

<!-- docs-navigation -->

---

[VeroScript](../../../../../Resources/Docs/Developer/it-IT/index.md) · [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)