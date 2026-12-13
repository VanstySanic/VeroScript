# Flusso di lavoro Tooling: collegare un editor e un debugger

Questo tutorial collega un progetto al language server e all'adattatore di debug di VeroScript. Verificherai prima la CLI, poi passerai al language server le stesse impostazioni di progetto, eserciterai le funzionalità dell'editor e infine avvierai una sessione DAP.

## Passaggio 1: stabilire una baseline CLI funzionante

Usare CLI e VM della stessa versione del Runtime, insieme al language server corrispondente e a un client che supporti LSP e DAP. Salvare i due file seguenti nella stessa directory scrivibile della lezione. Eseguire i comandi da terminale da quella directory e aprirla come workspace dell'editor.

### hello.vs

```VeroScript
import "lesson-utils.vs";

namespace Lesson
{
	int twice(int value)
	{
		return value * 2;
	}
}

int main(string[] args)
{
	std::chrono::now();
	int value = Lesson::twice(lessonSeed());
	print("value={}, argc={}", value, len(args));
	return 0;
}
```

### lesson-utils.vs

```VeroScript
export int lessonSeed()
{
	return 21;
}
```

```powershell
veroscript --version
veroscript --check hello.vs
veroscript --vm-backend=vs-bytecode --backend=vm hello.vs red blue
```

La verifica riesce senza eseguire lo script. L'esecuzione stampa `value=42, argc=2` ed esce con codice zero.

Se la verifica fallisce, correggere il progetto o l'installazione prima di configurare l'editor. Il language server usa la stessa analisi lato compilatore, quindi un risultato diverso indica solitamente percorsi, macro o cataloghi differenti.

## Passaggio 2: avviare il language server

Configurare l'editor per avviare `veroscript-lsp` della stessa versione tramite standard input e output. L'editor invia `initialize`, attende la risposta e poi invia `initialized`. Usare la radice del progetto come radice del workspace.

Aggiungere i campi seguenti ai `params` della richiesta `initialize` insieme alle capacità del workspace e del client. Avviare il server nella directory della lezione affinché `.` indichi quella directory. Se l'editor lo avvia altrove, usare il percorso assoluto della directory, ad esempio `C:/work/project` su Windows. In un altro progetto, impostare `stdlibPath` solo quando occorre puntare il server a una directory separata della libreria standard.

```json
{
	"locale": "en-US",
	"initializationOptions": {
		"veroscript": {
			"importPaths": [
				"."
			]
		}
	}
}
```

Se il client supporta la registrazione dinamica dei file osservati, il server richiede watcher per `**/*.vs` e `**/*.vslib` dopo `initialized`. Altrimenti configurare tali pattern nel client oppure inviare esplicitamente notifiche `workspace/didChangeWatchedFiles`.

Aprire un documento `.vs` e lasciare che l'editor invii `didOpen`. Il server mantiene in memoria il buffer aperto, così i file importati possono essere analizzati prima di essere salvati. Usare notifiche incrementali `didChange`; le versioni obsolete del documento vengono ignorate.

## Passaggio 3: esercitare l'assistenza dell'editor

Aprire il file `hello.vs` salvato nel passaggio 1.

1. Introdurre temporaneamente un errore di sintassi o di tipo e confermare che la diagnostica venga pubblicata, quindi annullare l'errore.
2. Sostituire `std::chrono::now();` con `std`, posizionare il cursore subito dopo, invocare il completamento e accettare il namespace: viene inserito `std::`. Digitare `ch` e accettare `chrono`: viene inserito `chrono::`, permettendo di ispezionarne i membri. Completare la riga come `std::chrono::now();` affinché l'esempio resti valido. Il completamento dei namespace aggiunge `::` solo quando non ne segue già uno dopo l'intervallo sostituito.
3. Sostituire temporaneamente `Lesson::twice(lessonSeed())` con `Lesson::tw` e richiedere il completamento. Se il client dichiara `textDocument.completion.completionItem.snippetSupport`, verificare il segnaposto del parametro per `twice`. Ripristinare la chiamata originale prima di proseguire.
4. Passare con il puntatore su un segmento di namespace, una funzione o un tipo e ispezionarne il dettaglio risolto.
5. Andare alla definizione di `lessonSeed` dalla sua chiamata in `hello.vs` e verificare che si apra `lesson-utils.vs`. Trovare `Lesson` e `main` nei simboli del documento, poi cercare `Lesson::twice` con `workspace/symbol` e risolvere un risultato con `workspaceSymbol/resolve`.
6. Risolvere un elemento di completamento per ispezionarne la documentazione Markdown quando disponibile. Aprire il collegamento sulla riga `import "lesson-utils.vs";`.
7. Richiedere i token semantici, quindi richiedere un delta dei token semantici usando l'identificatore del risultato precedente.
8. Preparare una rinomina su `Lesson`, rinominarlo in `Practice` e verificare che la dichiarazione e la chiamata qualificata cambino insieme.
9. Formattare il documento, poi formattare un intervallo selezionato e verificare che la modifica copra le sue righe complete. Provare `source.formatDocument`. Per provare `source.organizeImports`, duplicare una volta la riga di import e verificare che l'azione rimuova il duplicato. Salvare entrambi i file prima di eseguire di nuovo `veroscript --check hello.vs`.

I completamenti di generici e chiamabili possono usare snippet LSP dove applicabile. Il server invia snippet solo quando il client dichiara `textDocument.completion.completionItem.snippetSupport`; gli altri inserimenti usano testo semplice. I namespace della libreria standard sono utili come obiettivi di completamento/navigazione ma non sono rinominabili. Le azioni di codice includono la formattazione completa e la rimozione conservativa degli import duplicati esatti; nessuna delle due riscrive sorgente non correlato.

## Passaggio 4: aggiungere metadati host quando il progetto usa binding

Seguire questo passaggio se si lavora su un progetto che usa binding host. I due file della lezione possono procedere direttamente al passaggio 5.

Esportare o ottenere i cataloghi di binding usati dall'host, quindi aggiungerli a `initializationOptions.veroscript.bindingCatalogPaths` nello stesso ordine usato dal progetto. Il server unisce i cataloghi e fornisce funzioni, tipi, membri, annotazioni, template generici e documentazione a completamento, hover, simboli e analisi.

Modificare un catalogo mentre il server è in esecuzione. Alla richiesta successiva viene ricaricato e i documenti aperti vengono rianalizzati. Ricordare che un catalogo descrive solo l'interfaccia host; l'host deve comunque registrare l'implementazione a runtime.

## Passaggio 5: cambiare la lingua della diagnostica

Impostare il tag BCP 47 desiderato in `initialize.locale` prima di aprire i documenti:

```json
{
	"locale": "zh-CN"
}
```

Riavviare il language server con il nuovo `locale`. Introdurre lo stesso errore temporaneo del passaggio 3 e confrontare il codice diagnostico e il messaggio tradotto. Il codice resta invariato e le traduzioni mancanti ripiegano su `en-US`. Correggere l'errore e salvare il file prima del debug.

## Passaggio 6: avviare il debugger

Scegliere un trasporto nel client DAP. Usare standard input e output quando il client avvia l'adattatore con questo comando dalla directory della lezione.

```powershell
veroscript --debug hello.vs
```

Per un client avviato separatamente, avviare l'adattatore TCP dalla directory della lezione, poi connettere il client a `127.0.0.1:4711`.

```powershell
veroscript --debug --dap-port=4711 hello.vs
```

Per preimpostare gli argomenti dello script con il trasporto standard input e output, usare il comando seguente al posto del primo.

```powershell
veroscript --debug hello.vs red blue
```

Nel client, avviare `hello.vs` con la directory della lezione come `cwd`. Impostare un breakpoint sulla riga `print` e usare `["red", "blue"]` come `args` di avvio, oppure omettere `args` se sono stati preimpostati con la CLI. Quando l'esecuzione si ferma al breakpoint, continuare e attendersi `value=42, argc=2` nell'output di debug. La sequenza di richieste e le opzioni sono descritte nel [riferimento al debug](../../../../../VeroScriptTooling/Resources/Docs/User/it-IT/debugging.md).

Per una richiesta DAP `launch` o `attach`, usare `program` o `source` inline, e passare `args` per `main(string[] args)`. Usare `input` per lo standard input dello script, `env` per le sostituzioni d'ambiente, `cwd` per la directory di lavoro e `stdlibSearchPaths` per le radici della libreria standard. L'input dello script è separato dallo stream del protocollo DAP. I percorsi relativi usano `cwd`, oppure `workspace` quando non viene fornita una directory di lavoro.

Debug, intervalli di inizializzazione conservati e pulizia limitata usano il percorso VM affinché breakpoint, esecuzione passo passo e variabili siano stabili. Misurare le prestazioni con una normale esecuzione non in debug.

Gli argomenti `initialize` di DAP accettano un `locale` BCP 47 per diagnostica e messaggi di errore. I client devono diramare sui campi DAP di successo ed errore anziché sul testo tradotto del messaggio.

I breakpoint di riga sorgente usano `setBreakpoints`. I breakpoint su eccezioni e funzioni non sono supportati; le relative richieste falliscono esplicitamente, quindi un client non dovrebbe mostrare tali classi di breakpoint come attive.

Dopo `configurationDone`, un host wire conferma la richiesta ed esegue la VM su un worker di esecuzione. Usare `pause` per richiedere una pausa cooperativa di una VM in esecuzione; l'evento `stopped` risultante ha motivo `pause`. Usare `continue`, `next`, `stepIn` o `stepOut` per riprendere e `terminate` per richiedere l'annullamento. Il protocollo resta reattivo mentre la VM è in esecuzione. `disconnect` termina per impostazione predefinita un debuggee avviato ma non uno collegato; in un host TCP multi-sessione, `terminateDebuggee=false` lascia disponibile il listener.

Durante l'esecuzione, `std::console::write` e `std::console::error` producono output senza ritorno a capo. Chiamare `std::console::flush()` per rendere immediatamente visibile un frammento di avanzamento. L'adattatore inoltra standard output ed error output come eventi di output DAP separati prima della terminazione del processo.

Terminare una sessione LSP con `shutdown` seguito da `exit`; terminare la sessione DAP tramite il client affinché l'adattatore possa rilasciare il processo di debug.

## Esercizi

1. Aggiungere un percorso di importazione e far sì che un modulo si risolva allo stesso modo in CLI e LSP.
2. Inviare una versione `didChange` più vecchia dopo una più recente e confermare che il buffer più recente resti attivo.
3. Aggiungere un catalogo di binding e verificare che una funzione host documentata compaia in completamento e hover.
4. Cambiare `initialize.locale` su un'altra lingua inclusa nel pacchetto e confermare che i codici diagnostici e i risultati dello script non cambino.
5. Inviare `workspace/didChangeWatchedFiles` dopo aver modificato su disco un modulo importato e confermare che la diagnostica dei documenti aperti venga aggiornata.

Per il contratto di protocollo, leggere il [riferimento Language Server](../../../../../VeroScriptTooling/Resources/Docs/User/it-IT/lsp.md).
Per il livello pubblico di query, leggere il [riferimento al modulo Tooling](../../../../../VeroScriptTooling/Resources/Docs/User/it-IT/index.md).

<!-- docs-navigation -->

---

[Tutorial](../index.md)

Lingua: [en-US](../../en-US/toolchain/17-tooling-workflow.md) · [de-DE](../../de-DE/toolchain/17-tooling-workflow.md) · [es-ES](../../es-ES/toolchain/17-tooling-workflow.md) · [fr-FR](../../fr-FR/toolchain/17-tooling-workflow.md) · [it-IT](17-tooling-workflow.md) · [ja-JP](../../ja-JP/toolchain/17-tooling-workflow.md) · [ko-KR](../../ko-KR/toolchain/17-tooling-workflow.md) · [pt-BR](../../pt-BR/toolchain/17-tooling-workflow.md) · [ru-RU](../../ru-RU/toolchain/17-tooling-workflow.md) · [zh-CN](../../zh-CN/toolchain/17-tooling-workflow.md) · [zh-TW](../../zh-TW/toolchain/17-tooling-workflow.md)
