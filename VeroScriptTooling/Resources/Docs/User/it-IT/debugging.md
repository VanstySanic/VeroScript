# Debug

Il debugger di VeroScript utilizza il Debug Adapter Protocol (DAP) ed esegue gli script tramite la VM. Le sessioni di debug e hot-reload non utilizzano il percorso di esecuzione JIT.

## Modalità standard input/output

```powershell
veroscript --debug script.vs
```

Questa modalità trasporta i messaggi DAP su standard input e standard output, risultando adatta a un editor o a un altro client di debug che avvia e gestisce il processo.

## Avvio di un progetto locale con l'adapter standalone

<a id="standalone-local-launch"></a>

Eseguire `veroscript-dap` come adapter standard input/output e inviare `launch` con un file locale in `program`. Con il supporto ai pacchetti abilitato, l'adapter individua il progetto dalla directory del file e carica i pacchetti installati prima dell'avvio. Installare le dipendenze del progetto con `veroscript install` prima del debug. Se il progetto dichiara dipendenze e non dispone di un ambiente installato, il lancio segnala `environment-uninstalled`.

I percorsi di lancio relativi usano `cwd`, poi `workspace` e infine la directory di lavoro del processo adapter. L'adapter può ereditare la selezione della VM dell'ambiente installato quando `--vm-backend` è omesso o impostato su `auto`. Il sorgente inline segue il normale percorso di lancio sorgente. TCP e `attach` host usano la rispettiva configurazione host esistente.

## Modalità TCP

```powershell
veroscript --debug --dap-port=4711 script.vs
veroscript --debug --dap-port=4711 --dap-bind=127.0.0.1 script.vs
```

`--dap-port` avvia un servizio DAP TCP su una porta compresa tra `1` e `65535`. `--dap-bind` seleziona l'indirizzo di binding e usa `127.0.0.1` come valore predefinito. Associarsi a un indirizzo non loopback solo quando un client esterno lo richiede realmente.

Anche le sessioni IDE di lancio F6 e attach usano DAP; alla disconnessione di una sessione, il client può scegliere se terminare il debuggee con `terminateDebuggee`.

## Ciclo di vita della sessione e input di lancio

Un client deve inviare `initialize` prima di `launch` o `attach`. L'adapter restituisce
le capacità tra cui `supportsTerminateRequest`, insieme ai metadati `name`,
`version`, `platform` e `jitCapability`. L'host di rete emette l'evento
`initialized` dopo la risposta `initialize`.

L'adapter segnala attualmente queste capacità DAP:

| Capacità | Valore |
| --- | --- |
| `supportsConfigurationDoneRequest` | `true` |
| `supportsStepInRequest` | `true` |
| `supportsStepOutRequest` | `true` |
| `supportsStepBackRequest` | `false` |
| `supportsConditionalBreakpoints` | `true` |
| `supportsEvaluateRequest` | `true` |
| `supportsSetVariable` | `true` |
| `supportsTerminateRequest` | `true` (`clientProgram`) |

Per un host ristretto, usare il valore segnalato di `supportsTerminateRequest`. Esso riflette se l'host consente la terminazione del programma sottoposto a debug.

`jitCapability` identifica il contratto del servizio JIT del core (attualmente
`backend-services`), non un backend nativo installato o selezionato.

L'attach di dominio usa `attachMode: "domain"` e `domainId` per connettersi a un
runtime persistente preparato dall'host attraverso chiamate di script successive. I client devono
prima verificare che `initialize.body.veroscriptSupportsDomainAttach` sia esattamente
`true`; altrimenti rifiutare questa modalità senza eseguire fallback al caricamento di un programma.
`configurationDone` attiva la connessione senza caricare né avviare script.
Usare la risposta attach per le capacità specifiche del dominio. La disconnessione predefinita
riprende l'esecuzione in pausa secondo la policy dell'host e lascia vivo l'host.
Non può subentrare a una VM che sta già eseguendo codice JIT. Vedere il
[contratto del dominio](../../../../../Extensions/Language/Cpp/Resources/Docs/User/it-IT/session-debugging.md).

Quando l'endpoint è in modalità `clientProgram`, il flusso seguente si applica a `launch` e ad `attach` in modalità programma
(`attachMode: "program"` o omesso). Entrambi caricano un programma tramite lo stesso loader di debug. `attach`
è la richiesta usata quando un IDE si connette a un host di embedding o TCP che possiede binding
live; non si collega a una VM già in esecuzione. Dopo aver impostato i
breakpoint, inviare `configurationDone` per avviare l'esecuzione.

Gli argomenti supportati da `launch` e `attach` sono:

| Campo | Significato |
| --- | --- |
| `program` | Percorso dello script. Il comando CLI di debug può fornirlo come valore predefinito. |
| `source` | Testo sorgente inline. Quando non vuoto, ha precedenza su `program`. |
| `fileLabel` | Etichetta di visualizzazione e identità sorgente per `source` inline. |
| `workspace` | Directory di base per i percorsi di lancio relativi. |
| `cwd` | Directory di lavoro per lo script e la risoluzione dei percorsi relativi. `workingDirectory` è un alias accettato. Se omesso, viene usato `workspace` quando disponibile. La directory deve esistere. |
| `args` | Array di stringhe passato a `main(string[] args)`. Il percorso dello script non è incluso. |
| `input` | Standard input iniziale dello script. È indipendente dal flusso del protocollo DAP. |
| `env` | Override di ambiente per l'esecuzione di debug. Un oggetto è la forma canonica; `environment` è un alias ed è accettato anche un array di voci `{ "name", "value" }`. |
| `stdlibSearchPaths` | Radici ordinate di ricerca della libreria standard. `stdlibPath` è accettato come alias per singola radice. |
| `importPaths`, `implicitImportPaths` | Percorsi di ricerca per moduli ordinari e impliciti. |
| `defines`, `predefinedMacros` | Definizioni del preprocessore e macro predefinite in stile host. |
| `sourceOverlays` | File sorgente in memoria usati durante la risoluzione dei moduli importati. |
| `bindingCatalogPaths` | File ordinati di catalogo di binding usati come metadati/stub di binding. `LiveBindings` di un host di embedding ha precedenza quando fornito. |
| `allowCircularImports`, `allowProjectWideAccess` | Policy di importazione e visibilità a livello di progetto. |
| `stopOnEntry` | Sospende al punto di ingresso prima che prosegua l'esecuzione normale. |
| `backend`, `maxCallDepth` | Preferenza di backend e limite di profondità di chiamata. L'esecuzione di debug usa comunque il percorso VM. |

I percorsi relativi di `program`, importazione, libreria standard, importazione implicita, overlay e
catalogo di binding sono risolti a partire da `cwd` se impostato, altrimenti da
`workspace`. Quando viene fornito un workspace senza `cwd`, il workspace diventa anche
la directory di lavoro di esecuzione. Gli override di ambiente hanno ambito limitato
all'esecuzione di debug e vengono ripristinati successivamente. Un attach con binding live non può combinare
override di ambiente o un override della directory di lavoro.

La CLI accetta argomenti finali dello script e li inoltra come valori predefiniti per la
richiesta DAP:

```powershell
veroscript --debug hello.vs red blue
veroscript --debug --dap-port=4711 hello.vs red blue
```

Un array `args` DAP esplicito sostituisce tali valori predefiniti. Un lancio viene rifiutato quando
contiene più di 4096 argomenti di script, più di 2048 voci in uno qualsiasi
dei tre array di percorsi di modulo o più di 1024 voci di ambiente. I nomi di ambiente
devono essere non vuoti, non devono contenere `=` e non devono contenere NUL; i valori
non devono contenere NUL.

## Esecuzione asincrona e controlli

Per gli host di rete stdio e TCP, `configurationDone` viene confermato prima che la
VM termini e la VM viene eseguita su un worker di esecuzione. Il lettore di protocollo rimane
disponibile per richieste di controllo e di stato in pausa. Un evento `stopped` segnala uno
tra `entry`, `breakpoint`, `step` o `pause`; `pause` viene generato quando una
pausa cooperativa interrompe una VM in esecuzione.

`continue`, `next`, `stepIn` e `stepOut` sono validi solo dopo `stopped` e
riprendono tale esecuzione. Anche `stackTrace`, `scopes`, `variables`, `evaluate` e
`setVariable` sono validi solo durante una pausa. Impostare i breakpoint prima di
`configurationDone` o durante una pausa; modificarli durante l'esecuzione viene
rifiutato. `pause` è valido solo mentre la VM è in esecuzione e richiede un
arresto cooperativo. `terminate` richiede la cancellazione cooperativa. Un client
deve attendere gli eventi `exited` e `terminated` risultanti invece di
presupporre che la richiesta stessa termini l'esecuzione.

La richiesta `threads` espone un singolo thread logico della VM, con id `1` e nome
`main`. Questa è la vista di esecuzione del debugger; i thread worker di protocollo ed
esecuzione usati da un host di rete non sono esposti come thread dello script.

`disconnect` imposta per impostazione predefinita `terminateDebuggee` su `true` per `launch` e su `false`
per `attach`. In un host TCP multi-sessione, `terminateDebuggee=false` termina la
sessione client corrente lasciando disponibile il listener; `true` arresta il
listener dell'host. La richiesta `terminate` annulla sempre l'esecuzione di debug e chiede
all'host di arrestarsi.

## Host TCP ed embedding

L'host TCP CLI serve una sessione client per impostazione predefinita. Gli host SDK possono usare
`VeroScriptDapTcp::Run` con `FDapTcpRunOptions`: `MaxSessions=0` serve client
fino alla terminazione dell'host, `Port=0` seleziona una porta effimera e la segnala tramite
`OnListening`, e `BindAddress` dovrebbe normalmente rimanere `127.0.0.1`. Un host di embedding
può impostare `FDapStdioRunOptions::LiveBindings` affinché una sessione `attach` esegua
funzioni host registrate anziché stub di catalogo. Il catalogo live deve
sopravvivere all'intera esecuzione DAP. Impostare `bAnnounceListen=false` quando l'host di embedding fornisce il proprio
meccanismo di segnalazione di disponibilità; l'annuncio predefinito del listener scrive sullo
stream di errore dell'host. `VeroScriptDapStdio::Run` restituisce `0` per una sessione pulita, `1` per
un errore di protocollo o I/O e `2` quando il client richiede la terminazione dell'host.
Per `VeroScriptDapTcp::Run`, una terminazione dell'host richiesta dal client è un ritorno
pulito (`0`); errori di ascolto, accettazione e altri errori di sessione non puliti restituiscono
un valore diverso da zero.

## Supporto ai breakpoint

L'adapter supporta i breakpoint di riga nel sorgente tramite `setBreakpoints`.
I breakpoint di eccezione e di funzione non sono supportati. Una richiesta
`setExceptionBreakpoints` vuota riesce solo come operazione di pulizia per
l'handshake standard di lancio del client; filtri di eccezione non vuoti e tutte le richieste
`setFunctionBreakpoints` restituiscono una risposta DAP fallita. I client non
devono mostrare tali classi di breakpoint come attive.

`setBreakpoints` usa righe fisiche del sorgente in base uno. Prima che `launch` o
`attach` abbia caricato il debuggee, un breakpoint restituito ha `verified: false`
ed è in sospeso. Una volta caricato il codice, l'adapter lo associa ed emette un evento standard
`breakpoint` con `reason: "changed"` e lo stesso ID breakpoint DAP.
Dopo il caricamento, un breakpoint viene verificato solo quando il suo percorso si risolve in un unico
sorgente compilato, la riga richiesta è attiva dopo la preelaborazione ed è possibile trovare
una posizione eseguibile. Non esegue mai fallback cercando un file per
nome base. Le associazioni fallite rimangono non verificate e contengono un `message` localizzato.

Per una riga fisica non eseguibile all'interno di una funzione, l'adapter può segnalare
la riga fisica eseguibile successiva in quella funzione come riga associata; i client
devono usare il campo `line` restituito. Un breakpoint sull'inizializzatore di modulo richiede una
riga fisica esatta. Le righe rimosse dalla preelaborazione, le righe fuori intervallo e i sorgenti
assenti o ambigui non vengono associati.

Altri comandi DAP non supportati restituiscono una risposta fallita con un messaggio di errore
localizzato. Impostare un `locale` BCP 47 negli argomenti DAP `initialize` per selezionare la
lingua di visualizzazione. I client devono ramificare sui campi DAP di successo/errore, non sul
testo tradotto del messaggio.

## Output durante un'esecuzione di debug

`std::console::write` e `std::console::error` scrivono senza aggiungere una
nuova riga. `std::console::flush()` rende immediatamente visibile lo standard output
in sospeso. L'adapter DAP inoltra lo standard output svuotato e lo standard error
come eventi `output` separati mentre il programma è ancora in esecuzione; anche il risultato finale
dell'esecuzione mantiene separati i due flussi. Ciò consente a un editor di visualizzare
l'output di avanzamento senza attendere `exited`.

## Vincoli di esecuzione

Il debugger usa il percorso completo di debug della VM per breakpoint, stepping e ispezione delle variabili. Richiedere `--backend=mixed` o `--backend=jit` non commuta l'esecuzione di debug corrente su JIT; le esecuzioni ordinarie possono ripristinare il backend richiesto al termine del debug.

Vedere [Integrazione host](../../../../../Extensions/Language/Cpp/Resources/Docs/User/it-IT/embedding.md) per un'integrazione più granulare del debugger e dei binding host.

## Ispezione della memoria

Durante una pausa, espandere un oggetto o una regione di memoria per ispezionare metadati di sola lettura come `[object_id]` e `[byte_length]`, con gli indirizzi mostrati solo quando consentito. Gli ID identificano oggetti attivi; gli indirizzi sono osservazioni transitorie. I metadati dell'ispettore non possono essere assegnati. `variablesReference` di DAP è un handle di protocollo e le richieste arbitrarie `readMemory` / `writeMemory` restano non supportate.

## Snapshot sorgente nei frame di debug

Quando uno stack frame fornisce un `sourceReference` positivo, il client deve richiederne il testo tramite DAP `source`. Il testo restituito è lo snapshot compilato per codice inline, generato o in memoria, incluso un overlay sorgente il cui file su disco è più vecchio o assente. Visualizzarlo in sola lettura; modificare un file su disco con nome simile non aggiorna il programma in esecuzione. Il testo sorgente catturato rimane leggibile dopo la ripresa, mentre gli handle di stack frame e variabili scadono. Ricaricare o azzerare il programma invalida i vecchi riferimenti sorgente; ottenere nuovamente il frame corrente.

## Ciclo di vita dell'host di debug nativo

Serializzare le operazioni del ciclo di vita sul thread proprietario. Mentre Run è attivo, inclusi i suoi callback, LoadSource/LoadFile e un Run annidato vengono rifiutati senza sostituire il programma attivo; Clear non fa nulla. Chiamare Clear dopo che Run ritorna o effettua unwind. Run acquisisce uno snapshot degli argomenti dello script: le modifiche in un callback si applicano all'esecuzione successiva. Sostituire o azzerare SetStopHandler o il gestore eventi DAP influisce sulle notifiche successive; il chiamabile attivo e le sue catture rimangono in vita fino al suo ritorno. Questo non consente l'accesso concorrente.

<a id="prepared-host-debugging"></a>

## Debug con host preparato

Usare un endpoint host che ha già selezionato il programma. Dopo `initialize`, richiedere che la capacità corrispondente sia esattamente `true`. Inviare `launch` con `launchMode: "prepared"` se `veroscriptSupportsPreparedLaunch` è abilitato. Inviare `attach` con `attachMode: "program"` se `veroscriptSupportsPreparedProgramAttach` è abilitato. In entrambe le richieste, fornire esattamente `ownerId` e `programId` forniti dall'host. L'host fornisce il programma, gli argomenti e le impostazioni di esecuzione. Omettere le opzioni di caricamento ed esecuzione del client come `program`, `source`, `cwd` e `args`.

Impostare i breakpoint e inviare `configurationDone` per attivare il debug. Se le capacità o le identità non corrispondono, segnalare il rifiuto e mantenere la selezione del target dell'host. Inviare `disconnect` con `terminateDebuggee: false` per scollegarsi e lasciare il programma sotto il controllo dell'host.

## `const` a due livelli, slot con ambito PC e identità esatta delle funzioni (`TOOL-02`)

L'ispezione delle variabili DAP utilizza l'identità esatta delle funzioni del Core, i metadati degli slot locali con ambito PC e i descrittori `const` a due livelli. In un frame vengono mostrate solo le variabili locali attive al program counter corrente, i target di handle immutabili e gli slot non riassociabili espongono con precisione gli attributi di sola lettura (`presentationHint.attributes = ["readOnly"]`) e le modifiche a slot o target di sola lettura vengono rifiutate coerentemente dal debugger.

<!-- docs-navigation -->

---

[Documentazione utente](index.md) · [VeroScript](../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../en-US/debugging.md) · [de-DE](../de-DE/debugging.md) · [es-ES](../es-ES/debugging.md) · [fr-FR](../fr-FR/debugging.md) · [it-IT](debugging.md) · [ja-JP](../ja-JP/debugging.md) · [ko-KR](../ko-KR/debugging.md) · [pt-BR](../pt-BR/debugging.md) · [ru-RU](../ru-RU/debugging.md) · [zh-CN](../zh-CN/debugging.md) · [zh-TW](../zh-TW/debugging.md)
