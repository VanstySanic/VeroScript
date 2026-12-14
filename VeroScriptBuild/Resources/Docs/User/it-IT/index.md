# Compilazione e impacchettamento delle applicazioni

`--build-file <file>` seleziona qualsiasi nome di file di configurazione usando un percorso assoluto o un percorso relativo alla directory di avvio del comando. Senza `--path`, la sua directory padre diventa la radice del progetto; con `--path`, gli input di configurazione rimangono relativi a quella radice selezionata. Il nome di file predefinito è `veroscript-build.json`.

Il servizio opzionale `VeroScriptBuild` esegue un grafo rigoroso `veroscript-build.json`. I percorsi all'interno della configurazione sono relativi alla radice del progetto selezionata esplicitamente. I percorsi CLI sono relativi alla directory di avvio; nessun comando modifica la directory del processo.

`--profile <name>` seleziona un profilo dichiarato in `profiles`; il valore predefinito è `release`. `--target <name>` seleziona un target e può essere ripetuto. Senza una selezione esplicita dei target, si applicano i `defaultTargets` configurati.

```sh
veroscript build --path /absolute/project --plan --json
veroscript build --path /absolute/project --build-file /absolute/config/release.json --plan --json
veroscript build --path /absolute/project
veroscript build --path /absolute/project --target application --profile release
veroscript /absolute/project/dist/release/portable/application/sample.vsapp
```

`--plan` convalida i riferimenti e congela gli input senza eseguire processori, passaggi personalizzati, hook di installazione o sottoprocessi. `--allow-process` e `--allow-script` autorizzano i corrispondenti passaggi personalizzati solo durante l'esecuzione. `build` non installa dipendenze: installare e bloccare prima il progetto quando sono richiesti pacchetti. Eseguire un'applicazione distribuita con il suo ambiente esplicito, invece di sovrapporvi un progetto corrente non correlato.

Target: `library` produce un `.vslib`; `application` produce un `.vsapp` (compilato o sorgente); `distribution` produce un `.vspkg` o `.zip` installabile; `deployment` esporta un ambiente già installato; `bundle` combina un'applicazione e componenti opzionali; `custom` esegue un provider registrato esplicitamente o un processo/script autorizzato; `group` seleziona dipendenze. I riferimenti alle dipendenze usano `{ "target": "library", "output": "main" }`; i membri dell'albero sorgente aggiungono `"path": "main.vs"`.

La convalida dell'applicazione durante una build utilizza il target di build selezionato, inclusi piattaforma e ABI, anziché l'identità della macchina di build. Ciò consente di preparare un altro target quando sono disponibili i suoi componenti dichiarati; i componenti nativi risultanti richiedono comunque validazione ed esecuzione su quel target.

Il progetto `Resources/Examples/hello` incluso nel repository compila una libreria, applicazioni compilate/sorgente, rilasci in directory e ZIP e una distribuzione di installazione. Copiare il progetto in una posizione scrivibile prima di eseguirlo. Gli output nominati si trovano in `dist/<profile>/<target-identity>/<target>/`; l'identità portabile è `portable`. Le directory di rilascio appartengono alle relative ricevute di build. I file estranei o modificati non vengono mai sovrascritti. Mantenere attivi i lease degli artefatti restituiti mentre i consumatori nativi li utilizzano.

I passaggi memorizzati in cache richiedono configurazione invariata, input congelati, contenuto a monte, identità del provider e hash di output invariati. Le cache dei passaggi personalizzati necessitano di una dichiarazione deterministica esplicita e di un'identità di toolchain. La compilazione sensibile a crittografia/fiducia e i processori di compilazione dinamici vengono rieseguiti in modo conservativo. Un piano obsoleto fallisce; ottenere un nuovo piano dopo aver modificato gli input. Ogni target viene pubblicato atomicamente sullo stesso volume; un target successivo che fallisce non annulla i target indipendenti già completati.

Un passaggio `process` riceve un eseguibile e un array di argomenti, senza shell. Gli argomenti possono riferirsi a un oggetto di input/output nominato. Un passaggio `script` dispone di `build_read_text(input, relative)`, `build_write_text(output, relative, text)` e `build_message(text)`. Le importazioni sono limitate alla directory dello script, alle directory di input dichiarate e alle radici esplicite della libreria standard. I servizi della libreria standard per file system, ambiente, console, task, indirizzi e non determinismo sono disabilitati; si applicano i limiti VM di istruzioni, tempo, profondità, memoria e valori numerici. I provider nativi e i processi nativi sono capacità attendibili dell'host, non una sandbox del sistema operativo.

Runtime, ambiente delle dipendenze e launcher sono indipendenti. Le applicazioni sorgente richiedono un uso di distribuzione `["runtime", "compile"]`; le applicazioni compilate richiedono normalmente `["runtime"]`. `bundle.runtime` utilizza un componente `veroscript-runtime.json` verificato, copiando solo i file runtime elencati. Non copia mai un intero SDK. Un launcher generato utilizza un modello di bootstrap corrispondente esplicito; non viene eseguita alcuna ricerca in `PATH` né invocazione di compilatore. Un launcher PE/ELF a file singolo contiene lo stesso contenuto ZIP e materializza i componenti nativi in una cache di proprietà verificata. I wrapper Mach-O o specifici della piattaforma richiedono un provider personalizzato. Le dipendenze native specifiche del target richiedono output applicativi separati per ciascuna piattaforma/ABI; il contenuto portabile degli script può essere condiviso.

Schema: `Resources/Schemas/veroscript-build.schema.json`. Caricamento, crittografia e fiducia delle applicazioni sono descritti dal modulo Application. La protezione di build fa riferimento alle chiavi tramite ID/versione; non inserire segreti nei file di build. `--crypto-library <absolute-library> --keyring <absolute-file>` configurano il servizio nativo opzionale. I file keyring sono segreti dell'host e non devono essere copiati nei rilasci. Il comando `publish` del registro accetta distribuzioni di installazione, non contenitori applicativi.

Le applicazioni sorgente vengono convalidate rispetto al contenuto distribuito prima della pubblicazione. Definizioni portabili, macro di funzione e importazioni implicite vengono mantenute. I percorsi di ricerca per importazioni/stdlib di sviluppo in modalità sorgente vengono rifiutati: usare file/moduli insieme a un ambiente runtime esplicito. Materializzare gli overlay dell'editor come input sorgente generati. `Resources/Examples/generated` dimostra un generatore di script ristretto e riferimenti tipizzati all'albero sorgente. Le applicazioni in directory e a file singolo utilizzano firme di contenuto; la firma nativa è un passaggio separato.

Il riassemblaggio di un'applicazione firmata richiede una nuova policy di firma esplicita per il nuovo contenuto.

Gli inventari del Runtime Windows conservano i ridistribuibili MSVC predisposti e il relativo avviso. I bundle in directory/ZIP con Runtime integrato posizionano queste librerie accanto al launcher. I launcher a file singolo continuano a seguire i requisiti del caricatore nativo: una build con CRT dinamico richiede il corrispondente VC++ Redistributable sul target; usare una build sorgente coerente con CRT statico per i componenti nativi quando tale prerequisito deve essere rimosso.

Gli host integrati che eseguono passaggi `script` devono fornire esplicitamente una VM tramite `FServices::Compile.ScriptCompileExtensions.VmBackendFactory` o `VmBackendPath`; queste opzioni sono mutuamente esclusive. Una configurazione mancante segnala `script-vm`. Il comando desktop `build` utilizza la propria VM di prodotto mantenendo i controlli esistenti su permessi, istruzioni, scadenza, annullamento e memoria. Le modifiche al percorso o al contenuto della VM invalidano le ricevute del generatore; le factory personalizzate necessitano di un `FServices::Identity` stabile per riutilizzare le cache dei passaggi `script`.

<a id="embedding-build-service"></a>

## Integrazione del servizio di build

Usare `FBuildRequest::SourceScanExcludedDirectories` per saltare nomi di directory foglia nella scansione ricorsiva. `AdditionalSourceExtensions` aggiunge singole estensioni con un punto iniziale opzionale. La corrispondenza segue le regole di identità dei percorsi del file system host. Gli ingressi espliciti e le relative dipendenze effettive sono comunque sottoposti alla convalida di build.

Chiamare `FBuilder::InspectApplication` su un piano per una singola applicazione compilata con un ingresso sorgente diretto e nessuna policy di firma o crittografia sul target o sui suoi file. In caso di successo, verificare `Route`. `Declarations` restituisce le informazioni sulle dichiarazioni senza convalidare i normali corpi delle funzioni né pubblicare artefatti di build. `StandardBuild` esegue la build normale e può pubblicarne gli output. Per `Declarations`, conservare `PlanIdentity` e `Declarations.InputSnapshot`, quando disponibili. `CanReuseApplicationInspection` verifica la corrispondenza del piano e le risoluzioni correnti di input e importazioni. Gli overlay sorgente e i provider dinamici che non possono dimostrare input stabili possono essere ispezionati ma impediscono il riutilizzo.

Per fornire un writer di pacchetti, impostare `FServices::WriteModulePackage`. Scrivere una libreria Core standard o un'immagine applicativa solo nello `OutputPath` di staging fornito. Usare le `Options` fornite e chiamare `TrackInput` con un percorso assoluto prima di leggere un altro input. Conservare lo stato della callback in `Owners`. Build verifica l'immagine e prepara le applicazioni in staging tramite i servizi Application forniti prima della pubblicazione. Per consentire il riutilizzo delle ricevute per un writer deterministico, abilitare `bModulePackageWriterDeterministic` e assegnare a `Identity` un valore stabile che copra il writer e la configurazione del provider.

## Provisioning esterno bloccato su desktop e aggiornamento incrementale delle risorse

- **Provisioning esterno bloccato (`bundle.environment`)**: Le build desktop supportano `"environment": {"mode": "external", "provision": "locked"}` su un target concreto non portabile (ad esempio `"platform": "host"`). La radice del progetto deve contenere `veroscript-project.json` e `veroscript.lock`, e tutti gli archivi di dipendenze vendored referenziati per le installazioni offline vengono verificati tramite digest durante la build:

```json
{
	"format": "veroscript-build",
	"formatVersion": "0.1.1",
	"platform": "host",
	"defaultTargets": ["ext_locked"],
	"targets": {
		"app": { "kind": "application", "entry": "main.vs", "packageName": "demo.locked.app", "output": "app.vsapp" },
		"ext_locked": {
			"kind": "bundle",
			"application": { "target": "app", "output": "main" },
			"runtime": { "mode": "external" },
			"environment": { "mode": "external", "provision": "locked" },
			"layout": "vsapp",
			"output": "ext-locked.vsapp"
		}
	}
}
```

- **Aggiornamento incrementale delle risorse d'archivio (`BUILD-01`)**: Le voci di risorse pure d'archivio in `files` aggiornano gli archivi `.vsapp` senza ricompilare `program/entry.bin` solo quando la prova completa degli input di compilazione a tre fasi (`CompileInputProofVersion = 3`, ricevuta Build `cacheRevision = 7`) è invariata e non era attivo alcun processore di compilazione con `Cacheable = false`. I file a doppio uso, le letture non verificate o i processori non memorizzabili in cache ricadono automaticamente su una ricompilazione completa.

<!-- docs-navigation -->

---

[Documentazione utente](../../../../../Resources/Docs/User/it-IT/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
