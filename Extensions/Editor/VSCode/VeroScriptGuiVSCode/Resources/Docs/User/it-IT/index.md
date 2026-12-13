# VeroScript GUI in VS Code

Installa sia **VeroScript** sia **VeroScript GUI**, iniziando dall'estensione di base. Le build locali corrispondenti devono esporre l'API strumenti di base 1. Questa estensione complementare gestisce `.vswml` e `.vswcss`; `.vs`, LSP, DAP, selezione del Runtime e impostazioni del compilatore rimangono in VeroScript. Segue il tema di VS Code.

I task GUI utilizzano il Runtime validato dall'estensione di base corrispondente. Se il Runtime non può essere utilizzato, scegli un'installazione corrispondente con **Select Runtime** nella notifica di errore.

Per i file `.vs` che utilizzano API GUI, installa e abilita un pacchetto `vs-gui` corrispondente nel progetto. Il language server del Runtime dell'estensione di base lo scopre dal workspace. Per un ambiente di analisi linguistica selezionato separatamente, usa `veroscript.lsp.environmentPath` nell'estensione di base.

Con un language server del Runtime compatibile consapevole dei progetti già in uso, i buffer `.vswml` aperti vengono condivisi per l'analisi dei file `.vs` importatori. VeroScript GUI continua a fornire modifica del markup e suggerimenti strutturali. Gli errori GUI nativi appaiono nelle rispettive posizioni nel markup. I suggerimenti strutturali locali corrispondenti vengono omessi finché è presente la diagnostica nativa.

La modifica fornisce suggerimenti per widget, proprietà, `bind:` e `on:`, valori enum, percorsi di risorse, hover, outline, folding, evidenziazione dei tag e modifica dei colori a sei/otto cifre. I nomi originali e gli alias Mark distinguono tra maiuscole e minuscole. `bind:`/`on:` non richiedono `xmlns`. VSWCSS è il sottoinsieme nativo, non il CSS generico del browser. I messaggi strutturali sono informativi; il compilatore nativo decide la correttezza. Lo script inline è colorato, senza un LSP GUI separato né analisi semantica delle espressioni incorporate.

I suggerimenti integrati coprono tutti i 53 controlli GUI integrati — inclusi `ListView`/`ListItem`, `TreeView`/`TreeItem`, `TableView`/`TableColumn`/`TableRow`/`TableGroupHeader`, `ComboBox`, `TabView`/`TabItem`, `Menu`/`MenuItem`, `Dialog`, `ImagePreview`, `FormField`, `DatePicker`, `TimePicker`, `ColorPicker`, `RichText`, `ToolBar`, `StatusBar`, `DockPanel` e `DockWorkspace` — con proprietà ed eventi ereditati. SelectionColor / selection-color supporta la modifica dei colori nel markup; Popup Placement offre below, right e center. L'esecuzione richiede provider GUI ricompilati e librerie script corrispondenti; mantieni provider nativi e consumer provenienti da build corrispondenti. [Framework GUI](../../../../../../../../Modules/Multimedia/VeroScriptGui/Resources/Docs/User/it-IT/Reference/Framework.md).

Usa **VeroScript GUI: Check GUI**, **Compile GUI Application**, **Preview GUI**, **Select GUI Entry** e **Show GUI Output**. Preview avvia l'applicazione nativa, non una webview; il Runtime corrispondente supporta `gui-preview --inspect` per snapshot di ispezione in sola lettura e l'hot reload dei file `.vswcss` esterni senza ricompilazione degli script. Configura un Runtime corrispondente abilitato a GUI/scripting con `veroscript.runtimePath` e installa i provider nativi richiesti dalla tua applicazione. La modifica di per sé non avvia alcun processo nativo.

I comandi GUI espliciti possono compilare l'intero framework a freddo e richiedere oltre un minuto. Il task viene eseguito in modo asincrono; usa i controlli dei task di VS Code per interromperlo quando necessario.

## Impostazioni del workspace

`veroscriptGui.entry` seleziona `.vs`/`.vswml` o un `.vsapp` compilato per check/preview. Se vuoto usa il file selezionato; un file di stile usa il file `.vswml` fratello con lo stesso nome. Usa un ingresso esplicito per stili condivisi. `assets` incorpora file durante la compilazione, `packageName` assegna un nome al risultato e `schemaFiles` fornisce suggerimenti aggiuntivi per l'editor. Questi array sostituiscono i rispettivi valori predefiniti.

`backends` accetta `platform`, `graphics`, `gui`, `image`, `font` e `text-layout`. Valori omessi o vuoti dell'estensione ereditano l'ambiente nativo; un ID backend esplicito seleziona tale backend, `auto` richiede la selezione nativa dei candidati e `none` disabilita quel servizio. Disabilitare un servizio di anteprima obbligatorio segnala un errore nativo. `environmentPath` carica esplicitamente un ambiente di pacchetti CLI con `--path`, dopo le scelte dei backend. Non configura l'LSP di base né il debugger. Argomenti di esecuzione, ambiente, cwd e flag del compilatore ereditano le impostazioni di base. Check/compile usano VM senza modulo JIT; preview eredita il backend di esecuzione. `previewFrames` è 0 per nessun limite fornito oppure un intero sicuro positivo solo per `.vswml`. `.vs` gestisce il proprio ciclo.

La factory nativa standard Context effettua il fallback a `rmlui` solo quando l'argomento del costruttore, l'invocazione e i valori predefiniti di applicazione/ambiente non forniscono alcuna scelta; `auto` e `none` espliciti vengono preservati. Un'impostazione vuota dell'estensione omette l'override, mentre un valore backend esplicitamente vuoto memorizzato nell'ambiente nativo disabilita il servizio. Le opzioni di esecuzione VM/JIT restano nell'estensione di base e non sono ruoli di servizio GUI.

Percorsi e processi appartengono al workspace extension host, incluse le sessioni remote. Impostazioni/task GUI relativi si risolvono rispetto alla cartella workspace proprietaria, o alla directory del file selezionato in assenza di cartella. Variabili supportate: `${workspaceFolder}`, `${file}`, `${fileDirname}`, `${env:NAME}`. Le variabili file richiedono un file sorgente; le variabili workspace richiedono una cartella. Le risorse dei documenti nativi si risolvono invece accanto al loro file dichiarante. Gli ID di risorse opachi rimangono opachi.

## Task e metadati

I task usano `type: "veroscript-gui"`, `action: "check" | "compile" | "preview"` e `input`. Compile richiede inoltre `output` terminante in `.vsapp`. I campi opzionali sono `assets`, `name`, `frames`, `args`, `backends`, `environmentPath`; gli array sostituiscono i valori ereditati. `args` si applica a preview. I comandi chiedono di salvare i sorgenti partecipanti non salvati; i task configurati seguono la policy di salvataggio dei task di VS Code. Salva separatamente le dipendenze al di fuori degli ambiti sorgente configurati. Gli errori nativi collegano file/riga; le colonne in byte UTF-8 non vengono visualizzate come posizioni UTF-16.

I file personalizzati `*.veroscript-gui.json` ricevono la validazione dello schema JSON. Aggiungi i loro percorsi a `schemaFiles`. Usa `schemaVersion: 1`, `types` con `name`, `mark` opzionale, `bases`, `properties`, `events`; i membri richiedono `name` e `type`, con `mark`, `bindable`, `style`, `values`, `description` opzionali. Questi metadati non possono registrare binding o processori di runtime. Gli alias di tag ambigui vengono soppressi.

```json
{
	"schemaVersion": 1,
	"types": [
		{
			"name": "Demo::Card",
			"mark": "card",
			"bases": ["VS::Gui::Widget"],
			"properties": [
				{ "name": "Title", "mark": "title", "type": "string", "bindable": true }
			]
		}
	]
}
```

Per completamento e debug `.vs` consapevoli della GUI, configura un host compatibile e un catalogo di binding tramite l'estensione di base. Non esiste avvio automatico dei processori GUI, debugger GUI o designer visuale. I file oltre 2 Mi unità di codice UTF-16 interrompono l'analisi strutturale locale.

Il completamento funziona in intestazioni non completate e dichiarazioni CSS a EOF, preserva gli spazi prima di `=`/`:` e sostituisce dimensioni numeriche senza accodare cifre duplicate. Le intestazioni chiuse non offrono attributi e i nomi dei selettori di classe/ID non offrono tipi di widget. I link URL CSS seguono le regole native di maiuscole/minuscole ed escape. I commenti XML all'interno dei corpi script/style conservano il loro ambito strutturale.

La compilazione GUI richiede il supporto nativo Application e produce il contenitore applicativo standard `.vsapp`. Lo stesso artefatto funziona con GUI check/preview e con i normali comandi CLI inspect/check/run quando l'host fornisce supporto GUI e i provider richiesti. Ricompila eventuali artefatti GUI `.vsapp` grezzi precedenti. Le scelte dei backend restano esplicite; l'estensione non seleziona automaticamente RmlUi.

Il normale comando CLI `--check` può validare il file `.vsapp` generato come contenitore autonomo oppure usare `--path` per selezionare un ambiente di pacchetti corrispondente. GUI check usa `environmentPath` per selezionare tale ambiente. Usa il Runtime aggiornato e un ambiente installato corrispondente; dopo un aggiornamento Core/ABI, rigenera gli ambienti destinati a una build precedente.

Usa un Runtime completo corrispondente con il suo modulo `Vm/` incluso e abilita `vs-gui` e gli eventuali pacchetti backend compatibili richiesti nel progetto. La verifica e la compilazione GUI possono eseguire processori di compilazione basati su script e necessitano sia della VM del Runtime sia dei provider GUI selezionati. La selezione dei provider resta esplicita; lo snapshot dei metadati dell'editor descrive le dichiarazioni modificabili piuttosto che le implementazioni di notifica a runtime.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/User/it-IT/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
