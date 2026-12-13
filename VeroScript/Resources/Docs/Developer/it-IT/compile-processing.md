# Elaborazione della compilazione e metadati sorgente

Il Core fornisce processori di compilazione nativi tramite `VeroScriptCompileProcessing.h`. I processori trasformano il sorgente, generano tipi e membri, sostituiscono dichiarazioni o corpi e associano annotazioni e commenti. Il codice generato segue gli ordinari controlli di visibilità, generici e tipi. Le regole applicative appartengono all'estensione.

## Registrazione e ciclo di vita

Registra le voci `FCompileProcessorDesc` in `FCompileProcessorRegistry`, chiama `Freeze()` e fornisci il registro tramite `FCompileOptions::CompileProcessing.Registry`. Ciascuna voce dichiara identità, versione, chiave di configurazione, ordine, fasi, sottoscrizioni, operazioni consentite e una factory. Ogni task di compilazione crea le proprie istanze di processore; un'istanza persiste attraverso le fasi di quel task. I contesti di callback e le viste AST sono in prestito solo per la durata del callback. Cattura un proprietario condiviso nella factory quando codice nativo o configurazione necessitano di un lease di ciclo di vita.

Le sottoscrizioni corrispondenti invocano ciascun processore una volta per evento. I processori vengono eseguiti in ordine di `Order`, poi di `ProcessorId`. L'ordinamento non rende valide operazioni in conflitto. Le annotazioni sconosciute rimangono normali metadati. `FAnnotationProcessorRegistry` utilizza la stessa pipeline transazionale: i metodi vengono aggiunti in `Members` e i valori predefiniti vengono completati in `Bodies` dopo che le implementazioni utente sono state associate.

## Fasi e operazioni

| Fase | Input e operazioni |
| --- | --- |
| `RawSource` | Testo originale; `EditSource` può tradurre sintassi personalizzata o importazioni |
| `ActiveSource` | Testo preprocessato; `EditSource` preserva importazioni e confini del preprocessamento |
| `Types` | Strutture delle dichiarazioni; aggiunge o sostituisce tipi, interfacce, enum e alias |
| `Members` | Tipi registrati; aggiunge o sostituisce membri, funzioni e variabili globali |
| `Bodies` | Implementazioni associate; `CompleteBody`, `ReplaceBody` e `SetMetadata` |

`Types` precede il binding di alias ed ereditarietà. `Members` precede il binding di implementazioni tra più file e il parsing differito dei corpi. `Bodies` non può modificare layout o firme. Le dichiarazioni generate e i metadati associati non attivano ricorsivamente i processori; le fasi successive possono interrogarli.

`AddDeclaration` utilizza `FCompileScope` con modulo, namespace, `OwnerId` di tipo opzionale e lo `Snapshot` corrente; non ha `TargetId`. Le sostituzioni identificano un target corrente e preservano tipo di dichiarazione, nome e arità generica. `CompleteBody` riempie un corpo assente; metodi virtuali puri e dichiarazioni eliminate non possono ricevere corpi, fatta eccezione per la regola esistente del linguaggio sul distruttore virtuale puro. Il core rifiuta target obsoleti, modifiche in conflitto e operazioni genitore/figlio incompatibili prima di applicare un batch.

`FCompileMetadata` distingue collezioni omesse da collezioni esplicitamente vuote. La sostituzione preserva la documentazione delle dichiarazioni non interessate e rimuove i metadati figli obsoleti. Gli intervalli di `EditSource` utilizzano byte UTF-8; le mappature preservano le origini e il testo generato non mappato si ancora all'origine dell'operazione. `ActiveSource` non può introdurre direttive di preprocessamento né alterare la sequenza risolta delle importazioni.

## Metadati, cache e pacchetti

I metadati sorgente serializzati condividono percorsi e identificatori ripetuti tramite riferimenti a stringhe locali allo snapshot. Tutti i valori, le identità, le posizioni e le mappature sorgente vengono conservati; il limite dei byte codificati rimane 64 MiB, con un limite separato di 512 MiB sui payload di stringhe espansi. Il lettore accetta anche la precedente forma di metadati a stringhe letterali. Fingerprint di preparazione, bytecode e pacchetti usano lo stesso codec; ricompila Core e backend nativi corrispondenti quando l'identità di implementazione cambia.

`VeroScriptSourceMetadata.h` possiede snapshot immutabili di documenti, dichiarazioni, commenti e annotazioni. Gli argomenti delle annotazioni conservano flag, tipi scalari, gruppi annidati, duplicati, testo e intervalli. `RegisterAnnotation` può registrare documentazione senza comportamento eseguibile. Gli oggetti informativi di reflection espongono annotazioni, commenti, documentazione, dichiarazioni e metadati sorgente; l'accesso ai metadati non concede accesso di reflection eseguibile.

`CommentRetention` seleziona `Full`, `Documentation` o `NoComments`. Le annotazioni e la documentazione registrata indipendentemente sopravvivono a `NoComments`. `Unavailable` indica che le informazioni sorgente sono assenti. I vecchi snapshot immutabili rimangono leggibili dopo l'hot reload.

`FCompileResult::PreparedProgram` conserva le dichiarazioni preparate, le origini, le operazioni e i fingerprint delle dipendenze. Rivalida con `MatchesHost`, `MatchesProcessing` e `MatchesDependencies`; includi inoltre sorgente, overlay, macro, importazioni e normali opzioni di compilazione nella chiave di cache dell'host. I processori non memorizzabili in cache non devono riutilizzare risultati preparati tra task diversi. La preparazione diretta dell'AST non può ricreare trasformazioni sorgente né clonare lo stato del processore.

I pacchetti con generici aperti salvano template trasformati, operazioni e metadati del produttore. I consumer rieseguono `Types`, `Members` e `Bodies` senza caricare i processori produttori. Il codice chiuso usa il bytecode del pacchetto; la sostituzione generica rimane la normale sostituzione del linguaggio. Rigenera gli artefatti di sviluppo precedenti quando il contratto cambia.

La cancellazione è cooperativa. I processori controllano `CheckCancelled` durante lavori lunghi; `ReadDependency` registra le risorse presenti e mancanti. Il Core limita eventi, operazioni, testo generato e metadati. I callback nativi bloccanti richiedono cooperazione da parte dell'host. Interop, strumenti e AOT devono consumare lo stesso risultato preparato; il JIT esegue il codice applicativo compilato.

Esempi: [processori nativi](../../../Examples/CompileProcessing/main.cpp), [estensioni script](script-compile-extensions.md).

## Corrispondenza dei nomi delle annotazioni

Usa `FAnnotationDefinition::CaseSensitive = false`, l'ultimo argomento di `FHostBindingRegistry::RegisterAnnotation` o `annotation_definition.case_sensitive = false` negli script per aderire per singola definizione. Il JSON del catalogo binding usa `caseSensitive`; C Interop usa `VS_INTEROP_ANNOTATION_NAME_IGNORE_CASE` in `name_flags`, C# usa `CaseSensitive` e Python usa `case_sensitive`. I descrittori delle estensioni native trasportano la stessa policy. Il case folding dei nomi è ASCII e indipendente dalla locale. Le registrazioni attive i cui nomi accettati si sovrappongono vengono rifiutate, incluse varianti ortografiche diverse quando una delle due registrazioni ignora maiuscole/minuscole. L'identità della definizione e tutti i fingerprint di elaborazione/ambiente includono la policy; bytecode e librerie preservano la definizione del produttore, inclusi i template generici aperti. Una registrazione del consumer non modifica la policy di un'annotazione già compilata. Ricompila gli artefatti di sviluppo dopo una modifica del contratto dei metadati.

## Proprietà dell'integrazione

`FCompileResult::PreparedProgram` è il risultato di preparazione condiviso. La Sessione C++ espone `SetCompileProcessing`; gli host di generazione codice passano `FCodegenOptions::CompileProcessing`; le opzioni di analisi e protocollo di Tooling trasportano la stessa configurazione. Gli host Interop nativi possono creare un servizio di elaborazione opaco tramite `CreateCompileProcessingService` in `VeroScriptInteropCompileProcessing.h`. Questi sono punti di integrazione esistenti, non un piano futuro limitato al Core.

Fornisci registri e proprietari nativi esplicitamente. Una CLI semplice non scopre automaticamente factory arbitrarie di processori nativi; le estensioni script e i moduli nativi selezionati esplicitamente usano i rispettivi percorsi caricatore configurati. I consumer non devono rieseguire i processori su un programma già preparato né ricreare dichiarazioni analizzando commenti. Il JIT esegue il codice applicativo risultante. L'accettazione di piattaforma e applicazione rimane una responsabilità separata.


## Dichiarazioni con scope e generazione di blocchi

Le viste di dichiarazione includono `ScopeId`, `ParentScopeId`, `bLocal`, `bNested` e il loro proprietario semantico. `FCompileProcessingContext::Blocks` è una vista in prestito di sola lettura di blocchi/ancore di istruzioni valida per il callback. Aggiungi tipi locali o alias in `Types` usando `FCompileScope::ScopeId` e `InsertionBeforeId`; usa l'ancora finale del blocco per un blocco vuoto o per aggiungere in coda. I campi modulo e proprietario mantengono il loro significato esistente.

I processori script usano `context.blocks()` e `context.block_scope(scope_id, before_id)`. I record di blocco e ancora espongono metodi getter (`scope_id()`, `statements()`, `id()`, `range()`); gli intervalli sorgente mantengono i propri normali campi valore. Non costruire record di scope o offset arbitrari per aggirare la validazione dello snapshot.

L'ordine presso un'ancora condivisa è deterministico. Una dichiarazione è visibile dal suo punto di inserimento. Sostituire un corpo/dichiarazione contenitore entra in conflitto con operazioni sulle sue vecchie ancore. Completare/sostituire un corpo ricostruisce il suo catalogo di dichiarazioni locali. I discendenti generati vengono sottoposti ai controlli normali senza un altro ciclo di processori; l'istanziazione generica sostituisce le dichiarazioni preparate senza rieseguire i processori. Identità di scope, operazioni generate, cataloghi figli e ownership viaggiano attraverso VSBC e librerie. Ricompila gli artefatti di sviluppo quando cambia l'identità del layout.

## Batch di aggiunta dichiarazioni e riferimenti ai proprietari

In `Private/Processing/VeroScriptDeclarationProcessing.cpp`, il percorso `DeclarationAppendsOnly` della fase `Members` richiede che ogni operazione sia `AddDeclaration`, con `TargetId` e `ScopeId` vuoti. Consente helper a livello di namespace privi di `OwnerId` intercalati con membri di proprietari class/struct/interface già presenti nello snapshot di dichiarazioni validato. Ciò non allenta i controlli di fase, snapshot, modulo scrivibile o conflitto, né trasforma un proprietario appena generato in un target del vecchio snapshot.

`ReuseOwners` prende in prestito tale snapshot solo finché gli indirizzi di memoria di `P.Classes`, `P.Structs` e `P.Interfaces` rimangono invariati. Un corpo helper generato può aggiungere tipi locali e far crescere questi contenitori; dopo modifiche alla memoria, ricostruisci i riferimenti con `Collect(P)`. Non trattenere puntatori a dichiarazioni/AST attraverso tale crescita. Verifica helper di namespace e membri intercalati, proprietari generici, chiamate virtuali/di interfaccia e dichiarazioni locali; `FInterleavedAppendGenerator` in `Private/Tests/VeroScriptCompileProcessingTests.cpp` fornisce scenari sorgente. La loro presenza non costituisce un risultato di test.

<!-- docs-navigation -->

---

[Documentazione sviluppatori](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/it-IT/index.md)

Lingua: [en-US](../en-US/compile-processing.md) · [de-DE](../de-DE/compile-processing.md) · [es-ES](../es-ES/compile-processing.md) · [fr-FR](../fr-FR/compile-processing.md) · [it-IT](compile-processing.md) · [ja-JP](../ja-JP/compile-processing.md) · [ko-KR](../ko-KR/compile-processing.md) · [pt-BR](../pt-BR/compile-processing.md) · [ru-RU](../ru-RU/compile-processing.md) · [zh-CN](../zh-CN/compile-processing.md) · [zh-TW](../zh-TW/compile-processing.md)
