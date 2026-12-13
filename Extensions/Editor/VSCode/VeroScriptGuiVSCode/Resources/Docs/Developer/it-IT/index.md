# Sviluppo di VeroScript GUI per VS Code

## Architettura

L'accettazione GUI nativa deve utilizzare una coorte corrispondente di Core, Tooling, VM e provider; versioni di prodotto uguali non attestano la compatibilità ABI. Mantieni separata la validazione dei metadati dell'editor dalla verifica effettiva, dalla compilazione del contenitore applicativo e dall'esecuzione limitata dell'anteprima.

La regressione sugli artefatti controlla il file `.vsapp` generato tramite `gui-check` consapevole dei provider, `--check` ordinario autonomo e `--check` ordinario con l'ambiente del progetto sorgente e gli argomenti di compilazione selezionati. Ciò include un percorso esplicito della libreria standard insieme a `--path`, coprendo la deduplicazione nativa della radice della libreria standard. La scadenza complessiva del test copre i task nativi e i comandi di validazione dell'archivio; ogni comando mantiene una propria scadenza limitata. Rigenera gli ambienti di test installati quando cambia la coorte Core/ABI nativa.

Mantieni Runtime/LSP/DAP nell'estensione di base. Il codice GUI usa `Public/api.d.ts` API 1 tramite l'attivazione della dipendenza, risolvendo una toolchain con ambito specifico solo per l'esecuzione esplicita. L'URI del sorgente risolve le variabili di esecuzione di base mentre la cartella proprietaria del task determina la configurazione. La modifica e l'enumerazione automatica dei task non risolvono né avviano strumenti nativi; la risoluzione di un task configurato può interrogare la versione della CLI. I sorgenti nativi di produzione GUI restano indipendenti.

I modelli di markup e stile vengono memorizzati nella cache per versione del documento. Il parsing è limitato; i risultati asincroni di metadati/percorsi vengono scartati dopo modifiche o annullamenti. Le cache e i watcher degli schemi personalizzati sono delimitati dalla configurazione risolta. I tag Original/Mark restano case-sensitive, gli alias ambigui vengono omessi e i metadati ereditati vengono attraversati una volta per indice. Non trasformare i suggerimenti del compilatore in autorità semantica.

## Build e accettazione

Usa Node.js 22.18+ e VS Code desktop 1.106+. Esegui ogni blocco dal modulo indicato. Installa le dipendenze di entrambi i moduli: le dichiarazioni pubbliche condivise fanno riferimento ai tipi SDK di base di VS Code. Lo sviluppo di integrazione avvia entrambe le estensioni; i test impacchettati installano entrambi i file VSIX locali in un profilo isolato. La CLI di test non deve scaricare dal Marketplace la dipendenza non pubblicata.

```sh
# VeroScriptVSCode
npm ci
npm run typecheck
npm run package
# VeroScriptGuiVSCode
npm ci
npm run typecheck
npm run test:unit
npm run test:integration
npm run package
npm run package:contents
node Resources/Tools/test.mjs --packaged --skip-build
```

Esegui le suite desktop Extension Host una alla volta. Finestre di test VS Code simultanee possono contendersi il focus dell'editor usato dai casi di accettazione del completamento, undo e Invio.

L'accettazione dei task GUI nativi concede 600 secondi per ciascun task di verifica, compilazione o anteprima e regola solo la scadenza complessiva di quel test per coprirne la sequenza di task. Le attese dei provider dell'editor mantengono le rispettive scadenze più brevi. I comandi GUI espliciti possono compilare a freddo l'intero framework, quindi un task riuscito può richiedere oltre un minuto. I task di produzione rimangono asincroni e possono essere arrestati tramite VS Code; un'uscita diversa da zero, un output mancante o il superamento del budget di test fa comunque fallire l'accettazione.

I casi unitari coprono ripristino strutturale, offset UTF-16, confini CSS, metadati nativi, ambiguità/cicli, ordine CLI e scope TextMate. I casi Extension Host coprono attivazione delle dipendenze, linguaggi, completamenti, hover, link, evidenziazioni, diagnostica e servizi nativi inattivi. Imposta `VEROSCRIPT_TEST_RUNTIME` sul Runtime corrispondente abilitato alla GUI, quindi `VEROSCRIPT_GUI_TEST_NATIVE=1` per richiedere l'accettazione reale di verifica/compilazione; aggiungi `VEROSCRIPT_GUI_TEST_PREVIEW=1` solo in un ambiente desktop con provider nativi compatibili per richiedere un'anteprima markup di due frame. Verifica Windows, Linux e macOS separatamente, inclusi percorsi con spazi/non-ASCII, workspace senza cartelle e multi-root, extension host remoti e una finestra di anteprima reale. Il salto di test opzionali non costituisce accettazione nativa.

`VEROSCRIPT_TEST_DIRECTORY` seleziona opzionalmente una directory padre assoluta per workspace e profili di test isolati, come nell'estensione di base. Per l'accettazione nativa dell'ambiente di pacchetti, posizionala all'interno del progetto selezionato da `VEROSCRIPT_GUI_TEST_ENVIRONMENT_PATH` in modo che i sorgenti GUI generati appartengano a tale ambiente. Un workspace temporaneo non correlato può essere rifiutato dai controlli nativi di proprietà dei sorgenti; non allargare l'accesso del compilatore per aggirare questa discrepanza della fixture.

Registra lo snapshot sorgente/rilascio del Runtime testato per ogni esecuzione di accettazione nativa; i report precedenti non costituiscono evidenza per nuovo codice nativo. I timeout della CLI nativa fanno fallire l'accettazione. Non eseguire automaticamente l'anteprima durante le modifiche.

## Metadati dell'editor

Salva quanto segue come `demo.veroscript-gui.json` ed elencalo in `veroscriptGui.schemaFiles`. Fornisce esclusivamente suggerimenti dell'editor. L'host/compilatore deve registrare indipendentemente il tipo effettivo e i processori. Gli schemi successivi sostituiscono i tipi con lo stesso nome canonico; devono fornire i metadati propri completi di quel tipo. Le basi sono nomi canonici. `routedEvents` aggiunge opzionalmente suggerimenti di eventi comuni.

```json
{
	"schemaVersion": 1,
	"types": [{
		"name": "Demo::Card",
		"mark": "card",
		"bases": ["VS::Gui::Widget"],
		"properties": [{ "name": "Title", "mark": "title", "type": "string", "bindable": true }],
		"events": [{ "name": "Selected", "mark": "selected", "type": "std::multicast_delegate<void()>" }]
	}]
}
```

I metadati inclusi seguono gli import locali esportati dall'ingresso nativo `VeroScriptGui.vs`; tutti gli input sono elencati in `builtin.json`. I widget annotati privi di alias `Mark` vengono conservati affinché l'ereditarietà dei controlli composti resti completa. `npm run schema:update` aggiorna lo snapshot; verifica i letterali nativi e i flag di stile/bindabilità. Le build normali richiedono uno snapshot corrispondente e rifiutano tipi duplicati o basi mancanti. I test di regressione unitari ed Extension Host coprono tag composti, proprietà/eventi ereditati, valori di posizionamento, suggerimenti CSS e colori di selezione. La validazione dei metadati non valida l'esecuzione nativa. Gli antenati qualificati `VS::Gui::Internal` vengono conservati per i suggerimenti ereditati dell'editor dopo il refactoring dei namespace nativi.

L'estrazione dei metadati accetta spazi bianchi del linguaggio tra `@` e i nomi delle annotazioni, inclusi `@GuiWidget` e `@ GuiWidget`, con gli stessi risultati per proprietà/eventi ed ereditarietà. Dopo modifiche alla formattazione dei sorgenti, riesegui `npm run schema:check`. Usa `npm run schema:update` quando cambiano i metadati estratti; `builtin.json` registra percorsi sorgente e metadati, non hash del contenuto sorgente.

## Distribuzione

Mantieni i messaggi e le traduzioni del manifesto dell'estensione GUI usando la [guida condivisa alla localizzazione](../../../../../../../../Resources/Docs/Developer/it-IT/editors.md#vscode-localization). Preserva gli ID dei messaggi e gli argomenti di formato esistenti.

Impacchetta una staging funzionale contenente bundle, manifesti, risorse localizzate, grammatiche, schemi, icone e note MIT; nessun binario nativo, strumento di build, test o documentazione per sviluppatori. Il JavaScript di runtime GUI non ha attualmente dipendenze di terze parti; aggiungerne una richiede l'aggiornamento delle note legali. La LICENSE del progetto deve coincidere con il repository. Mantieni allineate tutte le localizzazioni registrate di UI e documentazione. L'impacchettamento VSIX autonomo GUI rimane disponibile; il packager IDE aggregato registra GuiVSCode indipendentemente, compila la sua dipendenza di base ed esegue l'accettazione impacchettata con entrambi i file VSIX locali.

La revisione di regressione statica copre confini EOF/intestazione, intervalli di valori numerici, assegnazioni con spazi, soppressione di virgolette di chiusura duplicate, commenti XML nei corpi incorporati e outline vuoti. Gli URL CSS nativi vengono consumati una sola volta durante il parsing dello stile memorizzato nella cache, inclusi nomi in maiuscolo ed escape; le richieste di link riutilizzano tali intervalli anziché scansionare nuovamente ogni porzione opaca. La preparazione di un task configurato può interrogare la versione della CLI; modifica e scoperta automatica dei task non avviano comandi GUI. L'accettazione nativa recupera i task configurati tramite il provider registrato di VS Code affinché i test impacchettati esercitino l'estensione installata. Imposta la variabile opzionale `VEROSCRIPT_GUI_TEST_ENVIRONMENT_PATH` su un ambiente di pacchetti preparato assoluto quando i provider lo richiedono. La copertura di regressione include anche il completamento di attributi per tag personalizzati con nomi corrispondenti a membri del prototipo JavaScript. Il profilo di test isolato disabilita i suggerimenti basati su parole affinché non possano mascherare i risultati del plugin e utilizza un comando supportato di chiusura dell'editor. L'accettazione nativa richiede un Runtime corrispondente e il superamento di verifica, compilazione e anteprima.

Consulta [Manutenzione dell'integrazione editor](../../../../../../../../Resources/Docs/Developer/it-IT/editors.md#acceptance-evidence).

Usa il publisher dichiarato in `package.json`; la dipendenza GUI deve corrispondere all'identità dell'estensione di base. Distribuisci il README radice come pagina Details dell'estensione, senza link a file del repository esclusi. Solo `extension/readme.md` è esente dal filtro della documentazione del pacchetto funzionale. La pubblicazione sul Marketplace richiede l'accesso a quel publisher registrato e il completamento dei gate di accettazione; una modifica al manifesto non registra il publisher.

[it-IT](../../User/it-IT/index.md) · [Documentazione](../../README.md)
