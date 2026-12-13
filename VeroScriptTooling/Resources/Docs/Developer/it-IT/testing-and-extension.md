# Regole di test ed estensione del tooling

Questa pagina registra le regole di compatibilità per estendere il livello di tooling.

## Copertura delle funzionalità e dei protocolli

Ogni funzionalità pubblica richiede un test a livello di risultato. Una funzionalità che attraversa un confine LSP
o DAP richiede anche copertura di serializzazione e trasporto. L'attuale superficie
di test LSP include framing, correlazione JSON-RPC, input malformato,
inizializzazione, notifiche del ciclo di vita, sincronizzazione incrementale, versioni dei documenti,
cancellazione, diagnostici, configurazione, completamento, implementazioni generate di
override e membri di interfaccia, hover,
navigazione, simboli, token semantici, signature help, riferimenti, evidenziazioni,
rinomina, formattazione, simboli del workspace, shutdown, exit ed errori per metodi non supportati.
La copertura del completamento include il ranking di corrispondenza testuale, `sortText` e
la regola conservativa di `preselect`. La copertura dei token semantici include gli intervalli di fallback del lexer,
il ripristino su buffer incompleti, le parole di tipi primitivi come `keyword`
e le parole di tipi contenitore come `type`. I test di completamento coprono anche il raggruppamento
degli overload per nome visibile e la generazione di scheletri di metodo compilabili. I test sui tipi
built-in coprono anche l'hover localizzato,
l'assenza di definizione nel sorgente e il rifiuto della rinomina.

La copertura del completamento qualificato deve inoltre dimostrare che `Label` foglia e
`InsertText` rimangono il contratto di inserimento, che `LabelDescription` viene serializzato come
`labelDetails.description` e che il campo opzionale `$valencePresentation` ha intervalli di visualizzazione
UTF-16 corretti senza alterare filtro o ordinamento.

La copertura dei segmenti di namespace deve verificare separatamente che il completamento in espressioni/istruzioni
aggiunga `::` solo quando l'intervallo di sostituzione non è seguito da alcun separatore
e che i target `using namespace` inseriscano solo il nome foglia.

I test del workspace coprono overlay, analisi dei file importati, percorsi di importazione, definizioni
e macro predefinite, importazioni circolari, accesso a livello di progetto, cataloghi di binding
ordinati, definizioni duplicate nei cataloghi, ricaricamento dei cataloghi e pulizia dei diagnostici obsoleti.
I test di localizzazione verificano la parità delle chiavi di catalogo e dei segnaposto,
il comportamento di fallback, gli identificatori diagnostici stabili, il testo localizzato per i tipi built-in
e la conservazione degli identificatori non traducibili di protocollo e linguaggio. La copertura della localizzazione
verifica anche le descrizioni di completamento generate e i titoli di `refactor.rewrite`, inclusi i relativi segnaposto di firma.

I test devono individuare le directory dei cataloghi disponibili a runtime. Non devono
presupporre un numero fisso di lingue.

## Confine di estensione

Aggiungere prima la semantica del linguaggio nel core. Il tooling deve consumare solo le API pubbliche
di sorgente, AST, diagnostici, metadati di modulo e debugger. Una query del tooling
non deve aggirare questo confine per ispezionare lo stato privato del compilatore o della VM.

Per una nuova funzionalità, aggiornare insieme questi contratti:

1. tipi pubblici di risultato e opzione, inclusi sorgente, intervallo, versione e semantica
   di errore;
2. il servizio diretto e il relativo comportamento nel workspace;
3. serializzazione del protocollo e annuncio delle capacità, solo quando il comportamento
   è sicuro e completo;
4. localizzazione solo per la prosa realmente rivolta all'utente; e
5. test mirati per funzionalità, localizzazione e trasporto.

La superficie di capacità LSP deve corrispondere agli handler effettivi e sicuri. Le operazioni non supportate
non devono essere descritte come disponibili e un handler non deve fabbricare
una modifica o una posizione. Il server attuale annuncia risoluzione del completamento, definizione
del tipo, implementazione, intervalli di selezione, collegamenti di documento, token semantici completi e delta,
oltre a formattazione del documento, di intervallo e alla digitazione. I tipi di code action
annunciati sono `source.formatDocument`, `source.organizeImports` e
`refactor.rewrite`; organize-imports compare quando le importazioni duplicate esatte possono
essere rimosse in sicurezza, mentre le azioni di rewrite generano implementazioni di metodi ereditati o di
interfaccia idonei in una posizione vuota del cursore nel corpo di un tipo. La formattazione di intervallo
espande una selezione a righe fisiche complete e restituisce l'intervallo di sostituzione effettivo.

## Comportamento in caso di errore e ripristino

Documenti malformati, input incompleto, richieste non valide, cancellazione,
definizioni duplicate nei cataloghi, lingue non supportate e stato obsoleto del workspace
sono stati attesi. Il ripristino deve mantenere l'host reattivo senza
fabbricare dichiarazioni, intervalli, diagnostici o modifiche.

Un risultato di funzionalità vuoto è diverso da un errore di protocollo o di trasporto. Un
diagnostico del linguaggio è diverso da un errore di framing o da una richiesta JSON-RPC
non valida. Preservare queste distinzioni attraverso il servizio diretto, l'adapter e
l'host.

Quando la versione di un documento non è più recente della versione tracciata, ignorare la
modifica. Quando un documento torna pulito, pubblicare una lista di diagnostici vuota. Quando
un file importato scompare da un nuovo risultato di analisi, azzerare i suoi diagnostici
precedenti. Questi sono requisiti di correttezza.

## Checklist di revisione

Prima di pubblicare una modifica al tooling, confermare che:

- gli header pubblici e le implementazioni concordino sulle forme di risultati e opzioni;
- tutti gli intervalli di sorgente e le modifiche usino i contratti di coordinate condivisi;
- l'identità del documento, il ciclo di vita degli overlay e i controlli di versione siano preservati;
- i diagnostici dei file importati e la pulizia dei risultati obsoleti siano coperti;
- ogni capacità annunciata disponga di un handler reale e di un test;
- i messaggi localizzati abbiano copertura e segnaposto invariati;
- il ranking del completamento e il campo LSP `sortText` concordino, mentre `preselect` non venga mai forzato
  per corrispondenze a pari merito o deboli;
- il testo hover dei tipi built-in abbia chiavi di catalogo in ogni lingua, mentre il suo identificatore
  di tipo, l'assenza di definizione e il rifiuto della rinomina restino invarianti;
- le legende dei token semantici e gli intervalli di ripristino del lexer siano documentati e testati;
- i token di protocollo, gli identificatori, i percorsi e i frammenti di sorgente rimangano esatti; e
- le corrispondenti pagine utente di Tooling e LSP descrivano il contratto.

## Copertura di debug e DAP

I test di debug devono coprire caricamento da sorgente e file, overlay, breakpoint
condizionali, motivi di arresto all'ingresso e di passo, output rispetto a output di errore e
l'indipendenza dell'esito positivo dal codice di uscita dello script. Devono coprire anche variabili locali,
figli, valutazione di espressioni, scritture su variabili locali/figli, limiti di profondità di chiamata,
snapshot della policy JIT e la regola secondo cui il collegamento di un debugger seleziona `Vm`.

I test sui breakpoint devono coprire le posizioni di pausa su dichiarazioni/inizializzatori multiriga,
le mappe di riga del preprocessore, gli errori su righe inattive e fuori intervallo, le importazioni che condividono
un nome base e l'assenza di costo sul budget di istruzioni per i marcatori di pausa del compilatore.

I test dell'adapter DAP devono verificare il ciclo di vita initialize, launch/attach, breakpoint,
configuration-done, stopped, output, exited, terminated e disconnect. I metodi di richiesta
che sono leciti solo da un callback stopped devono essere testati da quel callback. Durante un'esecuzione
locale, un disconnect riprende l'esecuzione se era in pausa. Al termine dell'esecuzione, `ConfigurationDone`
azzera la sessione prima di tornare. I puntatori a binding live e i dati serializzati dei cataloghi
richiedono test separati in-process e out-of-process.
Devono coprire anche i breakpoint pre-lancio in sospeso, gli ID DAP stabili, le righe verificate
ricollocate, i messaggi localizzati non verificati e gli eventi `breakpoint` post-caricamento
con `reason: "changed"`.

I nuovi adapter di protocollo devono consumare `VeroScriptDebugSession` e
`VeroScriptDapAdapter` invece di duplicare compilazione, ispezione della VM,
risoluzione dei breakpoint o logica del ciclo di vita dei valori. I test di trasporto devono verificare
separatamente JSON/framing e non devono modificare il contratto in-process modellato su DAP. La copertura
TCP esercita inoltre il binding IPv4, `Port == 0` e `OnListening`,
`MaxSessions` sequenziali, la mappatura pulita della terminazione e il comportamento alla disconnessione
del client. La copertura delle richieste DAP include metadati di initialize, selezione della lingua,
argomenti dello script, radici della libreria standard, directory di lavoro, ambiente con ambito locale,
input iniziale e validazione dei limiti delle raccolte.

<!-- docs-navigation -->

---

[Documentazione sviluppatore](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/it-IT/index.md)

Lingua: [en-US](../en-US/testing-and-extension.md) · [de-DE](../de-DE/testing-and-extension.md) · [es-ES](../es-ES/testing-and-extension.md) · [fr-FR](../fr-FR/testing-and-extension.md) · [it-IT](testing-and-extension.md) · [ja-JP](../ja-JP/testing-and-extension.md) · [ko-KR](../ko-KR/testing-and-extension.md) · [pt-BR](../pt-BR/testing-and-extension.md) · [ru-RU](../ru-RU/testing-and-extension.md) · [zh-CN](../zh-CN/testing-and-extension.md) · [zh-TW](../zh-TW/testing-and-extension.md)
