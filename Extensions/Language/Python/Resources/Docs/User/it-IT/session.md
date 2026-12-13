# Sessioni ed esecuzione Python

Svuotare una sessione o disabilitare l'hot reload può eseguire distruttori script e callback Python. Le eccezioni nei callback vengono segnalate immediatamente come `CallbackError`; la pulizia o le modifiche di configurazione già completate rimangono in vigore.

Chiudere una sessione attiva durante un'operazione o un callback in corso genera `Error` e la mantiene utilizzabile. Chiudila dopo il ritorno dell'operazione esterna. Durante la finalizzazione, `closed` è già true e una chiamata ripetuta a `close()` è innocua.

`Session` possiede una sessione compilatore/runtime VeroScript. Usa un context
manager in modo che venga chiusa sul thread che l'ha creata:

```Python
from veroscript import Backend, Session

with Session(
	backend=Backend.MIXED,
	import_paths=("modules",),
	script_args=("release",),
	use_bytecode_cache=True,
	allow_circular_imports=True,
) as session:
	loaded = session.load_file("main.vs")
	if not loaded.success:
		print(loaded.diagnostics)
	else:
		run = session.run()
```

## Opzioni del costruttore

| Opzione | Significato |
| --- | --- |
| `backend` | `Backend.VM`, `Backend.MIXED` (predefinito) o `Backend.JIT`. |
| `import_paths` | Percorsi aggiuntivi di ricerca dei moduli. |
| `implicit_import_paths` | Moduli importati implicitamente in ogni sorgente compilato. |
| `script_args` | Valori passati a `main(string[] args)`. |
| `defines` | Macro di tipo oggetto o definizioni di compilazione condizionale. |
| `stdlib_search_paths` | Radici aggiuntive della libreria standard. |
| `source_overlays` | Mappatura da percorso virtuale a sorgente in memoria. |
| `bytecode_cache_directory` | Radice della cache quando la cache bytecode è abilitata. |
| `use_bytecode_cache` | Abilita la cache bytecode su file; predefinito `False` per l'embedding Python. |
| `max_call_depth` | Limite di profondità di chiamata per sessione; `0` usa il valore predefinito del runtime. |
| `max_instructions` | Numero massimo di istruzioni VM per esecuzione; `0` significa illimitato. |
| `timeout_milliseconds` | Limite di esecuzione in tempo reale; `0` significa illimitato. |
| `enable_execution_control` | Abilita il token di annullamento cooperativo per la sessione. |
| `capability_policy_enabled` | Limita gli effetti collaterali della libreria standard a `allowed_script_capabilities` quando abilitata. |
| `allowed_script_capabilities` | Flag a bit per i permessi su file, ambiente, console e creazione di task. |
| `allow_circular_imports` | Consente importazioni cicliche; il valore predefinito in Python è `False`. |
| `allow_project_wide_access` | Condivide le dichiarazioni non esportate nell'ambito di progetto configurato. |
| `hot_reload_enabled` | Abilita operazioni di ricaricamento con conservazione dello stato; predefinito `False`. |
| `print_callback` | Riceve le righe di output dello script. |
| `diagnostic_callback` | Riceve le righe di diagnostica. |

`load_source` compila sorgente da stringa; `load_file` legge un file;
`load_package` carica un `Package` analizzato e `reload_package` sostituisce il
pacchetto corrente. `run(RunMode.SCRIPT)` invoca `main`; `RunMode.EVAL` usa il
percorso di valutazione incrementale.

`clear()` scarta lo stato del programma caricato. `set_input(text)` fornisce il
buffer utilizzato dalle funzioni di input della libreria standard per
l'esecuzione successiva e `set_hot_reload_enabled(True)` abilita il
ricaricamento del sorgente con conservazione dello stato dopo la costruzione.

## Limiti di esecuzione, annullamento e capacità

`max_instructions` e `timeout_milliseconds` sono limiti cooperativi per singola
esecuzione. Zero disabilita il limite corrispondente. La VM utilizza punti
sicuri per applicare questi limiti, e i punti di ingresso nativi controllati
compatibili applicano la stessa governance. Limiti e annullamento hanno effetto
al controllo successivo dopo il ritorno di un callback host nativo bloccante.

Quando `enable_execution_control=True`, chiama `request_cancellation()` da
qualsiasi thread Python per richiedere l'annullamento dell'esecuzione attiva. La
sessione deve rimanere attiva fino al ritorno della richiesta. La richiesta di
annullamento rimane impostata per quella sessione; crea una nuova `Session`
prima di avviare un'altra esecuzione.

Quando `capability_policy_enabled=True`, solo i bit concessi da
`allowed_script_capabilities` sono disponibili per gli effetti collaterali della
libreria standard: lettura/scrittura/eliminazione file, lettura/scrittura
ambiente, input/output console, creazione task e `PROCESS_DIRECTORY_CHANGE`.
`chdir` richiede sia `ENVIRONMENT_WRITE` sia `PROCESS_DIRECTORY_CHANGE`. La
policy copre i built-in; i callback host rimangono responsabili della propria
autorizzazione. Con la policy disabilitata, l'impostazione predefinita consente
tutti questi built-in.

## Risultati ed errori

`RunResult` contiene:

| Campo | Significato |
| --- | --- |
| `success` | Compilazione/esecuzione completata normalmente. Un'uscita dello script diversa da zero è comunque considerata successo. |
| `exit_requested` | Lo script ha chiamato esplicitamente `exit(n)`. |
| `exit_code` | Il codice di `int main` o `exit(n)`, oppure un codice di errore del motore. |
| `diagnostics` | Record strutturati `Diagnostic` con ID messaggio, etichetta file, riga, colonna e argomenti. |

I metodi che restituiscono valori, come `call`, generano `VeroScriptError`
quando il `RunResult` restituito non ha successo. `Session.call`, `construct`,
`call_method`, `call_method_bypassing_interceptor` e la chiamata di un
`RetainedCallable` generano `VeroScriptError` anche su `exit(n)` esplicito,
incluso `exit(0)`. Leggi il codice di uscita da `error.result.exit_code` oppure
usa `RetainedCallable.invoke` per ricevere il risultato completo
dell'esecuzione. Errori di trasporto, tipo, thread o callback generano
rispettivamente `Error`, `TypeMismatchError`, `ThreadError` o `CallbackError`.
Ispeziona `VeroScriptError.result` per l'errore strutturato.

## Chiamate e accesso allo stato

Dopo aver caricato un modulo, una sessione può chiamare funzioni e metodi,
costruire oggetti, accedere ai campi e accedere alle variabili globali:

```Python
with Session() as session:
	session.load_source("""
struct Counter { int value = 0; }
int Add(int left, int right) { return left + right; }
""", "api.vs")
	assert session.call("Add", 20, 22) == 42
	instance = session.construct("Counter")
	session.set_field(instance, "value", 7)
	assert session.get_field(instance, "value") == 7
```

Usa `has_function(name, argument_count)` e `has_method(instance, name,
argument_count)` prima di chiamate opzionali. Letture e scritture di variabili
globali richiedono il supporto allo stato di hot reload secondo il contratto
runtime del core.

I nomi pubblici per l'accesso allo stato sono `is_loaded`, `get_global(name)` e
`set_global(name, value)`. `load_source`, `load_file`, `load_package` e
`reload_package` restituiscono un `RunResult`; `call`, `construct`,
`call_method`, `get_field` e `set_field` generano `VeroScriptError` quando il
risultato dell'operazione non ha successo. Usa `clear()` per scartare il
programma caricato e `reload()` per il ricaricamento del sorgente con
conservazione dello stato.

## Backend e policy JIT

`MIXED` è il normale punto di partenza. Le funzioni supportate possono
utilizzare l'esecuzione ottimizzata mentre i corpi non supportati ricadono sulla
VM. `JIT` richiede la compilazione eager ma non è una modalità rigorosa senza
fallback. `VM` è solo interprete.


Usa `JitPolicy` solo quando l'host deve controllare i budget di compilazione:

```Python
from veroscript import JitPolicy

session.set_jit_policy(JitPolicy(
	mixed_hot_call_threshold=2,
	max_compile_attempts=256,
	max_cached_entries=256,
	eager_compile_budget=64,
))
stats = session.jit_stats
```

I campi della policy controllano la soglia di attivazione in modalità mista, i
tentativi di compilazione, le voci nella cache e la compilazione eager. Le
statistiche sono contatori diagnostici, non garanzie prestazionali. Confronta
esecuzioni normali non di debug con input fissi e tieni conto del warm-up; la
cache bytecode modifica il tempo di compilazione, non il lavoro dello script. La
mappatura `jit_stats` include `direct_native_calls`, che conta le chiamate JIT
nell'ambito della generazione che hanno raggiunto un altro punto di ingresso
nativo senza passare attraverso il bridge dei valori della VM.

`jit_stats` è un'istantanea proprietaria dell'ultima invocazione. I punti di
ingresso eseguibili effettivi sono segnalati da `native_leaf_executions`,
`native_cfg_executions`, `bridge_executions`, `linear_executions`,
`vm_trampoline_executions`, `controlled_native_executions` e `aot_executions`,
inclusi quelli che falliscono o trasferiscono il controllo. I conteggi di
compilazione e delle voci nella cache sono separati; `direct_native_calls`, i
percorsi rapidi scalari e i cicli tipizzati contano eventi annidati e non devono
essere sommati come punti di ingresso di funzione indipendenti. L'esecuzione in
VM lascia questi contatori di punti di ingresso eseguibili a zero. Una nuova
invocazione li azzera, anche quando il codice compilato viene riutilizzato;
`clear()` azzera l'istantanea della sessione. `jit_cache_stats` conserva i
totali cumulativi di compilazione e risorse per il contesto riutilizzabile.

### Cache riutilizzabile del codice di sessione

<a id="session-jit-cache"></a>

`JitCacheLimits` controlla il codice trattenuto tra le invocazioni ordinarie idonee di `Session.call`/native `CallFunction`; è separata dalla cache bytecode. `JitPolicy.reuse_session_code` è `True` per impostazione predefinita. Valori pari a zero per `max_compile_attempts` o `max_cached_entries` indicano conteggi illimitati, anche nel contesto trattenuto. Il riutilizzo richiede una factory JIT compatibile selezionata e una policy effettiva compatibile con JIT. Le sessioni persistenti e i callback stabili possono riutilizzare il codice. I cataloghi di binding nativi devono fornire una revisione runtime. L'esecuzione nativa governata può riutilizzare un contesto con requisiti di governance corrispondenti.

`max_native_bytes` ha come valore predefinito 8 MiB e `max_retained_payload_bytes` 32 MiB; zero non consente alcuna conservazione di quella risorsa. Configura e ispeziona tramite `session.set_jit_cache_limits(...)`, `session.jit_cache_limits` e `session.jit_cache_stats`. Le statistiche sono valori cumulativi stabilizzati del contesto, non misurazioni di memoria in tempo reale o a livello di processo. Modificare policy, limiti, configurazione, modulo, backend o un confine host osservabile invalida il contesto; un limite di risorse seleziona un fallback sicuro.

La modalità `Backend.MIXED` governata utilizza la VM per impostazione predefinita. `session.set_jit_policy(JitPolicy(enable_controlled_mixed=True))` abilita l'esecuzione nativa controllata compatibile; `Backend.JIT` esplicito è indipendente da tale interruttore. I punti di ingresso non supportati ricadono sulla VM prima dell'esecuzione. Debug, inizializzazione trattenuta e pulizia limitata utilizzano la VM.

## Ricaricamento e threading

`Session` è confinata al thread creatore. Chiudila sul thread creatore. Le
chiamate native rilasciano il GIL ove possibile, ma una singola `Session` e un
singolo `Value` non devono essere mutati contemporaneamente da più thread
Python. I callback degli script possono essere eseguiti sui thread worker della
VM, quindi sincronizza lo stato Python condiviso nei callback.

Con l'hot reload abilitato, `reload()` ricompila il sorgente modificato e tenta di migrare lo stato compatibile. Valori incompatibili possono impedire la migrazione. Il rollback dello script lascia in vigore gli effetti collaterali nativi.


Verifica `CAPABILITIES & RuntimeCapabilities.RELOAD_STATUS` prima di leggere `session.reload_status` sul suo thread creatore. L'istantanea `ReloadStatus` restituita identifica il ricaricamento tramite `operation_id` e separa `current_generation` da `committed_generation`. `PENDING` significa che il candidato è in staging e attende l'inizializzazione. `REJECTED` lascia in posizione il programma precedente e `ROLLED_BACK` significa che il ripristino è terminato. `APPLIED_WITH_ERRORS` indica che il candidato è stato confermato prima che l'esecuzione o la pulizia fallissero. `RESET_REQUIRED` blocca ulteriori esecuzioni. Ricrea la sessione se `clear()` non riesce a reimpostarla. Valori esterni attivi possono impedire lo staging preservando lo stato precedente.

## Selezione della VM

Il pacchetto Python standard include la VM bytecode statica, quindi le sessioni ordinarie non necessitano di alcuna libreria VM esterna. `RuntimeCapabilities.VM_BACKEND_SELECTION` identifica il supporto per l'API di selezione. Sul thread creatore della sessione mentre è inattiva, usa `set_vm_backend(path)` prima della prima esecuzione per selezionare un file o una directory VM compatibile; `None` o stringa vuota cancella la selezione. Una sostituzione fallita preserva la VM precedente. L'esecuzione congela la selezione, anche dopo `clear()`; crea una nuova sessione per cambiarla. Questa selezione è indipendente dalla policy di esecuzione `Backend.VM`, `MIXED` o `JIT`.

`get_vm_backend_info()` restituisce un'istantanea proprietaria `VmBackendInfo` con `id`, `version`, `target`, `library_path`, `capabilities`, `selected` e `frozen`. Una VM statica ha `library_path` vuoto; `selected` distingue questo caso dall'assenza di VM selezionata. L'istantanea rimane valida dopo la sostituzione o la chiusura della sessione.

## Selezione esplicita del JIT

La policy di esecuzione e la selezione del backend sono separate. Senza un ambiente di moduli installato, il Runtime non fornisce alcun modulo predefinito: mixed utilizza la VM senza un backend selezionato; jit forzato fallisce prima dell'esecuzione. Seleziona un file o una directory di libreria compatibile installato indipendentemente con `Session.set_jit_backend(path)` mentre la Session è inattiva sul proprio thread proprietario. `set_jit_backend(None)` / `set_jit_backend("")` disabilita la selezione. Una sostituzione fallita preserva il backend precedente. Usa `get_jit_backend()` / `get_jit_backend_info()` per l'identità e le capacità native effettivamente selezionate; `backend-services` da solo rappresenta il contratto di servizio del Core. Le chiamate idonee nelle sessioni persistenti possono utilizzare il backend selezionato. Il rilevamento di file/directory e le regole ABI sono descritti nella guida JIT.

[JIT](../../../../../../../Modules/Execution/VeroScriptAsmJit/Resources/Docs/User/it-IT/index.md)

```python
with Session(backend=Backend.MIXED) as session:
	session.set_jit_backend("/absolute/path/to/Jit")
	session.load_source("int main(){ return 0; }")
	result = session.run()
```

## Valutazione one-shot e funzionalità del backend

Nelle sessioni ordinarie, `run(RunMode.EVAL_ONCE)` esegue l'inizializzatore del
modulo una sola volta per chiamata senza invocare `main`, e consente la
compilazione dell'inizializzatore da parte del backend JIT selezionato.
`RunMode.EVAL` mantiene il percorso incrementale; `RunMode.SCRIPT` invoca anche
`main`. `RuntimeCapabilities.EVAL_ONCE` annuncia questa modalità. Le sessioni
con hot reload preservano le variabili globali inizializzate e usano la VM per
l'inizializzazione trattenuta.

`get_jit_backend_info()` restituisce un'istantanea proprietaria `JitBackendInfo`.
Il suo campo `capabilities` utilizza `JitBackendCapabilities`: `NATIVE_CODE`,
`PORTABLE_EXECUTION`, `NATIVE_TYPED_LOOPS` e `DIRECT_SCALAR_CALLS`. Usa questa
istantanea per ispezionare il modulo selezionato; `CAPABILITIES` descrive i
servizi runtime del Core. L'istantanea rimane valida dopo la sostituzione del
backend o la chiusura della Session.

## Servizi di compilazione e gravità della diagnostica

`COMPILE_CAPABILITIES` e `CompileCapabilities.ANNOTATION_PROCESSING` descrivono i servizi di compilazione indipendentemente da `CAPABILITIES` e dal backend JIT selezionato. `Diagnostic.severity` è un valore `DiagnosticSeverity`: `ERROR`, `WARNING`, `INFORMATION` o `HINT`. Ispeziona `RunResult.success` per determinare se l'operazione ha avuto successo; un elenco diagnostico non vuoto può contenere messaggi non fatali.

`session.set_annotation_processing_service(handle)` collega un handle opaco valido creato da un'estensione dell'SDK nativo mentre la sessione è inattiva. La sessione copia la sua configurazione, quindi il producer può poi rilasciare il proprio handle. Mantieni vivi il modulo del processore nativo e i dati dei callback finché il servizio non viene rimosso o la sessione viene chiusa. `None` o `0` lo rimuove. Indirizzi interi arbitrari non sono handle di servizio. `register_annotation(...)` dichiara il vocabolario delle annotazioni; non installa un processore a tempo di compilazione.

## Integrazione console dell'host

`Session(console_query=..., console_control=..., console_write=...)` accetta callback terminale opzionali. La query restituisce `ConsoleInfo(output_terminal, color, cursor, clear, width, height)`; dimensioni pari a zero indicano valore sconosciuto. Il controller riceve `ConsoleOperation` e due interi: tavolozza ANSI 0..15/predefinito=-1, modalità riga dopo/prima/tutto=0/1/2, colonna/riga in base zero o visibilità 0/1. Restituisci `True` per il successo sincrono. Il callback di scrittura riceve il testo esatto senza ritorno a capo e restituisce `bool`. Ometterlo mantiene i callback di stampa bufferizzati. Trattieni/sincronizza i callback fino alla chiusura della sessione; le eccezioni nei callback Python vengono segnalate come `CallbackError`. Coordina sequenze complete di terminale tra i task.

## Ambienti di moduli risolti ed elaborazione generale

`Session(module_environment=handle)` accetta un handle di istantanea opaco creato da `VeroScript::Interop::CreateModuleEnvironment` nell'SDK nativo corrispondente. La sessione trattiene l'ambiente immutabile; il producer può rilasciare il proprio handle dopo la costruzione. L'ambiente definisce proprietà dei sorgenti, importazioni esatte, risorse, servizi di compilazione e dipendenze di esecuzione. Deve fornire tutte le radici stdlib richieste e la relativa proprietà; Python non aggiunge alcuna radice stdlib inclusa nel pacchetto per questa modalità. Crea una nuova sessione per sostituire l'istantanea. Un catalogo di binding di proprietà dell'ambiente rifiuta la registrazione locale, quindi combina i binding prima di pubblicarlo. `None` o `0` seleziona la configurazione ordinaria; indirizzi arbitrari non sono validi. Interroga `RuntimeCapabilities.MODULE_ENVIRONMENT` per il supporto.

`set_compile_processing_service(handle)` collega un servizio di elaborazione generale dell'SDK nativo con le stesse regole di inattività, thread creatore e ciclo di vita del servizio di annotazione. `None` o `0` lo rimuove. La sua capacità è `CompileCapabilities.GENERAL_PROCESSING`; configura separatamente le estensioni di compilazione degli script con `set_script_compile_extensions(...)`.

## Chiusure e archiviazione statica locale

I valori funzione degli script supportano catture inizializzate e `mutable`.
`Value.clone()` e `retain_callable()` condividono l'ambiente di chiusura
esistente; valutare nuovamente la lambda crea un ambiente separato. Le catture
per riferimento trattengono la propria archiviazione dopo il ritorno della
funzione script creatrice. Un callable trattenuto diventa non valido alla
chiusura della relativa sessione.

Le variabili `static` locali appartengono a uno stato di esecuzione. Le
operazioni ordinarie `call()` creano stati nuovi; `hot_reload_enabled=True`
trattiene lo stato tra una chiamata e l'altra. La chiusura della sessione
rilascia lo stato statico trattenuto. [Python AOT](aot.md) standalone rifiuta
le lambda sorgente e le dichiarazioni `static` locali.

## Argomenti per la selezione del backend di sessione

`Session.set_vm_backend` / `set_jit_backend`

Questi setter della Session accettano un file/directory compatibile oppure un ID backend installato quando l'ambiente di moduli fornito mette a disposizione il proprio resolver. `auto` richiede candidati dell'ambiente; per la VM può usare il fallback trattenuto del prodotto. `none` o una stringa nativa vuota disabilita la selezione; `None` / `""` corrispondono a quella richiesta vuota. Su una nuova sessione, omettere un'impostazione di backend consente la selezione dall'ambiente; ciò differisce dalla cancellazione esplicita dell'impostazione. Quando si riconfigura una sessione esistente, omettere la selezione VM preserva il suo dominio di esecuzione. Una selezione esplicita fallita preserva il backend precedente. Imposta sul thread creatore inattivo; le modifiche VM devono precedere l'esecuzione perché il dominio rimane congelato dopo Clear/reload. La selezione JIT rimane indipendente dalla policy di esecuzione VM/Mixed/JIT.

Le regole unificate per la selezione automatica, esplicita e disabilitata sono documentate in [Selezione del backend di servizio](../../../../../../../VeroScript/Resources/Docs/User/it-IT/introduction.md#backend-selection).

<!-- docs-navigation -->

---

[Documentazione utente](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../en-US/session.md) · [de-DE](../de-DE/session.md) · [es-ES](../es-ES/session.md) · [fr-FR](../fr-FR/session.md) · [it-IT](session.md) · [ja-JP](../ja-JP/session.md) · [ko-KR](../ko-KR/session.md) · [pt-BR](../pt-BR/session.md) · [ru-RU](../ru-RU/session.md) · [zh-CN](../zh-CN/session.md) · [zh-TW](../zh-TW/session.md)
