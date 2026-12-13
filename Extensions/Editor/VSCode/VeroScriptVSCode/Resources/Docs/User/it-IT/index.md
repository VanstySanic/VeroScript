# VeroScript per VS Code

In una finestra desktop locale attendibile di VS Code 1.148.0 senza alcuna cartella o terminale aperto, **Run File** e **Check File** ti chiedono di aprire la cartella dello script se la directory di lavoro del task differisce dalla tua directory home. Scegli **Open Script Folder**, riapri lo script nella nuova finestra, quindi riprova il comando. Con un terminale già aperto, VS Code decide se può riutilizzarlo. Se VS Code continua a rifiutare l'avvio di un nuovo terminale, apri la cartella dello script e riprova. Il collegamento a un dominio non utilizza un terminale.

## Avvio rapido

Installa il file VSIX locale in VS Code desktop 1.106.0+. Estrai un Runtime corrispondente per l'extension host, esegui **VeroScript: Select Runtime** e seleziona la radice contenente tutti e tre i programmi, stdlib e localization.

Quando il percorso del Runtime non è impostato, l'estensione usa la prima installazione completa su PATH che segnala la versione dell'estensione. Run, Check, LSP, Debug e l'estensione complementare GUI condividono questa selezione. Un Runtime non disponibile o incompatibile viene segnalato con il suo percorso e la versione rilevata quando disponibile. Usa **Select Runtime** per scegliere un'installazione corrispondente; l'impostazione esistente resta attiva finché la selezione non riesce.

Salva un file `.vs`, quindi usa **Run File**, **Check File** o **Debug File**. La colorazione di base e gli snippet funzionano senza Runtime. Le sessioni WSL/SSH/container richiedono un Runtime all'interno di quell'host.

## Impostazioni del progetto

Un workspace attendibile può selezionare un language server stdio fornito dall'host con `veroscript.lsp.executablePath`. Il percorso dell'eseguibile usa le regole condivise sui percorsi indicate di seguito. `veroscript.lsp.arguments` passa ogni elemento dell'array come singolo argomento letterale, inclusi spazi o una stringa vuota. Questa modalità preserva i valori predefiniti di compilazione dell'host per le impostazioni lasciate non configurate. Un percorso eseguibile vuoto seleziona il language server del Runtime. Le modifiche all'eseguibile o ai suoi argomenti riavviano il language server. Il server personalizzato eredita l'ambiente dell'extension host e dispone di dieci secondi per inizializzarsi. Quando si usa il server del Runtime, l'estensione invia valori di timeout solo per le impostazioni configurate esplicitamente. Un server personalizzato riceve un budget predefinito di 2000 ms per richiesta e 5000 ms per analisi, salvo sovrascrittura.

Accettare un completamento di namespace apre i suoi membri, inclusi i namespace annidati, salvo che `editor.suggestOnTriggerCharacters` sia disabilitato. VeroScript imposta per impostazione predefinita `editor.wordBasedSuggestions` su off; sovrascrivilo nelle impostazioni `[veroscript]` per abilitare i suggerimenti basati su parole testuali. I template integrati corrispondono ai prefissi digitati e utilizzano controlli lessicali conservativi: import e punti di ingresso a livello di file, dichiarazioni negli ambiti di dichiarazione supportati e cicli ai confini di istruzione. I template sono soppressi in commenti, stringhe ed espressioni non completate; gli snippet utente restano gestiti da VS Code. I campi nativi di filtro e ordinamento vengono preservati, con VS Code che verifica anche il prefisso digitato.

Le firme in hover utilizzano blocchi di codice VeroScript e separano overload, descrizioni e posizioni di definizione. I dettagli di completamento risolti evitano firme duplicate e conservano documentazione, link ed esempi. I colori seguono il tema di VS Code; i parametri attivi nel signature help restano controllati dal server nativo.

Configura `veroscript.importPaths`, `implicitImportPaths`, `defines`, `predefinedMacros` e `bindingCatalogPaths` nelle impostazioni di VS Code. I percorsi relativi usano la radice del workspace proprietario o la directory del sorgente. Le impostazioni condivise accettano `workspaceFolder` e variabili di ambiente; il campo `program` dei task accetta anche il file corrente. Contesti di variabili mancanti segnalano errori.

Ogni radice, incluse le radici annidate, possiede un language server separato. I file esterni hanno contesti autonomi. Usa **Show Output** per gli errori e **Restart Language Server** dopo aver sostituito i binari del Runtime.

I file non salvati nelle directory import/stdlib configurate e gli import impliciti espliciti si sincronizzano verso i server referenti, con provider dell'editor e diagnostica di proprietà del contesto originale. Il Runtime aggiorna la diagnostica per il file modificato; un altro file referente aggiorna la propria diagnostica quando viene rianalizzato, ad esempio dopo averlo modificato o salvato.

## Esecuzione e debug

I comandi Run/Check propongono di salvare i sorgenti aperti partecipanti prima dell'avvio. I task diretti rispettano `task.saveBeforeRun`. I task usano l'esecuzione di processi nativi e restituiscono i codici di uscita effettivi. Array e `env` del task sostituiscono i valori ereditati.

F5 avvia il DAP della VM nativa; usa `stopOnEntry`, `args` e `input` secondo necessità. La Debug Console valuta le espressioni. Usa Run File per l'esecuzione senza debug. Lo stdin iniziale viene fornito tramite `input`; lo stdin interattivo è disponibile tramite i normali task di esecuzione.

Il collegamento in modalità programma usa `program`, `host` e `port` per un host DAP TCP esistente. Non richiede un Runtime locale né inietta impostazioni di avvio, cwd o env. Carica un programma nell'host anziché collegarsi a una VM/PID in esecuzione. I percorsi devono essere validi su entrambi i lati. Breakpoint su funzione/eccezione/log/hit-count, esecuzione inversa, inlay hints e CodeLens non sono supportati.

Usa **VeroScript: Attach to Host** dalla Command Palette o dal menu Explorer di un file `.vs`. Utilizza lo script salvato selezionato/attivo oppure offre un selettore di file, quindi chiede un indirizzo e una porta (predefinito `127.0.0.1:4711`). Annullare uno qualsiasi degli input non avvia alcuna sessione. Controlla eventuali sorgenti partecipanti non salvati e si ferma all'ingresso. Inserisci gli indirizzi IPv6 senza parentesi quadre. Anche la generazione della configurazione F5 e il completamento di `launch.json` offrono un modello di attach; salva una configurazione per file di ingresso fissi, argomenti o opzioni di compilazione esplicite.

Connettiti a un endpoint DAP TCP compatibile fornito dall'applicazione host. Usa i relativi `bindingCatalogPaths`, import, macro e versione della libreria standard corrispondenti per la modifica. I metadati dei simboli non rendono eseguibili le API dell'host in un Runtime locale. Imposta override di compilazione espliciti in `launch.json` quando richiesto e salva autonomamente le dipendenze al di fuori dei percorsi sorgente/import configurati. Gli indirizzi si risolvono sull'extension host, incluse le sessioni remote. Usa il debugger nativo per il codice nativo; questo plugin esegue il debug degli script.

### Debug di un programma host preparato

Scegli **VeroScript: Launch Prepared Program** o **VeroScript: Attach to Prepared Program** quando aggiungi una configurazione a `launch.json`. Usa `host`, `port`, `ownerId` e `programId` dell'endpoint DAP preparato. Copia esattamente entrambi gli ID. Usa `request: "launch"` con `launchMode: "prepared"` per avviare l'ingresso preparato, oppure `request: "attach"` con `attachMode: "program"` per eseguire il debug del programma selezionato.

L'endpoint deve annunciare la capacità selezionata. Fornisce programma, ingresso, argomenti, percorsi e impostazioni di esecuzione. Queste configurazioni non richiedono un Runtime locale né un file di ingresso. La disconnessione rilascia il debugger e lascia il programma host sotto il controllo dell'host.

### Collegamento a un dominio live

Usa **VeroScript: Attach to Domain** o il modello di dominio di `launch.json`. Imposta `request` su `attach` e `attachMode` su `domain`, con `host`/`port` e un `domainId` atteso opzionale. Un `domainId` vuoto o omesso utilizza il dominio dell'endpoint. Non è richiesto alcun file aperto o Runtime locale. Questa modalità non salva, carica o riavvia script e rifiuta `program`, override di compilazione/esecuzione e `debugServer`. Le chiamate dell'host possono terminare e ricominciare all'interno della stessa connessione. Quando l'host termina la sessione di debug, il plugin completa la disconnessione senza richiedere l'annullamento dello script.

L'endpoint host deve supportare il collegamento a un dominio live; altrimenti la connessione fallisce senza caricare un programma. La scadenza iniziale di connessione e inizializzazione è di 10 secondi. Verifica l'identità di host/dominio e le revisioni di sorgenti/binding nell'output. Le revisioni sono opache: confronta manualmente i tuoi sorgenti e metadati API, poiché il confronto automatico e la sincronizzazione LSP non sono disponibili. La disconnessione lascia esecuzione e annullamento sotto il controllo dell'host. La perdita di connessione termina la sessione di debug senza riconnessione automatica. Il collegamento a un dominio non può rilevare una VM che sta già eseguendo codice JIT.

Pausa, stepping, valutazione di espressioni, breakpoint condizionali e modifica delle variabili dipendono dalle funzionalità supportate dall'host. Le richieste non supportate segnalano un errore. I breakpoint ordinari restano disponibili. Stop/disconnect termina la connessione di debug; chiedi all'applicazione host di annullare l'esecuzione dello script quando necessario.

## Modulo JIT opzionale

Runtime e backend JIT sono distribuiti separatamente. `veroscript.run.jitBackendPath` fissa opzionalmente un file o una directory di libreria compatibile per le esecuzioni normali. Lasciarlo vuoto omette l'override CLI del percorso ed eredita la selezione dell'ambiente dei moduli: una scelta backend non impostata usa `auto` per impostazione predefinita. Se JIT è disabilitato o non esiste alcun candidato automatico utilizzabile, `mixed` usa VM e `jit` forzato fallisce prima dell'esecuzione. Un `jitBackendPath` del task sovrascrive l'impostazione; un valore vuoto la azzera. I percorsi relativi dei moduli usano la directory del workspace/sorgente proprietario, indipendentemente da cwd, e supportano le variabili dei percorsi di esecuzione. Check, LSP e debug locale della VM non caricano questo modulo; launch/attach rifiutano `jitBackendPath`. Un dominio live usa la selezione del backend del proprio host. Si applicano la scoperta nativa delle directory e i controlli ABI; `jitCapability` in LSP/DAP descrive il contratto di servizio del Core, non un backend installato.

## Tipi di memoria e ispezione di debug

Con un Runtime compatibile, gli strumenti nativi forniscono completamento, hover e signature help per i tipi `std::memory` e le chiamate generiche. La vista Variables espande i figli di ispezione per buffer e viste. Questi figli sono in sola lettura e i loro riferimenti scadono dopo la ripresa o lo stepping. I metadati di memoria dell'host vengono inoltrati invariati; richieste arbitrarie di lettura/scrittura della memoria e un editor di memoria dedicato non sono supportati.

## Strumenti del linguaggio correnti e sorgenti di modulo

Le stringhe raw `r"..."` possono estendersi su più righe; i backslash sono letterali e la prima virgoletta successiva chiude la stringa. La colorazione e il filtro dei template seguono queste regole senza Runtime. Le modifiche alle librerie `.vslib`, incluse le estensioni in maiuscolo, vengono inoltrate al language server.

Quando il server annuncia un ambiente dei moduli e il relativo metodo sorgente, la navigazione apre documenti `veroscript-module:` come snapshot sorgente in sola lettura. Percorsi nativi identici in workspace diversi rimangono separati. Se il server si riavvia o il suo snapshot di compilazione cambia, naviga nuovamente dal file sorgente proprietario; le vecchie viste mantengono il testo precedente. Queste viste forniscono visualizzazione del sorgente e colorazione sintattica; non abilitano la modifica né aggiungono query linguistiche all'interno dello snapshot.

Il language server del Runtime corrispondente scopre l'ambiente dei pacchetti installati per ciascuno script. Apri la cartella contenente `veroscript-project.json` e installa e abilita i pacchetti dichiarati dal progetto. Per analizzare rispetto a un ambiente selezionato esplicitamente, imposta `veroscript.lsp.environmentPath` sulla sua directory. Le modifiche ai pacchetti aggiornano l'analisi e il language server segnala gli errori dei pacchetti in **VeroScript: Show Output**. L'analisi legge l'ambiente installato e non installa mai pacchetti. I processori nativi specifici dell'app e le capacità dell'host DAP dipendono ancora dall'host. `bindingCatalogPaths` fornisce metadati di dichiarazione aggiuntivi.

I nomi delle annotazioni seguono la definizione dell'host o la policy `caseSensitive` del catalogo; solo la corrispondenza dei nomi ASCII può ignorare maiuscole e minuscole. Il plugin preserva i nomi canonici e le etichette dei parametri delle firme native, mentre i nomi degli argomenti rimangono sensibili a maiuscole e minuscole. L'aggiornamento di un file `bindingCatalogPaths` esistente ricarica i suoi metadati senza riavviare il server. Organize Imports applica le modifiche precise del server e preserva commenti, stringhe raw, rami inattivi e terminazioni di riga esistenti.

## Disposizione delle parentesi graffe e hover dei tipi

All'interno di una dichiarazione vuota o di un blocco di controllo, Invio sposta una parentesi graffa di apertura inline su una riga dedicata e indenta il cursore. Questo funziona anche durante la digitazione di `void a{}`. Parentesi graffe già su riga separata, commenti, stringhe e inizializzatori ambigui utilizzano il normale Invio. Indentazione di VS Code, EOL, undo e cursori multipli corrispondenti vengono preservati; contesti di cursori misti utilizzano il normale Invio. Suggerimenti, snippet e suggerimenti inline mantengono i propri binding di Invio. Disabilita `veroscript.bracesOnNewLine` per mantenere il normale Invio ovunque. Questo comportamento di modifica locale non richiede Runtime e non altera la policy di formattazione del documento. L'hover dei tipi integrati combina la categoria localizzata e il nome del tipo in un unico titolo, preservando la descrizione.

L'opzione è attiva per impostazione predefinita e può essere modificata nelle impostazioni Utente o Workspace. Le intestazioni continuate e le righe di inizializzazione dei costruttori utilizzano il normale Invio per preservare l'indentazione della dichiarazione.

I file VeroScript forniscono un'icona V compatta per temi chiari e scuri nelle schede e in Explorer. Il tema delle icone dei file selezionato controlla la sua visibilità e può fornire la propria icona; l'estensione non modifica il tuo tema.

I tipi integrati primitivi e contenitore (come int e array) utilizzano la stessa intestazione di tipo compatta. La documentazione di completamento visualizza descrizioni e metadati integrati come prosa; le dichiarazioni effettive mantengono blocchi di codice VeroScript. Alias sorgente, overload, link ed esempi vengono preservati.

I template integrati restano nascosti lungo le direttive del preprocessore e i commenti di riga continuati con backslash, per poi riprendere al termine. I commenti di riga continuati mantengono anche la colorazione dei commenti e il normale comportamento di Invio.

Con strumenti linguistici compatibili, il completamento nel corpo di una classe o struct propone le implementazioni idonee dei metodi virtuali ereditati e dei membri di interfaccia. In un punto di inserimento vuoto, `refactor.rewrite` offre l'azione di implementazione corrispondente. L'estensione preserva firme native, sostituzioni generiche, intervalli di inserimento e corpi snippet modificabili; il server filtra membri già implementati, final e inaccessibili.

La navigazione delle riesportazioni preserva anche i target delle dipendenze transitive e apre il sorgente del modulo in sola lettura fornito dal server proprietario.

## Valori e modifica delle variabili

Con un Runtime o un host compatibile, VS Code utilizza `presentationHint.attributes` DAP di ciascuna variabile per mostrare valori in sola lettura, inclusi figli di ispezione immutabili di `variant`, payload annidati e risultati di watch. L'estensione preserva questi hint indipendentemente dalla capacità di modifica delle variabili della sessione. Il debugger nativo applica le scritture; un hint omesso non viene inferito dall'estensione.

I tipi numerici esatti come `std::bigint`, `std::rational` e `std::numeric::rounding_mode` mantengono i loro nomi nativi nei risultati del servizio linguistico. I valori del debugger restano stringhe di visualizzazione native, senza conversione a numeri JavaScript. Usa un Runtime corrispondente e la sua libreria standard per le API disponibili.

## Estensione complementare GUI

Installa l'[estensione VeroScript GUI](../../../../../VeroScriptGuiVSCode/Resources/Docs/User/it-IT/index.md) opzionale insieme a questa estensione per la modifica di `.vswml`/`.vswcss` e i task nativi espliciti di verifica/compilazione/anteprima. Dipende dall'API strumenti 1 di questa estensione. Installa insieme build locali corrispondenti. Runtime/provider abilitati alla GUI sono separati; questa estensione continua a gestire `.vs`, LSP e DAP.

Mantieni completa la directory estratta del Runtime, incluso il modulo interprete `Vm/` distribuito e le sue dipendenze. CLI, LSP e DAP usano l'assemblaggio VM predefinito del Runtime; selezionare `run.backend: "vm"` sceglie una policy di esecuzione. Sposta o aggiorna insieme i file corrispondenti del Runtime, quindi riavvia il language server.

I comandi Run, Check e Debug rilevano e propongono di salvare gli script di ingresso modificati dopo l'espansione delle variabili di percorso, indipendentemente dal `languageId` corrente dell'editor (`TOOL-05`).

<!-- docs-navigation -->

---

[Documentazione utente](../../../../../../../../Resources/Docs/User/it-IT/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
