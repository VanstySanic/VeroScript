# VeroScript — JetBrains

## Installazione

Installa lo ZIP del plugin tramite Settings → Plugins → Install Plugin from Disk. Usa lo stesso ZIP per IntelliJ IDEA o Rider dalla versione 2026.1.2 fino al ramo 2026.2. L'IDE deve fornire il supporto LSP di IntelliJ Platform. Per modifica, Run, Check e debug locale, estrai un Runtime corrispondente e selezionane la radice in Settings → Languages & Frameworks → VeroScript. La radice contiene `veroscript`, `veroscript-lsp`, `veroscript-dap`, `stdlib/` e `localization/`. Il Runtime personale del progetto sovrascrive il valore predefinito dell'applicazione; quando entrambi sono vuoti, il rilevamento usa `PATH`. La colorazione di base funziona senza Runtime. Riavvia il language server dopo averne sostituito i binari.

Il rilevamento automatico salta installazioni precedenti o incomplete su `PATH` e utilizza il primo Runtime completo con la versione richiesta. Un Runtime selezionato esplicitamente rimane configurato. Se la sua versione è incompatibile, apri le impostazioni di VeroScript per scegliere un'installazione corrispondente.

Conserva l'intero Runtime estratto, inclusa `Vm/` e le sue librerie native,
quando lo aggiorni o lo sposti. Gli strumenti forniscono la VM predefinita senza impostazioni IDE aggiuntive.

## Impostazioni

Le opzioni semantiche del progetto accettano un oggetto JSON validato. I campi supportati sono `importPaths`, `implicitImportPaths`, `stdlibPath` o `stdlibSearchPaths`, `bindingCatalogPaths`, `defines`, `predefinedMacros`, `allowCircularImports`, `allowProjectWideAccess`, `lspTraceAnalysis`, `lspRequestTimeoutMs`, `lspAnalysisTimeoutMs`, `maxCompletionItems`, `maxWorkspaceSymbolResults`, `maxReferenceResults`, `maxWorkspaceFiles` e `maxWorkspaceFileBytes`. I cataloghi di binding descrivono i simboli; l'host deve registrare i callback eseguibili. La semantica condivisa è memorizzata in `.idea/veroscript.xml`; i percorsi del Runtime sono personali. La lingua degli strumenti utilizza un tag BCP 47; un valore vuoto segue la lingua dell'IDE. Le risorse dell'interfaccia coprono tutte le lingue della documentazione.

## Modifica

Quando un commento `//` termina con un backslash immediatamente prima di LF o CRLF, la riga fisica successiva rimane un commento. L'evidenziazione locale e Invio in blocco vuoto seguono la stessa regola, incluso VS inline nel markup GUI. Spazi o tabulazioni dopo il backslash impediscono la continuazione.

L'hover separa la categoria del simbolo dal suo nome; i tipi integrati primitivi e contenitore hanno un'unica intestazione di categoria. Gli alias di tipo definiti nel sorgente mantengono la propria categoria e dichiarazione. Firme, overload, documentazione, esempi e posizioni di definizione continuano a provenire dal Runtime e conservano il loro contenuto.

**Sposta le parentesi graffe di apertura dei blocchi vuoti su una nuova riga con Invio** (**Move opening braces of empty blocks to a new line on Enter**) è abilitato per impostazione predefinita nelle impostazioni di VeroScript. Con il cursore all'interno di una dichiarazione vuota o di un blocco di controllo sulla stessa riga, Invio sposta la parentesi graffa di apertura su una riga dedicata e posiziona il cursore su una riga indentata all'interno. Commenti, stringhe, selezioni, più cursori e intestazioni ambigue o continuate utilizzano il normale Invio. Questa impostazione non riavvia LSP; la formattazione completa/parziale continua a usare lo stile del server.

La diagnostica rimane risultato del Runtime. `void t(){}` è una funzione completa valida; `void t` è incompleta e richiede `()`. La diagnostica durante la modifica viene mantenuta e si azzera quando il server accetta il sorgente completato.

Apri il progetto nell'IDE e seleziona il Runtime corrispondente. Il suo language server scopre i pacchetti di progetto installati, incluse le dipendenze GUI. La navigazione verso un sorgente di pacchetto virtuale apre uno snapshot in sola lettura. Se il pacchetto cambia o il language server si riavvia, naviga di nuovo dal sorgente del progetto.

## Percorsi

I percorsi del progetto usano la radice del progetto. La directory di lavoro usa tale radice; i percorsi di programma, input e override di esecuzione, incluso JIT, usano la directory di lavoro risolta. I percorsi ereditati del progetto mantengono la base originale. `$PROJECT_DIR$` identifica sempre la radice del progetto. Le opzioni di esecuzione omesse ereditano le impostazioni del progetto; elenchi espliciti, inclusi elenchi vuoti, le sostituiscono per l'avvio. Gli override di esecuzione non modificano le impostazioni LSP.

## Run e Check

Fai clic destro su un file `.vs` salvato o crea una configurazione di esecuzione VeroScript. Qualsiasi sorgente può essere un punto di ingresso, incluse istruzioni di primo livello senza `main`. La modalità `run` esegue; `check` compila senza argomenti di programma; `attach` si connette tramite Debug. Gli argomenti usano la normale gestione delle virgolette dell'IDE (`""` è un argomento vuoto); l'ambiente è un oggetto JSON di stringhe. L'input normale viene inviato come flusso di byte; l'input di debug è testo UTF-8 preparato. Le operazioni locali salvano prima i documenti. Current File usa l'impostazione propria della barra degli strumenti di Rider; abilita `run.current.file.item.in.run.configurations.combobox` nel Registry se nascosta.

Le azioni contestuali accettano file locali salvati e selezionano Run/Check indipendentemente da un
modello di attach. Check azzera argomenti dello script, input e percorsi JIT ereditati; restano
invariate le opzioni compatibili di directory di lavoro, ambiente e compilatore.

Con l'ereditarietà dell'ambiente padre disabilitata su Linux o macOS, imposta una variabile assoluta `XDG_CACHE_HOME` o `HOME` nell'ambiente della configurazione se il Runtime richiede una directory cache per i pacchetti.

## Debug locale e JIT

Il normale Run offre `vm`, `mixed` e `jit`. Il campo file/directory JIT fissa opzionalmente un modulo compatibile. Lasciarlo vuoto omette l'override CLI del percorso ed eredita la selezione dell'ambiente dei moduli: una scelta backend non impostata usa `auto` per impostazione predefinita. Se JIT è disabilitato o non esiste alcun candidato automatico utilizzabile, `mixed` usa VM e `jit` forzato fallisce prima dell'esecuzione. Check e Debug locale non usano alcun modulo JIT; attach richiede un percorso modulo vuoto. Debug usa sempre VM. La pausa all'ingresso è `inherit`/`true`/`false`; profondità 0 mantiene i valori predefiniti. Il budget di avvio è 1–3600 secondi, predefinito 30. Debug supporta breakpoint di riga e condizionali, pausa, stepping, stack/scope, variabili paginate, valutazione e assegnazione. I frame scadono alla ripresa. L'hover automatico valuta solo percorsi di nome; usa la valutazione esplicita per altre espressioni. Le modifiche ai breakpoint in modalità programma durante l'esecuzione attendono la pausa successiva.

Le variabili vengono visualizzate in blocchi di al massimo 100 figli. L'espansione funziona anche con host che forniscono elenchi completi senza conteggi dei figli. Continuare l'esecuzione invalida le pagine in sospeso.

Le variabili contrassegnate come in sola lettura dal debugger non offrono la modifica. La modifica di altre variabili dipende comunque dalle capacità dell'host e dal contesto di debug.

## Collegamento a un programma (Program attachment)

Il collegamento a un programma connette a un host DAP TCP, non a un PID arbitrario o a una VM in esecuzione. Avvia un host con `veroscript --debug --dap-port=4711 script.vs`; seleziona attach/program, indirizzo e porta. Un programma vuoto eredita il punto di ingresso dell'host. Lascia vuoti directory di lavoro, input e ambiente; l'host sceglie backend e profondità. Vengono inviati solo gli override semantici espliciti. Argomenti non vuoti sovrascrivono; l'opzione di override vuoto azzera gli argomenti dell'host. Alcuni elenchi semantici vuoti ereditano i valori predefiniti dell'host e non possono azzerarli.

Il collegamento a programma e dominio rimuove gli spazi bianchi circostanti dell'host e rifiuta spazi bianchi incorporati o caratteri di controllo.

## Collegamento a un dominio (Domain attachment)

Il collegamento a un dominio seleziona attach/domain e un ID dominio atteso opzionale. Non è richiesto alcun Runtime locale né file corrente. Lascia vuoti gli override di avvio: ambiente `{}`, ingresso `inherit`, profondità 0, backend `mixed` ed ereditarietà dell'ambiente padre abilitata. L'endpoint deve annunciare `veroscriptSupportsDomainAttach`; gli endpoint non supportati falliscono senza caricare un programma. Questa connessione copre chiamate host successive. Le capacità dell'host governano pausa, stepping, valutazione, condizioni e assegnazione. Identità e revisioni compaiono nella console; le revisioni sono opache, senza confronto dei sorgenti né sincronizzazione LSP automatica. I percorsi fisici dei sorgenti devono essere accessibili localmente; non è fornita mappatura dei percorsi. I riferimenti sorgente dell'adattatore vengono visualizzati come snapshot in sola lettura. Il budget di connessione TCP è di 5 secondi e quello di inizializzazione di 10 secondi; il collegamento a un dominio usa il budget di avvio. La disconnessione invia `terminateDebuggee=false`; annullamento e proprietà del processo restano all'host. La perdita di connessione termina la sessione senza riconnessione.

## Risoluzione dei problemi

Usa lo stato del servizio linguistico, la console di debug e i log dell'IDE per diagnosticare gli errori. Installa insieme strumenti Runtime corrispondenti. Usa un progetto locale in IntelliJ IDEA o Rider con strumenti Runtime corrispondenti. I controlli di compatibilità del plugin, i test nativi di trasporto Runtime e il debug su host applicativo sono verifiche distinte. Remote Development e l'avvio di WSL da Windows richiedono una validazione separata.

```json
{"importPaths":["src"],"defines":["FEATURE=1"],"bindingCatalogPaths":["bindings/catalog.json"]}
```

[LSP](../../../../../../../../VeroScriptTooling/Resources/Docs/User/it-IT/lsp.md)

[DAP](../../../../../../../../VeroScriptTooling/Resources/Docs/User/it-IT/debugging.md)

## Memoria gestita

Con gli strumenti Runtime correnti corrispondenti, completamento, hover e colorazione semantica di `std::memory` provengono da LSP. In una sessione di debug in pausa, espandi un buffer o una vista in Variables o Watches per ispezionare `[byte_length]`, `[object_id]` del buffer e gli indirizzi disponibili. Le voci di ispezione sono in sola lettura; gli indirizzi sono osservazioni temporanee. Il plugin non fornisce letture o scritture arbitrarie di memoria. I riferimenti alle variabili scadono alla ripresa; espandi nuovamente la pausa corrente.

[std::memory](../../../../../../../../VeroScript/Resources/Docs/User/it-IT/standard-library/memory.md)

## Estensioni di compilazione e sorgenti generati

Gli strumenti correnti supportano macro pubbliche (`#define_export`, `export import`) ed estensioni di compilazione sorgente (`import compiler "extension.vs";`). Usa strumenti CLI/LSP/DAP corrispondenti e gli stessi percorsi di importazione. I metodi generati e i moduli virtuali con un `sourceReference` DAP si aprono come snapshot di debug in sola lettura. Questi snapshot non sono sorgenti del progetto: Run, Check, breakpoint e sincronizzazione LSP sono disabilitati per essi. Un errore di recupero del sorgente viene segnalato senza terminare la sessione in pausa. I registri di elaborazione nativi dell'host e gli ambienti dei moduli restano configurazione dell'host; il plugin non li espone come campi JSON semantici aggiuntivi.

## Debug su host preparato

Seleziona `preparedLaunch` o `preparedProgramAttach` e usa **Debug**. Inserisci indirizzo/porta DAP dell'host e gli esatti `ownerId` e `programId` forniti dall'host. Questi ID opachi vengono preservati, inclusi gli spazi circostanti. Non è richiesto alcun Runtime locale né file sorgente. Mantieni la modalità attach `program`, l'ID dominio vuoto e gli override di esecuzione ai valori predefiniti: programma, argomenti, directory di lavoro, input e percorso JIT vuoti; ambiente/semantica `{}`; ingresso `inherit`, profondità 0, backend `mixed` ed ereditarietà dell'ambiente padre abilitata. L'host sceglie sorgente, ingresso, import, ambiente e impostazioni di esecuzione.

L'endpoint deve annunciare esplicitamente la capacità booleana corrispondente: `veroscriptSupportsPreparedLaunch: true` o `veroscriptSupportsPreparedProgramAttach: true`. Un'altra capacità non autorizza l'operazione. La mancanza di supporto o una mancata corrispondenza di identità fallisce senza ricorrere al caricamento ordinario del programma. Annullamento e disconnessione mantengono l'host e il programma preparato (`terminateDebuggee=false`); la perdita di connessione termina la sessione IDE senza riconnessione. Le capacità operative dell'host e la gestione dei sorgenti seguono il collegamento a un dominio. Le notifiche di attività delle coroutine non spostano il frame selezionato né sostituiscono gli ordinari eventi stopped/continued.

<!-- docs-navigation -->

---

[Documentazione utente](../../../../../../../../Resources/Docs/User/it-IT/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
