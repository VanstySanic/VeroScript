# Runtime e strumenti statici Python

## Statistica dei cicli tipizzati

`native_typed_loop_executions` conta le invocazioni dei kernel nativi per cicli tipizzati, inclusa un'invocazione che termina dopo aver segnalato un errore runtime visibile dal sorgente. È un contatore di osservabilità dell'esecuzione, non un contatore di successi.

## Adattatore runtime

`VeroScriptPython` espone `Session`, `Value`, `Package`, callable trattenuti,
`HostParameter`, funzioni host e classi host su `VeroScriptInterop`. Le sessioni
e i callable trattenuti sono confinati al thread creatore ove documentato e
devono essere chiusi esplicitamente. Le operazioni native rilasciano il GIL dove
consentito; i callback lo riacquisiscono e possono essere invocati in modo
concorrente nel tempo, quindi lo stato posseduto dai callback necessita di
sincronizzazione esterna.

La superficie runtime pubblica include anche `ExternalReference` e il relativo
tipo di riferimento, `GenericHostClass`, `available_languages`, `get_language`,
`set_language` e `merge_catalog_directory`. Il rilevamento delle lingue viene
restituito dall'albero dei cataloghi distribuito. L'unione dei cataloghi valida
la base e preserva la distinzione tra diagnostica runtime e testo UI del
prodotto host; i wrapper Python non devono tradurre nomi API, chiavi di catalogo
o valori di tipo riferimento.

`Value` utilizza tipi di elemento espliciti per array, mappe, mappe ordinate,
insiemi, code, stack e deque. L'enumerazione restituisce istantanee proprietarie.
Le eccezioni dei callback di mutazione vengono segnalate dopo la mutazione
nativa e non la annullano. `char`/`int8` con segno è rappresentato come `int`
Python nell'intervallo `-128..127`. Le chiavi di mappa e gli elementi di insieme
di tipo carattere preservano tale rappresentazione nelle istantanee, nelle
ricerche e in `to_python()`; gli input fuori intervallo vengono rifiutati, non
troncati.

## Frontend statico

`VeroScriptPythonFrontend` analizza dichiarazioni Python tipizzate senza
importare o eseguire i moduli di input. Registra intervalli sorgente, funzioni,
classi, enum, campi, parametri, decoratori, documentazione, importazioni e
annotazioni di tipo normalizzate. Esecuzioni top-level non supportate e
istruzioni annidate non supportate falliscono con diagnostica strutturata.

`VeroScriptPythonBindGen` consuma questo AST ed emette metadati del Binding
Catalog, un riferimento API per input e un manifest di progetto.
`VeroScriptPythonTranspiler` esegue il lowering del sottoinsieme tipizzato
supportato verso VeroScript, risolve le importazioni relative al progetto
fornite, emette source map e valida l'intero albero generato.

BindGen e Transpiler rifiutano inoltre i nomi generati che non sono
identificatori ASCII VeroScript o che sono parole chiave del linguaggio come
`do`. Questo controllo si applica anche quando la validazione del compilatore è
disabilitata. Il transpiler applica analogamente il limite del core di 32
livelli di annidamento delle istruzioni ed emette `pass` di Python come blocco
VeroScript vuoto valido. Le classi e le funzioni top-level i cui nomi iniziano
con `_` non sono esportate e non possono essere referenziate dai contratti
pubblici generati.
Le costanti numeriche emesse dal transpiler devono essere finite e rientrare
nell'intervallo dei letterali interi a 32 bit con segno senza suffisso del core.
I letterali lista, insieme e dizionario di Python sono accettati solo come
inizializzatori di dichiarazioni tipizzate, in linea con la grammatica degli
inizializzatori tra graffe del core.
Le annotazioni Optional e i confronti di identità di Python vengono rifiutati
finché il sottoinsieme tipizzato non avrà un contratto per i tipi nullable.
`None` viene emesso solo come return nudo da una funzione o da un costruttore
con ritorno `None`.
`break` e `continue` richiedono un ciclo `while` emesso che li racchiude.
Le espressioni intere supportate di `IntEnum` e `IntFlag` vengono ripiegate in
modo sicuro nei letterali a 64 bit con segno richiesti dalla grammatica enum del
core.
`self` viene riscritto in `this` solo come ricevitore di metodo di istanza; gli
ordinari identificatori top-level e di metodi statici chiamati `self` rimangono
invariati.
Le funzioni non-void devono restituire un valore su ogni percorso supportato
staticamente. Le variabili locali annotate devono essere dichiarate direttamente
nel corpo della funzione; le dichiarazioni all'interno di blocchi `if` o `while`
vengono rifiutate per evitare divergenze di ambito tra Python e VeroScript.
I progetti multi-file rifiutano collisioni di variabili di modulo esportate con
un'altra variabile di modulo o tipo prima dell'emissione, rispecchiando il
namespace dei simboli del core.

## Contratto di esecuzione della sessione

La superficie Python `Session` rispecchia il ciclo di vita nativo della
sessione. I punti di ingresso runtime sono `load_source`, `load_file`,
`load_package`, `reload_package`, `build_package_file`, `run`, `reload`,
`diagnostics` e `set_input`. `set_hot_reload_enabled` controlla il
ricaricamento con conservazione dello stato, mentre `request_cancellation`
richiede l'annullamento cooperativo da un altro thread; non interrompe
forzatamente un callback host attivo. `set_jit_policy` e `jit_stats` espongono
la stessa policy adattiva del backend e le statistiche dell'ultima esecuzione
della VM core. `CAPABILITIES` descrive i servizi Core ed è decodificato con
`RuntimeCapabilities`. Interroga `session.get_jit_backend_info()` per il modulo
selezionato: `native_code` segnala l'emissione nativa e `capabilities` è una
maschera `JitBackendCapabilities`. I relativi flag `NATIVE_CODE`,
`PORTABLE_EXECUTION`, `NATIVE_TYPED_LOOPS` e `DIRECT_SCALAR_CALLS` descrivono il
backend selezionato indipendentemente da `HOST_PLATFORM`.
`cost_model_vm_fallbacks` e `native_typed_loop_executions` segnalano le
corrispondenti decisioni ed esecuzioni dell'ultima corsa.

L'adattatore Python inoltra `reuse_session_code`, `enable_controlled_mixed`, i limiti della cache e le statistiche alla Session nativa. Mantieni la contabilità di idoneità e generazione in [Sessione C++](../../../../../Cpp/Resources/Docs/Developer/it-IT/session.md#session-jit-cache); l'API esposta a Python, i valori predefiniti e il significato delle quote sono mantenuti in [Sessione Python](../../User/it-IT/session.md#session-jit-cache). Non imporre un requisito separato di conteggio diverso da zero né disabilitare il riutilizzo governato nell'adattatore.

## Valori, chiamate e canali

`Value.channel` crea un canale illimitato o limitato. `send`, `try_send` e
`send_for` sono le forme di invio bloccante, non bloccante e temporizzata;
`receive`, `try_receive` e `receive_for` sono le corrispondenti forme di
ricezione e `close_channel` chiude l'endpoint di sincronizzazione. I valori
canale sono il meccanismo esplicito di condivisione tra worker; le variabili
globali ordinarie dello script rimangono locali al worker.

La superficie di chiamata della sessione include `has_function`, `has_method`,
`call`, `call_method`, `call_method_bypassing_interceptor`, `construct_object`,
`retain_callable`, `get_field`, `set_field`, `get_global`, `set_global` e
`apply_class_defaults`. Aggirare un intercettore di ingresso non disabilita gli
intercettori per le chiamate annidate effettuate dal corpo del metodo.

## Binding host, reflection e persistenza

I punti di ingresso per la registrazione includono `register_function`,
`register_annotation`, `register_type_alias`, `register_generic_host_type`,
`instantiate_generic_host_type`, `register_host_class`, `register_host_enum`,
`register_host_protocol` e `register_host_member`. Le esportazioni di reflection
e binding sono disponibili tramite `export_reflection_json` ed
`export_bindings_json`.

`register_serializer`, `serialize_object`, `deserialize_object` ed
`enumerate_object_references` condividono le regole Interop di serializzazione
esterna e riferimenti in prestito. `set_mutation_callback` segnala mutazioni di
campi e contenitori e `set_instance_call_interceptor` riceve il target risolto e
può proseguire o gestirlo. Nomi API, chiavi JSON, nomi di tipo e diagnostica
rimangono esatti e non vengono localizzati.
## Confine di threading in Python

Le operazioni bloccanti, temporizzate e non bloccanti sui canali rilasciano il
GIL di Python mentre l'operazione nativa sul canale è in corso. Ciò impedisce a
un canale in attesa di bloccare thread Python non correlati, ma non rende
generalmente thread-safe una `Session` o un `Value`. Le operazioni di sessione
mantengono le proprie regole native sul thread proprietario.

`request_cancellation` è l'unica operazione di `Session` esplicitamente sicura
da un altro thread Python. Il chiamante deve trattenere l'oggetto `Session` fino
al ritorno della richiesta nativa. Le eccezioni nei callback nativi vengono
registrate e riconvertite in Python dopo il confine di chiamata. La mappatura
delle statistiche JIT include `direct_native_calls` come contatore separato.

<!-- docs-navigation -->

---

[Documentazione per sviluppatori](index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/it-IT/index.md)

Lingua: [en-US](../en-US/runtime-and-tools.md) · [de-DE](../de-DE/runtime-and-tools.md) · [es-ES](../es-ES/runtime-and-tools.md) · [fr-FR](../fr-FR/runtime-and-tools.md) · [it-IT](runtime-and-tools.md) · [ja-JP](../ja-JP/runtime-and-tools.md) · [ko-KR](../ko-KR/runtime-and-tools.md) · [pt-BR](../pt-BR/runtime-and-tools.md) · [ru-RU](../ru-RU/runtime-and-tools.md) · [zh-CN](../zh-CN/runtime-and-tools.md) · [zh-TW](../zh-TW/runtime-and-tools.md)
