# Architettura del core e pipeline di compilazione

[Backend VM sostituibili](vm-backends.md)

Il bytecode utilizza l'identificatore fisso `VSBC` e un formato versionato indipendentemente. Ricompila gli artefatti provenienti da build di sviluppo precedenti con gli strumenti corrispondenti.

Il core possiede l'implementazione del linguaggio ed è la radice delle dipendenze per gli adattatori nativi. Le sue aree pubbliche coprono lexer, parser, AST, preprocessore, compilatore, bytecode, VM, generazione del codice, JIT, caricamento moduli, pacchetti, debug, binding host, reflection, serializzazione, concorrenza, mutazione e selezione della locale.

## Pipeline

L'implementazione risolve file sorgente, overlay, importazioni e input dei pacchetti; tokenizza e preprocessa mantenendo le posizioni sorgente; analizza l'AST pubblico; esegue l'analisi semantica e i controlli di tipi/generici/visibilità; emette bytecode e metadati di debug; collega le informazioni di modulo/pacchetto; infine esegue tramite la VM o una policy JIT selezionata.

Ogni fase restituisce diagnostiche strutturate. Un consumer non deve dedurre il successo da un messaggio sullo stream o da un oggetto bytecode parzialmente popolato.

`VeroScriptCompile::InspectFile` e `InspectSource` utilizzano lo stesso caricatore e la stessa preparazione della compilazione. La modalità predefinita `Declarations` si ferma dopo il binding delle dichiarazioni, i processori di compilazione e la valutazione richiesta delle costanti. `GetDeclarations()` espone le dichiarazioni preparate. `FullCompile` prosegue nella validazione dei corpi delle funzioni e nella generazione del bytecode usando lo stesso programma preparato. Entrambe le modalità restituiscono diagnostiche, percorsi dei moduli caricati e mappe di riga del preprocessamento. `bTrackInputSnapshot` registra i file fisici letti e i candidati di importazione. Confronta il piano di build e le opzioni di compilazione prima di usare `InputSnapshot->AreInputsCurrent()` per decidere se riutilizzare un risultato.

## Grafo dei moduli e input del caricatore

`VeroScriptModuleLoader` risolve il modulo principale, le importazioni ordinarie, le importazioni implicite, i moduli stdlib e i grafi dei moduli pacchetto/template prima di unire il programma. I percorsi di importazione e le radici stdlib vengono normalizzati e deduplicati. Gli overlay sorgente sostituiscono le letture da disco per percorso normalizzato, consentendo a un editor o a un host Web di compilare un grafo in memoria senza scrivere file.

Le definizioni `-D` del preprocessore e le macro predefinite strutturate vengono normalizzate prima di influenzare il fingerprint del sorgente. I nomi dei tipi host vengono forniti prima del parsing in modo che dichiarazioni come `Counter c = Counter(1);` vengano classificate con il catalogo dei binding host. Le policy sulle importazioni circolari e sull'accesso a livello di progetto sono impostazioni esplicite del caricatore, non stato globale nascosto del compilatore.

Quando viene introdotta una radice stdlib o una risorsa modulo, il caricatore può unire un albero `localization/` adiacente. L'unione delle locale è indicizzata per ID canonico di catalogo e conserva il fallback `en-US`; un pacchetto di risorse deve quindi distribuire insieme le proprie directory stdlib e localization.

## Confine pubblico/privato

`Public/` contiene gli header supportati. `Private/` contiene compilatore, parser, VM, JIT e strutture dati interne. I test degli header pubblici garantiscono che gli header installati non dipendano da file privati assenti. Tooling esterno e adattatori usano i contratti pubblici. I target nell'albero sorgente che necessitano dell'AST del compilatore o di dettagli interni del runtime devono ricevere un percorso di inclusione privato esplicitamente in CMake e sono trattati come dipendenze friend verificate, mai come consumer SDK.

## Dichiarazioni statiche, generici e catture

I campi statici vengono registrati come variabili globali di proprietà del modulo e inizializzati tramite l'inizializzazione del modulo. Un accesso statico può usare un ricevitore di tipo oppure un ricevitore oggetto valutato; quest'ultimo valuta comunque il ricevitore per eventuali effetti collaterali prima di leggere la globale di supporto. Le istanziazioni di tipi generici sostituiscono il tipo del campo e registrano indipendentemente il proprio storage statico.

Il compilatore registra catture lambda e vincoli generici nell'AST e trasporta le loro posizioni sorgente nelle diagnostiche bytecode. Restrizioni sui tipi statici, validità delle catture, vincoli sugli argomenti di tipo e regole di ereditarietà sono semantica del compilatore. Un frontend, un emettitore AOT o un consumer tooling deve usare l'identità di dichiarazione registrata e non ricostruire queste regole dai nomi visualizzati.

## Controllo dell'analisi con scope e metadati delle dipendenze

`FAnalysisControlScope` possiede i callback di cancellazione e profilazione per l'analisi sincrona sul thread chiamante. Gli scope annidati ripristinano il controllo precedente; le catture dei callback devono rimanere valide per tutta la durata dello scope e ciascun `FAnalysisStage` deve terminare prima del proprio scope di controllo. `CheckAnalysisCancellation()` solleva `FAnalysisCancelled` quando il predicato restituisce `true`. Questo è separato dalle diagnostiche sintattiche e non annulla l'esecuzione VM. Un lexer annullato può essere tokenizzato nuovamente senza trattenere uno stream parziale.

`FAnalysisStage` riporta i millisecondi trascorsi su quello stesso thread; il suo nome deve sopravvivere alla fase. Le eccezioni dell'osservatore vengono ignorate così da non sostituire eccezioni di cancellazione o del parser durante l'unwinding. I tempi delle fasi annidate si sovrappongono e non devono essere sommati come lavoro indipendente.

`VeroScriptModuleLoader::GetLoadedFileStamps()` espone tempo di modifica e dimensione catturati prima delle letture fisiche di sorgenti o pacchetti. Input in memoria e overlay non hanno timestamp su disco. Il riferimento restituito è valido fino al caricamento successivo o alla distruzione del caricatore. I consumer di cache rifiutano `bValid == false` e ricontrollano i metadati su disco prima di riutilizzare un AST, incluse le modifiche durante il parsing. Questi stamp sono controlli sui metadati, non hash di byte; versioni dei documenti, opzioni e overlay richiedono una propria invalidazione.

## Lunghezze e indici

Lunghezze di collezioni e indici lineari utilizzano `int64`. Lo storage nativo rimane `size_t`; le conversioni verificano sia l'intervallo dello script sia l'intervallo della piattaforma prima di restringere il tipo. I contenitori C# mantengono i limiti CLR. Il magic del layout bytecode è `0x43425356` (`VSBC`) per questa semantica. Le cache bytecode precedenti con risultati di lunghezza a 32 bit devono essere ricompilate dal sorgente. Ricompila host C++ e output AOT generati rispetto agli header e alla libreria standard aggiornati.

## Selezione del backend

<a id="core-vm-ownership"></a>

Il Core possiede programmi, valori, frame logici, operazioni del linguaggio, governance e dispatch. L'interprete bytecode completo appartiene a `VeroScriptBytecodeVm` in `Modules/Execution/VeroScriptBytecodeVm`. Il suo ID backend è `vs-bytecode`; il nome del pacchetto è `vs-bytecode-vm`. Il Core puro non seleziona implicitamente né una VM né un JIT. Il Runtime assembla esplicitamente la libreria dinamica ufficiale in `Vm/`; i prodotti statici Interop, Web e mobile iniettano esplicitamente la propria VM. JIT: `Modules/Execution/VeroScriptAsmJit`; Core: `Private/JitSupport`.

## Macro pubbliche

Vedi [Preprocessore — Macro pubbliche](../../User/it-IT/language-basics/preprocessor.md#exported-macro-contract).

`VSBC` aggiunge inoltre in coda la tabella validata delle macro pubbliche. Cache sorgente e librerie `.vslib` la conservano; `.vsapp` scrive una tabella vuota. Ricompila sia i pacchetti binari precedenti sia le cache bytecode. Il preprocessamento dei moduli si sospende presso i percorsi di importazione emessi e riprende quando l'interfaccia di destinazione è pronta; la preparazione dei moduli utilizza uno stack su heap limitato.

## Elaborazione delle annotazioni a tempo di compilazione

Un registro congelato di processori nativi viene passato tramite `FCompileOptions.AnnotationProcessing`, Engine/Session C++, Tooling o `FCodegenOptions`. `@Name` semplice equivale a `@Name()`; flag ordinati, argomenti scalari con nome e gruppi annidati vengono preservati. Le annotazioni sconosciute rimangono metadati. Una fase di dichiarazione associa le definizioni sorgente prima di aggiungere corpi di metodi e metodi ausiliari; successivamente si applicano i controlli ordinari, il dispatch virtuale e la sostituzione generica. Le definizioni tra più file richiedono il caricamento sia del modulo di dichiarazione sia del modulo di implementazione. I membri generati e i template aperti sopravvivono all'esportazione del pacchetto senza il processore produttore. Tooling espone `GeneratedDocuments` in sola lettura; gli strumenti integrati devono visualizzare questi documenti virtuali. I processori nativi sono registrati dall'host, non caricati automaticamente dagli strumenti standalone. C# e Python collegano un handle di servizio nativo tramite Interop. `VSBC` include annotazioni strutturate e operazioni generate; ricompila cache e pacchetti binari precedenti. L'esempio di integrazione nativa è in `VeroScript/Resources/Examples/AnnotationProcessing`.

La regressione CLI copre due librerie con specializzazioni di attributi compilate e output applicazione spogliato.

## Overload dell'host

Vedi [Binding host e cataloghi di binding — Overload dell'host](../../../../../Extensions/Language/Cpp/Resources/Docs/User/it-IT/bindings.md#host-overload-resolution).

## Servizi template condivisi

`VeroScriptTemplate.h` possiede lo schema ordinato dei parametri Type/Value, le costanti tipizzate esatte, la valutazione pura limitata, la codifica degli argomenti e gli snapshot di dichiarazione/istanza. Le specializzazioni di proprietà del compilatore lasciano invariati gli AST di input. I valori predefiniti si associano nel proprio contesto di dichiarazione. Le chiavi di istanza includono argomenti racchiusi e propri; VM, JIT e Core AOT eseguono il bytecode e i layout concreti risultanti.

`ModuleMeta::EnumerateTemplateDeclarations` restituisce snapshot di proprietà delle dichiarazioni aperte senza eseguire i corpi. Gli snapshot di funzioni e tipi trasportano `TemplateInstance`, separando gli argomenti propri da quelli racchiusi. Gli argomenti di tipo usano nomi canonici di tipo; gli argomenti di valore usano codifiche esatte `@value:` decodificate da `DecodeTemplateArgument` dopo la rimozione di tale prefisso. I valori non passano mai attraverso `double`. Stringhe e schemi degli snapshot vivono con il proprietario restituito; le viste dei callback di elaborazione rimangono valide solo durante il callback.

Le viste di elaborazione native espongono `TemplateParameters`; `declaration_info.template_parameters` negli script espone gli stessi tipi ordinati, valori predefiniti e flag di racchiudimento. Le librerie conservano i metodi aperti anche sui proprietari esportati ordinari, insieme alle dipendenze private richieste e ai record di replay. Il caricamento di applicazioni chiuse non esegue processori. Le modifiche invalidano le identità interne di layout/build. Ricompila consumer sorgente/AST rispetto a header e librerie Core corrispondenti. Gli esportatori sorgente indipendenti diagnosticano metodi/valori template e riferimenti non supportati prima dell'output; Core AOT utilizza le istanze concrete selezionate.

`FTemplateCallTypeQuery` in `VeroScriptTemplateQuery.h` interroga le firme su un programma immutabile preparato usando inferenza, valori predefiniti e selezione degli overload del Core. Non compila corpi né esegue processori/chiamate native. I chiamanti filtrano visibilità e accesso. La scrittura del tipo restituita è per la ricerca, non per la visualizzazione o l'identità serializzata. Programma e binding devono sopravvivere alla query; ciascuna query appartiene a un solo thread di analisi e propaga la cancellazione.

## Confini delle ottimizzazioni a runtime

I piani di chiamata interi limitati richiedono esecuzione senza debug, hot reload o governance e preservano i limiti di profondità di chiamata. Argomenti e catture per valore devono essere `int`. I probe falliti su campi interi non effettuano scritture e tornano alla VM ordinaria, preservando gli effetti parziali in caso di errore. Gli osservatori di mutazione disabilitano i piani di campo. I piani non attraversano generazioni di modulo o programma; le cache dei moduli in prestito vengono svuotate ai confini di esecuzione. Gli hash BigInt vengono memorizzati in cache atomicamente su richiesta in payload immutabili; le copie numeriche creano comunque wrapper distinti e mantengono i percorsi di protocollo personalizzati.

Le basi host di `FScriptObject` usano `GetHostBase()`/`SetHostBase()`. Gli oggetti ordinari non allocano alcun record ausiliario di host/costruzione per copia e i record copiati si dissociano prima della mutazione. Ricompila consumer SDK C++ e backend JIT rispetto a header e identità Core corrispondenti; l'ABI C rimane invariata.

L'identità di tipo degli oggetti usa `FScriptObject::GetTypeName()/SetTypeName()`. I nomi condividono storage immutabile tramite una cache nomi limitata e rimangono validi dopo il rilascio di VM/modulo. Un riferimento a nome in prestito scade quando quell'oggetto cambia il proprio nome di tipo; cambiare il nome invalida il relativo suggerimento di layout a runtime. Le cache delle firme chiamabili trattengono schemi immutabili attraverso la rientranza e validano modulo attivo, generazione e firma; i controlli su argomenti, riferimenti e ritorno rimangono autorevoli.

## Valori predefiniti dei campi e preparazione delle dipendenze statiche

`RegisterStaticMethodDeclarations` pubblica le firme chiamabili prima dei layout ordinari dei campi. Struct/classi/interfacce generiche chiuse registrano lo storage statico e pubblicano i propri descrittori di proprietario e le dichiarazioni di metodi prima che `CompileOwnFieldDefaults` associ i valori predefiniti per istanza. Preserva namespace, contesto di accesso, sostituzioni di tipo/valore e metadati dei campi; riacquisisci i descrittori per indice dopo callback che possono far crescere le tabelle. La ricerca self-type del parser usa identità di dichiarazione lessicali preservando argomenti racchiusi espliciti, qualificazione radice e binding di valore.

`FStaticInitializationDeferral` impedisce al codice di inizializzazione del modulo di entrare in un buffer di campo per istanza. `bStaticFieldInitializationStarted` separa il layout iniziale dalla fase di inizializzazione statica; `PendingGenericStaticFieldInits` mantiene i proprietari in sospeso finché non sono richiesti. `FlushPendingGenericStaticFieldInitializers(RequiredType)` rimuove solo il proprietario richiesto e mantiene l'ordine non correlato. Il codice di inizializzazione viene emesso una sola volta per globale di supporto, anziché essere incorporato in ciascun valore predefinito di istanza o riemesso a ogni lettura statica a runtime.

`Private/Compiler/VeroScriptStaticInitializationDependencies.cpp` prepara le dipendenze dal bytecode dell'inizializzatore separato e sottoposto a lowering. `PrepareStaticInitializationDependencies` segue chiamate/costruttori selezionati, valori predefiniti dei campi, copie e distruzione locale; traccia provenienza dei chiamabili, catture e scritture per riferimento con revisioni di stato. Closure memorizzate, allocazioni trattenute, campi nullable e contenitori vuoti non devono acquisire dipendenze di distruzione/esecuzione semplicemente dai loro tipi dichiarati. I target callback sconosciuti non costituiscono un grafo di chiamata a runtime esaustivo e gli effetti collaterali dei callback nativi non vengono eseguiti da questa analisi.

Compila l'espressione consumer in un buffer temporaneo, prepara le sue dipendenze, poi aggiungila in coda con posizioni di debug e intervalli di inizializzazione globale corrispondenti. Mantieni l'inizializzazione generica richiesta fuori dai rami a corto circuito e dai buffer per campo. L'analisi verifica la cancellazione, acquisisce snapshot dei descrittori prima della preparazione ricorsiva e usa guardie attive/di revisione anziché eseguire codice applicativo. Preserva il normale ordine di inizializzazione non correlato; non promettere la risoluzione arbitraria di dipendenze cicliche.

Verifica valori predefiniti di campi che chiamano dichiarazioni statiche successive, self-type annidati, alias, accessi `const`/per riferimento, costruttori selezionati, scritture chiamabili/per riferimento, cicli di vita di copia/distruttore e proprietari non correlati. Valida separatamente i percorsi Core VM, JIT selezionato e Core AOT; l'esportazione sorgente standalone è un contratto diverso. Gli scenari sorgente sono in `Private/Tests/VeroScriptStaticMemberTests.cpp`, nella suite differenziale dei backend e nella suite C++ Core AOT. La loro presenza non costituisce un risultato di test.

## Implementazione della conversione decimale

`Shared/Private/VeroScriptFloatParsing.h` condivide `FromCharsDecimal` tra il parser e i servizi di testo scalari. Rileva il supporto `std::from_chars` per i floating-point; il fallback converte direttamente alla larghezza di destinazione, limita il prefisso significativo con una cifra sticky, utilizza una locale numerica C e l'arrotondamento al più vicino e ripristina lo stato del chiamante. I subnormali diversi da zero sono validi; un input diverso da zero che arrotonda a zero segnala errore di intervallo senza assegnare l'output. `ParserDetail::ParseFloatLiteral` conserva separatamente l'eccezione di underflow double-rappresentabile per i letterali `f`. Mantieni distinti i casi punto medio, zero negativo, mantissa lunga, locale e preservazione in caso di errore; la presenza di test sorgente non è accettazione di piattaforma.

Anche il JSON del catalogo binding del Core e il JSON LSP/DAP di Tooling usano questa conversione. `vs_use_shared_private_headers` fornisce i percorsi di inclusione privati; l'header condiviso non è API SDK pubblica.

`Shared/Private/VeroScriptJsonString.h` fornisce l'escaping delle stringhe JSON per cataloghi binding, Interop e strumenti nativi del linguaggio senza una dipendenza dal runtime Core. L'operazione di append scrive il contenuto della stringa senza virgolette esterne o validazione UTF-8; i chiamanti preservano il proprio stile di escaping dei caratteri di controllo e forniscono input senza aliasing. Questo input di build privato deve accompagnare le distribuzioni sorgente e partecipare al fingerprint di implementazione di ciascun consumer.

<a id="floating-formatting-support"></a>

`Shared/Private/VeroScriptFloatFormatting.h` fornisce `ToCharsDecimal` e `ToCharsGeneral` alla serializzazione delle macro di pacchetto, a i18n applicativo, al JSON di Tooling, a Json e ai controlli numerici GUI. Usa l'overload floating-point `std::to_chars` quando disponibile; il percorso di compatibilità utilizza una locale numerica C, preserva la larghezza originale `float`/`double` per la selezione round-trip e ripristina `errno` e stato di arrotondamento del chiamante. Questo è supporto implementativo privato, non un'API SDK pubblica. Includilo nei fingerprint di compilazione e nelle distribuzioni sorgente di Core/target-AOT, binding Json e GUI; valida il fallback separatamente da `charconv` della libreria standard.

## CFG di assegnazione definitiva e `const` a due livelli

`Private/Compiler/VeroScriptLocalDefiniteAssignment.cpp` esegue un'analisi completa del grafo del flusso di controllo (CFG) per le variabili locali mutabili differite tipizzate esplicitamente. Il CFG modella archi di lancio degli operatori in overload, gestori `catch` tipizzati in ordine di dichiarazione, percorsi di inizializzazione `try`/`finally` annidati e catene `goto` all'indietro. La prima assegnazione completa a una locale struct differita viene abbassata come costruzione; le assegnazioni successive usano gli operatori di assegnazione. Le regressioni si trovano in `Private/Tests/VeroScriptLocalDefiniteAssignmentTests.cpp`.

`Private/Compiler/VeroScriptCompilerTypeSystem.cpp` separa il `const` sul target dell'handle di classe/interfaccia nudo rispetto allo slot (`const C`, `C const`, `const C const`) dai tipi valore wrapper (`shared<T>`, `handle<T>`, `weak<T>`, `optional<T>`), dove il `const` esterno blocca lo slot wrapper e il `const` interno qualifica il payload. `readonly<T>` viene mantenuto in `Private/VeroScriptParser.cpp` unicamente per emettere una diagnostica di migrazione.

## Riutilizzo incrementale, compilazione parallela e cache su disco `VSIC v3`

- **Dimostrazione in tre fasi e grafo delle dipendenze a livello di membro (`CORE-03..10`)**: `FCompileReuseSession` traccia `Types`, `Members` e `Bodies` (`CompileInputProofVersion = 3`) insieme a `FSymbolProofIndex` (con chiavi in memoria `vs-prep-v2`, `vs-pqs-v3` e dominio delle prove dei simboli `proof:v3`), che separa i membri che influenzano il layout dai metodi non virtuali non referenziati, traccia overload tra moduli, argomenti predefiniti e annotazioni di reflection, e riesegue funzioni rilocabili al confine di modulo tramite `BytecodeRemap::RemapCode`.
- **Campi finali append-only di `FCompileOptions`**: `MaxParallelCompileThreads`, `IncrementalCacheDirectory` e `IncrementalCacheMaxBytes` (predefinito 64 MiB) sono accodati rigorosamente alla fine di `FCompileOptions` con valori predefiniti, preservando l'inizializzazione aggregata e l'ABI C Interop `0x102`.
- **Compilazione parallela controllata (`CORE-09`)**: `FCompileThreadArena` e `ResolveEffectiveCompileThreads` (`0` seleziona il limite automatico `<= min(75% core, 8)`; `1` seleziona la modalità single-thread esplicita; WebAssembly è sempre single-thread) parallelizzano lexing/parsing multi-file indipendenti, precalcolo delle dimostrazioni e ottimizzazione bytecode per funzione preservando al 100% il determinismo di bytecode e ordinamento delle diagnostiche.
- **Cache persistente su disco (`CORE-11`)**: shard per modulo `mod_<sha256_24>.vsic` (`Magic="VSIC"`, `FormatVersion=3`, `VEROSCRIPT_CORE_IMPLEMENTATION_ID`, digest SHA-256 del payload, `FRelocatableFunctionRecord` privo di puntatori con `ProofFormatVersion`, `ProgramSurfaceDigest` e `ParameterScopeDigest`, scritture atomiche temp-rename, eviction per mtime) invalidano gli shard legacy `VSIC v1`/`v2` ed eseguono silenziosamente il fallback sulla compilazione in memoria in caso di mancata corrispondenza contratto/versione, corruzione, processori `Cacheable=false`, avvisi o directory non scrivibili. Non altera il bytecode `VSBC` congelato, `.vsapp`/`.vslib` né l'ABI C Interop `0x102`.
- **Corpi lazy in modalità `Declarations` (`CORE-12`)**: `EDeclarationInspectionMode::Declarations` salta l'emissione dei corpi di funzione non essenziali senza ridurre le diagnostiche statiche o di assegnazione definitiva di `FullCompile`.

## Confini hot-path di AsmJit (`JIT-01`)

Si applica solo sui target compilati con `Modules/Execution/VeroScriptAsmJit`. Espande i fast-path di dispatch polimorfico dinamico con argomenti scalari (`int`/`uint`/`int64`/`uint64`/`float`/`double`), introduce `FDirectI32TransformMethodCache` indicizzata per tipo a runtime ed elimina controlli ridondanti di limiti/tipo e riduzioni modulo su accessi indiretti ripetuti ad array con lo stesso indice, preservando integralmente la semantica di allocazione, eccezioni, governance e hot-reload.

<!-- docs-navigation -->

---

[Documentazione sviluppatori](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/it-IT/index.md)

Lingua: [en-US](../en-US/architecture-and-pipeline.md) · [de-DE](../de-DE/architecture-and-pipeline.md) · [es-ES](../es-ES/architecture-and-pipeline.md) · [fr-FR](../fr-FR/architecture-and-pipeline.md) · [it-IT](architecture-and-pipeline.md) · [ja-JP](../ja-JP/architecture-and-pipeline.md) · [ko-KR](../ko-KR/architecture-and-pipeline.md) · [pt-BR](../pt-BR/architecture-and-pipeline.md) · [ru-RU](../ru-RU/architecture-and-pipeline.md) · [zh-CN](../zh-CN/architecture-and-pipeline.md) · [zh-TW](../zh-TW/architecture-and-pipeline.md)
