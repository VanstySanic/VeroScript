# Creare distribuzioni

`pack` legge `veroscript-package.json` quando è presente. Altrimenti legge `veroscript-project.json` e ottiene i metadati di distribuzione da `packageManager.distribution` (un oggetto o un nome di file JSON relativo al progetto). Il packaging del progetto genera un `veroscript-package.json` separato nell'archivio ed esclude la configurazione sorgente del progetto. I filtri di file devono includere il manifest di pacchetto generato e ogni voce dichiarata.

## Manifest e dipendenze

Mantenere veroscript-package.json alla radice dello ZIP. I nomi usano da 2 a 64 lettere minuscole/cifre con trattini singoli ed escludono i nomi di dispositivo riservati. Le versioni usano major.minor.patch con prerelease opzionale e senza metadati di build. I requisiti accettano versioni esatte o intersezioni di confronti separati da spazi bianchi. Il runtime valida inoltre percorsi, target, identità e grafi di dipendenza completi; la sola validazione dello schema non è sufficiente.

```json
{
	"format": "veroscript-package",
	"formatVersion": "0.2.1",
	"name": "demo-math",
	"version": "0.1.1",
	"entries": {
		"modules": {
			"demo/math.vs": "scripts/math.vs"
		}
	}
}
```

Le dipendenze dichiarano l'utilizzo runtime/compile/development. --development seleziona le dipendenze di sviluppo; le dipendenze opzionali richiedono `packages.<name>.enabled=true`. Le prerelease richiedono un requisito prerelease esplicito o --prerelease. Un nome canonico di pacchetto ha una sola versione e sorgente in un ambiente. Solo le dichiarazioni radice runtime applicabili entrano nella distribuzione; l'installazione transitiva non concede il permesso a una dipendenza diretta non correlata.

## Risorse, input e testo visualizzato

Esporre le importazioni pubbliche tramite entries.modules e i gruppi di risorse con nome tramite resources. I percorsi nei pacchetti sono percorsi relativi portatili senza traversal, collegamenti o alias di dispositivo. Le risorse opzionali mancanti differiscono dai file di proprietà della ricevuta mancanti o modificati; gli errori di integrità non devono essere trattati come assenze ordinarie.

Una radice di localizzazione contiene directory BCP 47 normalizzate e una baseline JSON en-US. Le traduzioni possono omettere chiavi della baseline ma non possono aggiungerne di nuove, duplicare chiavi tra file né cambiare formatId. Le stringhe semplici sono letterali, comprese le parentesi graffe; i messaggi formattati usano esplicitamente pattern e formatId=vero.named. Le chiavi di visualizzazione standard includono package.displayName, package.description, install.before/install.after e `inputs.<name>.description`. I messaggi standard con nome ricevono package.name e package.version. Questi cataloghi non modificano la diagnostica di script/compilatore.

```json
{
	"package.displayName": "Demo Math",
	"install.after": {
		"pattern": "{package.name} {package.version}",
		"formatId": "vero.named"
	}
}
```

Gli input conservano tipi string, boolean, integer o enum. Usare `--input=name=<JSON>` per input ordinari e --secret-env=name=ENV_NAME per stringhe sensibili. I segreti rimangono limitati all'operazione e non possono essere sostituiti da template dichiarativi. Le chiavi qualificate per versione `<package>@<version>.<input>` hanno precedenza su `<package>.<input>` e sul nome semplice. La CLI non è interattiva per impostazione predefinita.

## Elaborazione dell'installazione e limiti

Le azioni dichiarative di copia/template scrivono solo nella nuova area generata. Gli hook script richiedono --allow-hooks e un punto di ingresso esportato non generico void entry(std::package::install_context). Usano le risorse consentite e le scritture generate; servizi di file/ambiente/console/task/indirizzi/orologio e registrazione nativa dei pacchetti non sono disponibili. Cancellazione e budget VM sono cooperativi, non una sandbox del sistema operativo.

Valori predefiniti: 1.000.000 di istruzioni per hook, 2.000 ms di tempo per hook, 16 MiB per operazione del servizio di testo delle risorse, 64 MiB di quota buffer per hook e 65.536 byte di visualizzazione. Questi non limitano l'intero heap. Gli hook ricevono input tipizzati e uno snapshot di visualizzazione indipendente. I processori fidati personalizzati sono servizi host con versioni esplicite e identità di implementazione. Gli output generati dipendenti dalla configurazione richiedono la reinstallazione dopo le modifiche alla configurazione. uninstall --skip-hooks è un'opzione esplicita di ripristino che segnala un avviso.

La compilazione degli hook usa i normali percorsi di Core per `constexpr`, `if constexpr`, generici e importazioni di sorgenti/`.vslib`. Ogni compilazione condivide un unico budget di valutazione costante: 1.000.000 di unità di lavoro, 64 chiamate di profondità, 256 livelli di espressione, 16 MiB di memoria di valutazione e 8 MiB di cache per impostazione predefinita. Gli host configurano `FLimits.HookConstantEvaluationLimits`; solo `MaxCacheBytes` può essere zero per disabilitare la cache. La compilazione di preflight e di esecuzione, inclusi gli hook di disinstallazione, usa la stessa policy. La compilazione rispetta la scadenza totale e la cancellazione dell'operazione sul pacchetto; il timeout VM di 2.000 ms si applica separatamente all'esecuzione. I limiti numerici e di buffer rimangono policy di runtime.

## Registri e pubblicazione

La CLI usa come valore predefinito https://veroscript.org/api quando né la configurazione del progetto né il lockfile definiscono la sorgente ufficiale. --registry-api sostituisce questo fallback; packageManager.registries.official configura una sorgente di progetto. Gli host integrati configurano comunque esplicitamente FClientOptions.OfficialApi o una sorgente di progetto. HTTPS verifica i certificati; --allow-http è solo una scelta esplicita di sviluppo. --credential-env legge il valore dell'header Authorization, ad esempio Bearer YOUR_TOKEN, senza il nome del campo Authorization:. Senza --credential-scope, le credenziali sono limitate a --registry-api o all'API ufficiale integrata; solo gli URL entro tale ambito di origine/percorso ricevono credenziali. Impostare esplicitamente --credential-scope per un'API di progetto o un mirror esterno a tale ambito. Non inserire mai credenziali nei lock o nei manifest sorgente.

Un mirror configurato richiede trustedMirror=true; --mirror autorizza solo la sorgente ufficiale per quell'invocazione. allowOriginFallback ha valore predefinito false. I reindirizzamenti rimuovono gli header sensibili al cambio di origine/ambito e non declassano mai HTTPS.

## Pubblicare piattaforme aggiuntive

Usare publish per creare una versione o aggiungere ulteriori artefatti di piattaforma alla stessa versione. Tutti gli archivi forniti devono avere lo stesso nome di pacchetto, versione, dipendenze e conflitti. I target nei loro manifest devono essere disgiunti tra loro e rispetto agli artefatti già pubblicati. Vincoli diversi su sistema operativo o architettura possono distinguere le piattaforme; versioni minime o capacità diverse da sole non bastano. Un artefatto portatile si sovrappone a ogni target.

ID, byte e metadati degli artefatti esistenti rimangono immutabili. Un artefatto identico viene riutilizzato senza un altro upload; byte modificati per un target esistente richiedono una nuova versione del pacchetto. Cambiare solo il nome del file dell'archivio non crea un target diverso. Dopo un risultato di rete incerto, conservare gli archivi originali e la cache di pubblicazione e riprovare con gli stessi file. Il client verifica il registro prima di confermare il successo.

Fornire ciascun archivio una sola volta per comando; due input con byte di archivio identici vengono rifiutati anche se i loro nomi di file differiscono.

```text
veroscript install example-math@0.1.1
veroscript publish ./library.vspkg
veroscript publish ./gui-0.1.1-windows-x64.vspkg ./gui-0.1.1-linux-x64.vspkg
veroscript publish ./gui-0.1.1-macos-arm64.vspkg
veroscript install example-math@0.1.1 --registry-api=https://your-host/api/v1
```

[Schema del pacchetto](../../../Schemas/veroscript-package.schema.json) · [Schema di localizzazione](../../../Schemas/veroscript-package-localization.schema.json) · [Manifest di esempio](../../../Examples/Local/library/veroscript-package.json)

<a id="native-package-targets"></a>

## Voci native e pacchetti CLI

Una voce nativa `compiler` può dichiarare `sourceExtensions` e `analysisImports`. Impostare `analysisSafe` a `true` richiede collegamento dinamico ed estensioni sorgente dichiarate. Una voce `cli` può elencare i comandi che compilano senza eseguire il programma di input in `commandLine.compileOnly`. Ogni nome in quell'elenco deve comparire anche in `commandLine.commands`.

Le voci native richiedono `id`, `path`, `linkage` e `roles` in `entries.native`. Il campo `componentVersion` verifica la versione del descrittore nativo; l'analisi delle voci bindings/compiler richiede sia questo sia `catalog`. Le stringhe di ruolo supportate sono `bindings`, `compiler`, `provider` e `cli`; l'insieme dei ruoli nel manifest deve corrispondere al descrittore della libreria interrogata.

Dichiarare sistema operativo, architettura e ambiente in `target.os`, `target.arch` e `target.environment`. Usare `veroscript env --json` per ispezionare le informazioni di target del Runtime previsto. Scegliere uno dei due campi ABI delle estensioni native.

- Per un pacchetto legato alla build esatta, impostare `target.abis["native-extension"]` e `target.coreBuild` in modo che corrispondano alla build dell'host.
- Per un pacchetto dinamico compatibile, impostare `target.abis["native-extension-compat"]` e un requisito specifico sulla versione di Core in `requires.core`. Ogni voce nativa deve usare `linkage: "dynamic"` e includere `componentVersion` e `coreBuild`. Questo `coreBuild` a livello di voce identifica la build di Core che ha prodotto la libreria. Per vincolare anche l'host consumatore a una build esatta, impostare `target.coreBuild`.

Una voce `cli` registra comandi/opzioni nel servizio host CLI. Una volta che il pacchetto è installato e abilitato nell'ambiente selezionato, i comandi sono disponibili con i loro nomi registrati; non è necessario alcun selettore di libreria. Disabilitare il pacchetto rimuove quei comandi dalla scoperta. Le voci solo-CLI vengono saltate nell'analisi e negli host privi del servizio CLI. I ruoli combinati bindings/compiler richiedono comunque il normale catalogo di analisi e la versione del componente. L'installazione del pacchetto valida il normale artefatto immutabile e i metadati del caricatore.

[Uso dei comandi](../../../../../VeroScriptCli/Resources/Docs/User/it-IT/index.md)

I pacchetti installabili ufficiali di VeroScript usano il prefisso `vs-`, ad esempio `vs-asmjit`; il suo ID di backend JIT rimane `asmjit`. Il registro ufficiale riserva questo prefisso ai publisher ufficiali autorizzati. Pacchetti locali o da sorgenti private con lo stesso prefisso non sono automaticamente ufficiali; la verifica dell'origine e dell'artefatto continua ad applicarsi.

Gli ID delle voci native usano lettere/cifre ASCII minuscole separate da trattini singoli, senza trattini iniziali o finali. Lo schema accetta 2–64 caratteri; un descrittore nativo memorizza 64 byte incluso il terminatore NUL, quindi usare al massimo 63 caratteri per un modulo nativo reale. L'ID dichiarato deve essere uguale al descrittore e a qualsiasi ID atteso. `entries.backends[].module` fa riferimento a un ID provider nativo dichiarato, non a un ID di servizio host.

Ogni voce con il ruolo `cli` dichiara i propri comandi o opzioni in `entries.native[].commandLine`. Usare `commands` per i nomi dei comandi registrati e `options` per i nomi nudi di opzioni lunghe mappati a un booleano. Usare `true` per un'opzione che accetta un valore e `false` per un flag. Per dichiarare l'assenza di input CLI, dichiarare `"commands": []` o `"options": {}`. La guida di base legge il manifest. Un comando o un'opzione richiesta attiva la voce che la dichiara. Un nome di comando nudo ha precedenza su un file con lo stesso nome. Usare `./name` o `-- name` per selezionare esplicitamente il file.

Una voce nativa che combina `cli` con bindings o un altro ruolo richiesto può pubblicare un registratore differito durante `Create` usando `Packages::IDeferredCommandLineExtensionService` da `VeroScriptPackageCommandLine.h`. Richiedere `veroscript.cli.deferred` alla versione `0.3.1` e fornire una funzione più stato di proprietà dell'istanza nativa. L'host pacchetti invoca la funzione una sola volta quando seleziona il ruolo CLI pubblicizzato, anche se i binding sono già attivi. Mantenere la ricerca dei servizi specifici CLI e la registrazione dei descrittori in quella funzione. Un'estensione caricata esplicitamente può ricadere sul servizio esistente `veroscript.cli` quando il servizio differito è assente.

### Distribuzioni ufficiali di backend e GUI

Le release JIT e di base con supporto script forniscono file `.vspkg` installabili accanto ai consueti archivi portatili ZIP/tar con directory di prodotto. Solo un archivio con un `veroscript-package.json` alla radice è installabile. L'installazione ha come destinazione predefinita il progetto corrente; `--path` accetta un percorso di progetto relativo o assoluto e `--root` seleziona un ambiente Runtime/SDK.

```text
veroscript install ./vs-asmjit-0.7.1-win-x64.vspkg --path ./MyProject
veroscript --path ./MyProject --jit-backend asmjit --backend jit ./MyProject/main.vs
```

L'adattatore GUI usa il servizio esistente `veroscript.gui.tools` dell'host. Usare una CLI/Runtime abilitata per GUI corrispondente oppure un host integrato assemblato esplicitamente con GuiScript. L'installazione non incorpora la GUI nel solo Core. SDL3, RmlUi, Stb e FontBackend restano provider installati e selezionati indipendentemente. Le dipendenze offline necessitano di sorgenti di archivio esplicite nelle dipendenze del progetto o negli input del comando.

## Voci di backend e selezioni riservate

`entries.backends[]` richiede `service` e `id`, usando la grammatica degli ID di pacchetto (2–64 lettere/cifre ASCII minuscole con separatori a trattino singolo). `auto` e `none` sono valori di selezione riservati e non possono essere ID di backend. Scegliere esattamente una forma: `module` fa riferimento a una voce nativa dichiarata con il ruolo `provider`, escludendo `path` e `contract`; oppure `path` più `contract` dichiara una libreria VM/JIT dedicata, esclude `module` e richiede che sia `service` sia `contract` siano entrambi `vm` oppure entrambi `jit`. La validazione del target nativo e dell'ABI continua ad applicarsi. Nella sezione `services` del progetto, omettere `backend` eredita la selezione automatica; un valore esplicitamente vuoto o `none` disabilita, e `auto` richiede candidati automatici.

Gli host applicativi riconoscono `--<service>-backend` prima degli argomenti dello script. I pacchetti possono aggiungere alias con nome lungo in `entries.backendOptions` mappando ogni nome nudo al proprio ID di servizio, ad esempio `{"display-engine":"graphics"}`. Runtime e Launcher leggono gli alias dall'ambiente applicativo incluso, dall'ambiente selezionato esplicitamente tramite `--path` o dall'ambiente predefinito rilevato dall'applicazione esterna. L'alias e `--path` possono comparire in qualsiasi ordine tra gli argomenti dell'host. Quando un'applicazione richiede opzioni di fiducia esplicite, fornirle prima degli alias che dipendono dai suoi metadati. Posizionare gli argomenti dello script dopo `--`.

<!-- docs-navigation -->

---

[VeroScript](../../../../../Resources/Docs/User/it-IT/index.md) · [en-US](../en-US/authoring.md) · [de-DE](../de-DE/authoring.md) · [es-ES](../es-ES/authoring.md) · [fr-FR](../fr-FR/authoring.md) · [it-IT](authoring.md) · [ja-JP](../ja-JP/authoring.md) · [ko-KR](../ko-KR/authoring.md) · [pt-BR](../pt-BR/authoring.md) · [ru-RU](../ru-RU/authoring.md) · [zh-CN](../zh-CN/authoring.md) · [zh-TW](../zh-TW/authoring.md)