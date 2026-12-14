# SDK Interop

## Compatibilità delle statistiche JIT

Impostare `struct_size` a `sizeof(vs_interop_jit_stats)` prima di chiamare `vs_interop_session_get_last_jit_stats`. Buffer troppo piccoli e dimensioni pari a zero vengono rifiutati. `native_typed_loop_executions` conta le invocazioni di kernel nativi di cicli tipizzati, inclusa un'invocazione che termina dopo aver segnalato un errore di runtime visibile dal sorgente. Non è un contatore di successi.

`native_leaf_executions`, `native_cfg_executions`, `bridge_executions`, `linear_executions` e `vm_trampoline_executions` contano gli effettivi ingressi eseguibili ordinari, inclusi quelli che escono per errore o trasferimento di controllo. I corrispondenti campi `*_entries` contano gli artefatti compilati. Questi sono contatori dell'ultima esecuzione; un hit in cache calda può eseguire senza compilare. `scalar_native_fast_path_calls` conta le chiamate fast-path native dell'host. Le chiamate dirette e le invocazioni di cicli tipizzati sono eventi annidati e non vanno sommati come chiamate di funzione indipendenti.

L'API C espone statistiche aggregate. Snapshot diagnostici opzionali per funzione, motivi di fallback e tempi sono attualmente disponibili tramite Core/C++; la policy JIT C non abilita tale raccolta.

`VeroScriptInterop` è un'ABI di processo indipendente dal linguaggio per C, Python, C#, Rust e altri adattatori. Espone sessioni, valori, chiamate, binding e pacchetti di VeroScript senza dipendere da layout di oggetti C++ o tipi STL. Per l'integrazione diretta in C++, iniziare con [Integrazione nell'host](../../../../../Extensions/Language/Cpp/Resources/Docs/User/it-IT/embedding.md); per un confine cross-language o una libreria dinamica stabile, usare l'SDK descritto qui.

Firme di funzioni, layout delle strutture, costanti e disponibilità delle funzionalità sono definiti dall'header pubblico distribuito. Questa pagina illustra contratti e schemi d'uso; consultare quell'header per l'elenco completo delle dichiarazioni.

## ABI e installazione

L'SDK fornisce un header pubblico `VeroScriptInterop.h` valido in C11 e C++17:

```c
#define VS_INTEROP_ABI_VERSION UINT32_C(0x00000102)
```

Questa release stabilisce l'ABI 0.1.2 come baseline completa. I 16 bit superiori codificano la versione major; i successivi 8 bit codificano la versione minor e gli 8 bit inferiori codificano la versione patch. I binding richiedono una corrispondenza esatta di versione. Le strutture di descrittore e di output iniziano con `struct_size`; future revisioni compatibili accodano nuovi campi alla fine. Le viste di stringhe fisse e le coppie chiave/valore intenzionalmente non hanno `struct_size` perché il loro layout è fissato dall'header.

Il pacchetto SDK fornisce la libreria di runtime, l'header C11 e il target di importazione CMake. Un adattatore non ha bisogno di header C++ di VeroScript né di un'ABI STL.

```cmake
find_package(VeroScriptInterop CONFIG REQUIRED)
target_link_libraries(MyAdapter PRIVATE VeroScript::VeroScriptInterop)
```

Su Windows, distribuire le DLL di runtime dell'SDK, le risorse di localizzazione e le note di licenza del runtime accanto all'eseguibile host. Preservare questi file nella distribuzione dell'applicazione; copiare solo `VeroScriptInterop.dll` omette le sue dipendenze di distribuzione. Ottenere gli esempi di integrazione separatamente dai riferimenti della documentazione/del sorgente.

## Modello a oggetti opachi

L'interfaccia utilizza handle opachi. Gli adattatori non devono ispezionarne il layout né liberare memoria di proprietà del modulo con l'allocatore di sistema.

| Handle | Scopo |
| --- | --- |
| `vs_interop_session` | Sessione isolata di caricamento, compilazione, esecuzione e chiamata. |
| `vs_interop_value` | Valore scalare, oggetto, contenitore, funzione o oggetto host dello script. |
| `vs_interop_callable` | Chiamabile di script conservato oltre il callback nativo corrente. |
| `vs_interop_call_context` | Legge gli argomenti del callback nativo, scrive gli argomenti per riferimento ed esegue chiamate annidate locali al callback. |
| `vs_interop_buffer` | Testo di errore, byte di pacchetto o output di serializzazione di proprietà del modulo; rilasciare con `vs_interop_buffer_destroy`. |
| `vs_interop_package` | Pacchetto `.vsapp`/`.vslib` validato in memoria. |
| `vs_interop_intercept_context` | Ricevitore, bersaglio risolto e argomenti per un intercettore di istanza. |
| `vs_interop_generic_type_context` | Definisce un tipo valore host generico concreto, membri e protocolli. |
| `vs_interop_external_serialize_context` / `deserialize_context` | Contesti per i callback esterni di serializzazione e deserializzazione di oggetti. |

Il flusso di lavoro C minimo è: creare una sessione, applicare la configurazione, caricare un sorgente o un file, eseguire, leggere la diagnostica e distruggere.

```c
#include "VeroScriptInterop.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

static vs_interop_string_view view(const char* text)
{
	vs_interop_string_view result;
	result.data = text;
	result.size = (uint64_t)strlen(text);
	return result;
}

int main(void)
{
	vs_interop_session* session = NULL;
	vs_interop_session_options options = {0};
	options.struct_size = sizeof(options);

	if (vs_interop_session_create(&options, &session) != VS_INTEROP_STATUS_OK)
	{
		return 1;
	}

	const vs_interop_string_view source = view(
		"int main()\n"
		"{\n"
		"\tprint(\"hello\");\n"
		"\treturn 0;\n"
		"}");
	vs_interop_run_result load = {0};
	load.struct_size = sizeof(load);

	const vs_interop_status load_status = vs_interop_session_load_source(
		session,
		source,
		view("main.vs"),
		&load);

	if (load_status != VS_INTEROP_STATUS_OK || !load.success)
	{
		vs_interop_session_destroy(session);
		return 2;
	}

	vs_interop_run_result run = {0};
	run.struct_size = sizeof(run);
	const vs_interop_status run_status = vs_interop_session_run(
		session,
		VS_INTEROP_RUN_SCRIPT,
		&run);

	const int result = run_status == VS_INTEROP_STATUS_OK && run.success ? 0 : 3;
	vs_interop_session_destroy(session);
	return result;
}
```

Lo script viene passato tramite escape delle stringhe C. Gli script reali dovrebbero seguire la convenzione del progetto: indentazione con tabulazioni, parentesi graffe su righe dedicate e punto di ingresso `int main`.

## Stato, diagnostica e semantica di uscita

Tutte le chiamate restituiscono valori espliciti `vs_interop_status`. Gli stati comuni includono:

| Costante | Significato |
| --- | --- |
| `VS_INTEROP_STATUS_OK` | La chiamata è completata. |
| `VS_INTEROP_STATUS_INVALID_ARGUMENT` | Un handle, puntatore, vista di stringa o argomento array non è valido. |
| `VS_INTEROP_STATUS_WRONG_THREAD` | È stata violata una regola di threading della sessione o dell'oggetto. |
| `VS_INTEROP_STATUS_ENGINE_ERROR` | Il caricamento o l'esecuzione è fallito. |
| `VS_INTEROP_STATUS_TYPE_MISMATCH` | Il tipo di valore o il tipo host non corrisponde. |
| `VS_INTEROP_STATUS_CALLBACK_ERROR` | Un callback host ha segnalato un errore. |
| `VS_INTEROP_STATUS_UNSUPPORTED` | La build corrente non fornisce la funzionalità. |
| `VS_INTEROP_STATUS_OUT_OF_MEMORY` / `BUFFER_TOO_SMALL` / `INTERNAL_ERROR` | Errore di risorsa, buffer di output o errore interno. |

`vs_interop_run_result` contiene `struct_size`, `success`, `exit_requested`, `exit_code` e `diagnostic_count`:

- `success` segnala compilazione/esecuzione normale, non se `exit_code` è zero;
- un `int main` riuscito può restituire un codice di uscita diverso da zero;
- `exit_requested` viene impostato solo da una chiamata esplicita `exit(n)`, incluso `exit(0)`;
- un normale return da `int main` non imposta `exit_requested`;
- in caso di errore, `exit_code` è un codice di errore del motore o dell'API piuttosto che un normale codice di uscita dello script.

Usare `vs_interop_session_diagnostic_count` e `vs_interop_session_get_diagnostic` per leggere la diagnostica. Ogni diagnostica ha `message`, `message_id`, `file_label`, `line` e `column`; gli argomenti possono essere letti e formattati con le funzioni degli argomenti diagnostici e `format_diagnostic`. Le viste di stringhe restituite hanno il ciclo di vita documentato per l'operazione di sessione proprietaria.

## Localizzazione

La localizzazione di Interop è mantenuta dal core come un unico stato a livello di processo e le operazioni di localizzazione stesse sono thread-safe. Non è un'impostazione indipendente su ciascuna `vs_interop_session`. Un cambio di lingua influisce sulla diagnostica formattata dal core dopo il cambio, inclusa `vs_interop_session_format_diagnostic`.

| Funzione | Scopo |
| --- | --- |
| `vs_interop_locale_set_language` | Seleziona una lingua caricata da un tag BCP 47 canonico o normalizzabile; restituisce `VS_INTEROP_STATUS_OK` in caso di successo. |
| `vs_interop_locale_get_language` | Restituisce il tag di cultura canonico effettivamente abbinato, come `en-US` o `zh-CN`. |
| `vs_interop_locale_translate` | Restituisce testo tradotto UTF-8 di proprietà del modulo usando i cataloghi di processo caricati; i messaggi inglesi sconosciuti vengono copiati invariati. Liberare con `vs_interop_buffer_destroy`. |
| `vs_interop_locale_get_available_languages` | Restituisce un buffer JSON UTF-8 di proprietà del modulo contenente i tag di cultura canonici attualmente caricati. |
| `vs_interop_locale_load_catalog_directory` | Valida e sostituisce l'intero albero di localizzazione a livello di processo. |
| `vs_interop_locale_merge_catalog_directory` | Valida un albero e lo unisce nei cataloghi attivi; `override_existing != 0` sostituisce gli ID messaggio esistenti. |

La directory deve usare il layout `<culture>/<component>.json` descritto in [Localizzazione della diagnostica](../../../../../VeroScript/Resources/Docs/User/it-IT/localization.md) e deve includere una baseline `en-US` completa. Quando la validazione o il caricamento del catalogo fallisce, `load_catalog_directory` e `merge_catalog_directory` restituiscono `VS_INTEROP_STATUS_ENGINE_ERROR` e scrivono un buffer di errore di proprietà del modulo in `out_error`; argomenti non validi, errori di allocazione ed eccezioni interne usano i rispettivi stati. Rilasciare il buffer di errore e il buffer JSON delle lingue disponibili con `vs_interop_buffer_destroy`. La vista di stringa restituita da `vs_interop_locale_get_language` non è di proprietà dell'adattatore; copiarla quando deve essere conservata.

```c
/* The view(...) helper from the minimal workflow above is reused here. */
int ConfigureLocale(void)
{
	vs_interop_buffer* error = NULL;
	if (vs_interop_locale_load_catalog_directory(
			view("localization"),
			&error) != VS_INTEROP_STATUS_OK)
	{
		if (error != NULL)
		{
			vs_interop_buffer_destroy(error);
		}
		return 1;
	}

	if (vs_interop_locale_set_language(view("zh-CN")) != VS_INTEROP_STATUS_OK)
	{
		return 2;
	}
	return 0;
}
```

`vs_interop_locale_get_available_languages` restituisce un array JSON contenente i tag di cultura canonici attualmente caricati. Un adattatore dovrebbe usare tale array per popolare un selettore di lingua senza scansionare nuovamente il filesystem dell'host.

Gli adattatori dovrebbero verificare che `vs_interop_get_capabilities()` contenga `VS_INTEROP_CAP_LOCALIZATION` prima di chiamare questi export opzionali. I cataloghi possono essere caricati prima della creazione delle sessioni o durante l'esecuzione del processo, ma un host che condivide un processo tra più thread o sessioni dovrebbe definire quando sono consentiti i cambi di lingua in modo che un singolo batch UI non mescoli lingue diverse.

## Configurazione della sessione

`vs_interop_session_apply_config` accetta `vs_interop_config`:

| Campo | Scopo |
| --- | --- |
| `import_paths` | Percorsi ordinari di ricerca dei moduli. |
| `implicit_import_paths` | File importati implicitamente in ogni modulo sorgente; ciò non modifica né riesporta le dichiarazioni del sorgente. |
| `script_args` | Argomenti passati a `main(string[] args)`. |
| `defines` | Macro di tipo oggetto o definizioni di compilazione condizionale. |
| `stdlib_search_paths` | Radici di ricerca della libreria standard. |
| `source_overlays` | Override percorso/sorgente in memoria. |
| `bytecode_cache_directory`, `use_bytecode_cache` | Posizione e interruttore della cache bytecode. |
| `max_call_depth` | Limite di ricorsione/profondità di chiamata per esecuzione; `0` usa l'ambiente o il valore predefinito. |
| `max_instructions` | Numero massimo di istruzioni VM per esecuzione; `0` significa illimitato. |
| `timeout_milliseconds` | Limite di tempo di esecuzione wall-clock; `0` significa illimitato. |
| `execution_backend` | `VM = 0`, `Mixed = 1`, `JIT = 2`. |
| `predefined_macros` | Macro di tipo funzione strutturate con nome, parametri, corpo, nome sorgente e flag variadico. |
| `allow_circular_imports` | Indica se sono consentite le importazioni cicliche; abilitato per impostazione predefinita. |
| `allow_project_wide_access` | Indica se le dichiarazioni non esportate possono essere condivise a livello di progetto; disabilitato per impostazione predefinita. |
| `enable_execution_control` | Installa il token di cancellazione cooperativa; una configurazione riuscita azzera una precedente richiesta di cancellazione. |
| `capability_policy_enabled` | Abilita la policy sugli effetti collaterali della libreria standard. |
| `allowed_script_capabilities` | Maschera di bit di `FILE_READ`, `FILE_WRITE`, `FILE_DELETE`, `ENVIRONMENT_READ`, `ENVIRONMENT_WRITE`, `CONSOLE_INPUT`, `CONSOLE_OUTPUT`, `TASK_SPAWN` e `PROCESS_DIRECTORY_CHANGE`. Usata solo quando la policy è abilitata. `chdir` richiede sia `ENVIRONMENT_WRITE` sia `PROCESS_DIRECTORY_CHANGE`. |

`max_instructions` e `timeout_milliseconds` sono limiti cooperativi per esecuzione; zero disabilita il limite corrispondente. Un limite diverso da zero o `enable_execution_control` richiede controlli cooperativi sulla VM o un percorso JIT controllato idoneo. La modalità Mixed governata usa la VM per impostazione predefinita; impostare `vs_interop_jit_policy.enable_controlled_mixed` solo dopo aver misurato il carico di lavoro di destinazione. La selezione esplicita di JIT è indipendente da tale interruttore. Interrogare il bit `VS_INTEROP_JIT_CAP_CONTROLLED_EXECUTION` del backend selezionato e il contatore `controlled_native_executions` dell'ultima esecuzione; le voci non supportate o con preferenza VM mantengono il fallback sulla VM governata. `vs_interop_session_request_cancel` è thread-safe e richiede la cancellazione di una sessione con controllo dell'esecuzione abilitato. Restituisce `VS_INTEROP_STATUS_INVALID_ARGUMENT` quando il controllo dell'esecuzione non è abilitato e non termina forzatamente un callback nativo già in corso. Mantenere viva la sessione finché la richiesta non ritorna.

Quando `capability_policy_enabled` è diverso da zero, alle funzioni integrate della libreria standard vengono concessi solo i bit in `allowed_script_capabilities`. I callback host sono esterni a questa policy e devono applicare la propria autorizzazione. Verificare `VS_INTEROP_CAP_EXECUTION_GOVERNANCE` prima di dipendere da queste funzionalità opzionali di governance.

`vs_interop_jit_policy` controlla le soglie di hotness del backend misto, il numero massimo di tentativi di compilazione, la capacità della cache e il budget di compilazione eager. `vs_interop_session_get_last_jit_stats` restituisce i contatori più recenti di compilazione, cache, dispatch, fallback, budget-skip, fast-path e `direct_native_calls`. `direct_native_calls` conta le chiamate JIT legate alla generazione che hanno raggiunto un altro ingresso nativo senza passare attraverso il bridge di valori della VM.

### Cache riutilizzabile del codice di sessione

Verificare prima `VS_INTEROP_CAP_SESSION_JIT_CACHE`. Questa funzionalità opzionale espone `vs_interop_jit_cache_limits` e `vs_interop_jit_cache_stats`, insieme alle funzioni di sessione per impostare/ottenere i limiti e ottenere le statistiche. Inizializzare `struct_size` per ogni struttura estensibile fornita o ricevuta. I limiti predefiniti sono 8 MiB di codice nativo e 32 MiB di payload totale conservato; un limite pari a zero disabilita la conservazione per quella risorsa. Questa cache è separata dalla cache bytecode e conserva il codice compilato per chiamate ordinarie idonee di Run, EvalOnce e funzioni. Le sue statistiche sono valori cumulativi stabilizzati del contesto, non misurazioni di memoria live o dell'intero processo. La riconfigurazione o l'invalidazione del contesto cancella il codice conservato, mentre un limite di risorse esegue in sicurezza il fallback all'esecuzione su VM senza alterare la semantica dello script.

Per il riutilizzo, `vs_interop_jit_policy.reuse_session_code` deve essere diverso da zero (valore predefinito). Un budget di policy pari a zero per `max_compile_attempts` o `max_cached_entries` significa illimitato per quel contatore; i limiti di conservazione per codice nativo e payload continuano ad applicarsi.

L'idoneità richiede un backend effettivo non VM e una revisione stabile dei binding. Le sessioni persistenti e hot-reload possono riutilizzare codice legato alla generazione. Le modifiche ai binding nativi, agli intercettori di istanza o ai callback di mutazione invalidano il codice conservato. Il debug, l'inizializzazione conservata e la pulizia limitata usano la VM. L'esecuzione governata può conservare codice controllato compatibile e la sua identità di governance tra le chiamate; non azzera la quota di compilazione del contesto.

### Macro pubbliche e pacchetti

`defines` e `predefined_macros` inizializzano ciascun modulo sorgente. `#define` è privato; `#export define` pubblica la definizione finale del modulo (la grafia legacy `#define_export` viene rifiutata in fase di compilazione nella 0.8.1). Un `import` esplicito attiva le macro pubbliche dopo la sua stringa di percorso; `export import` e `#include` le riesportano anche. `implicit_import_paths` espone solo le dichiarazioni. Queste regole si applicano anche a `source_overlays`. Le macro pubbliche di tipo funzione si espandono nell'ambiente del chiamante e non catturano macro helper private. Origini diverse con lo stesso nome di macro vanno in conflitto; usare `#undef` prima di sostituirne una. Una chiusura ciclica di dipendenze sorgente contenente un qualsiasi `#export define`, inclusa una direttiva inattiva, viene rifiutata indipendentemente da `allow_circular_imports`.

I pacchetti di libreria compilati tramite l'ABI C conservano le macro pubbliche con qualsiasi valore di `strip_debug_info`. Gli export condizionali vengono fissati al momento della build; i define del consumer non li rivalutano. I pacchetti applicativi non trasportano macro pubbliche. Il bytecode usa un identificatore fisso `VSBC` e una versione di formato separata che deve corrispondere esattamente al momento del caricamento; ricompilare dal sorgente i pacchetti e le cache contenenti `VRS\0` / `VRS\1` / `VRS\2` / `VRS\3` / `VRS\4`. L'ABI C pubblica rimane 0.1.2. Ricompilare i backend JIT indipendenti rispetto al core corrente; fingerprint/layout di header incompatibili vengono rifiutati durante il caricamento.

## Tipi e valori

`vs_interop_value_create_array` canonicalizza il tipo elemento e verifica ciascun valore. Uno slot oggetto accetta un oggetto derivato da script che implementa la sua classe base o interfaccia dichiarata, usando i metadati del modulo propri del valore sorgente. Le dichiarazioni dei contenitori rimangono invarianti: ciò non rende `array<Derived>` assegnabile ad `array<Base>` e non aggiunge conversioni numeriche o di contenitori implicite.

`vs_interop_native_type_desc` descrive ricorsivamente tipi di ritorno, parametri e argomenti di tipo dei contenitori per funzioni e membri host. I tipi nativi pubblici includono:

| Categoria | Identificatori di tipo |
| --- | --- |
| Scalari | `VOID`, `BOOL`, `INT32`, `UINT32`, `INT64`, `UINT64`, `FLOAT`, `DOUBLE`, `INT8`, `UINT8`, `INT16`, `UINT16`, `STRING`. |
| Host ed enum | `HOST_OBJECT`, `ENUM`; il campo nome trasporta un tipo host, un nome di enum o una firma di funzione. |
| Contenitori | `ARRAY`, `MAP`, `SET`, `QUEUE`, `STACK`, `ORDERED_MAP`, `DEQUE`, `CHANNEL`, `MULTI_MAP`, `ORDERED_MULTI_MAP`, `PRIORITY_QUEUE`, `MULTI_SET`, `ORDERED_MULTI_SET`. |
| Chiamabile | `FUNCTION`. |

`vs_interop_value_kind` distingue inoltre `OBJECT`, `NATIVE_ARRAY`, `WSTRING`, `FUNCTION` e `HOST_OBJECT`. I valori numerici a larghezza fissa sono tipi distinti: `FLOAT` è binary32, `DOUBLE` è binary64 e `INT8`/`UINT8`/`INT16`/`UINT16` non devono essere compressi in `INT32` o in un `int` C senza segno da un adattatore.

Usare le funzioni accoppiate `vs_interop_value_set_*`/`get_*` per gli scalari. Il testo UTF-8 usa `vs_interop_string_view` delimitato dalla lunghezza; le wide string usano unità di codice UTF-16 più una lunghezza esplicita. I valori possono essere creati, clonati, azzerati e distrutti. `clone` copia la semantica di riferimento del wrapper di valore; non esegue automaticamente una copia profonda del payload di un contenitore o di un oggetto. Usare `vs_interop_value_assign(destination, source)` per copiare un valore di runtime completo in una destinazione scrivibile preservando la semantica di identità di contenitori e oggetti. L'operazione rifiuta le destinazioni prese in prestito in sola lettura.

Array, code, stack, deque, mappe, set e canali hanno operazioni dedicate per creazione, conteggio, lettura, verifica di appartenenza, invio, ricezione e chiusura. Le chiavi di mappe e set supportano i tipi chiave del linguaggio, inclusi interi e stringhe supportati, enum con ambito, valori host e oggetti di classi script. Gli oggetti script vengono confrontati per identità. Un oggetto derivato può essere usato con la propria classe base script come tipo chiave dichiarato. I valori host usano l'identità per impostazione predefinita oppure un protocollo registrato di uguaglianza e hash. Una chiave mancante nella mappa restituisce successo con `out_found == 0` e preserva il valore di output. Per i contenitori con chiavi di tipo struct di script, C Interop supporta `count` e l'enumerazione, mentre la ricerca per chiave (`vs_interop_value_map_get`, `vs_interop_value_set_contains`) e la creazione lato C (`vs_interop_value_create_map*`, `vs_interop_value_create_set*`) restituiscono esplicitamente `VS_INTEROP_STATUS_UNSUPPORTED`. La ricezione da un canale aperto può bloccare. La chiusura di un canale risveglia chi è in attesa.

## Tipi di valore nell'ABI

L'ABI 0.1.2 include i tipi di valore `NULL`, `MULTI_MAP`, `ORDERED_MULTI_MAP`, `PRIORITY_QUEUE`, `MULTI_SET` e `ORDERED_MULTI_SET`. Usare `vs_interop_value_set_null` e `vs_interop_value_is_null` per il `null` dello script; null è un tipo di valore effettivo, non un handle non valido. Le chiamate native tipizzate possono normalizzare un valore oggetto host null al riferimento host nullable dichiarato.

`vs_interop_value_create_sequence` accetta `PRIORITY_QUEUE` oltre ad array, code, stack e deque. Il suo input è in ordine di inserimento arbitrario e la VM lo normalizza secondo la semantica della coda con priorità. Usare `vs_interop_value_create_map_kind` per varianti ordinarie e multi-mappa; le multi-mappe preservano ogni associazione chiave/valore ripetuta, mentre le mappe ordinarie sostituiscono una chiave duplicata. Usare `vs_interop_value_create_set_kind` per varianti ordinarie e multi-set; i multi-set preservano gli elementi duplicati.

`vs_interop_value_set_host_object_ex` aggiunge un callback opzionale `vs_interop_host_object_is_type`. Il callback segnala se un payload è compatibile con un tipo host atteso durante la validazione degli overload o dei tipi. Non deve lanciare eccezioni, conservare la vista presa in prestito del nome del tipo né attraversare il confine ABI con un'eccezione. Il costruttore legacy per oggetti host equivale alla forma estesa senza callback di sottotipo.

## Binding nativi e chiamate

Gli adattatori possono registrare:

- `vs_interop_session_register_native` per una funzione nativa compatta;
- `vs_interop_session_register_host_function` per tipi di ritorno strutturati, parametri, documentazione, nomi di parametri, annotazioni e metadati generici;
- `vs_interop_session_register_host_type`, `vs_interop_session_register_host_member` e `vs_interop_session_register_host_protocol` per enum, struct, classi, costruttori, metodi, proprietà, campi, membri statici, operatori, clonazione, uguaglianza, hashing e factory di sottoclassi.

I flag dei parametri sono flag di bit: `VS_INTEROP_PARAM_REF = 0x01` e `VS_INTEROP_PARAM_CONST_REF = 0x02`. `const ref` deve includere il bit di riferimento. I callback host possono leggere argomenti, accedere ad argomenti mutabili, ottenere `host_this` e la generazione del programma, ed eseguire un'invocazione locale al callback di una funzione script o di un chiamabile conservato tramite `vs_interop_call_context`.

Le chiamate a funzioni script, metodi, costruttori, campi e globali utilizzano:

| Funzionalità | Funzioni rappresentative |
| --- | --- |
| Funzioni libere e metodi | `vs_interop_session_call_function`, `vs_interop_session_call_method`. |
| Bypass dell'intercettore | `vs_interop_session_call_method_bypassing_interceptor`. |
| Query | `vs_interop_session_has_function`, `vs_interop_session_has_method`. |
| Oggetti e membri | `vs_interop_session_construct_object`, `vs_interop_session_get_field`, `vs_interop_session_set_field`, `vs_interop_session_get_global`, `vs_interop_session_set_global`. |
| Chiamabili conservati | `vs_interop_session_retain_callable`, `vs_interop_callable_invoke`, `vs_interop_callable_destroy`, `vs_interop_callable_is_valid`. |

Gli handle degli argomenti devono essere scrivibili perché le chiamate riuscite confermano i valori finali `ref`/`out` in quegli handle. Gli argomenti per valore e `const ref` non vengono riscritti. Gli argomenti vengono validati prima dell'esecuzione dello script, quindi argomenti non validi non possono fallire dopo aver prodotto effetti collaterali nello script. Un valore di sola lettura preso in prestito da un contesto di callback nativo deve essere clonato prima di essere conservato o passato a una chiamata annidata.

## Reflection, intercettazione e punti di estensione

Le sessioni possono esportare due viste JSON:

- `vs_interop_session_export_bindings_json` contiene funzioni, tipi host, membri, metadati dei contenitori, flag dei parametri, nomi dei parametri, documentazione e annotazioni per adattatori IDE, LSP e di analisi statica;
- `vs_interop_session_export_reflection_json` contiene tipi del modulo caricato, campi, metodi, globali e metadati delle dichiarazioni per gli strumenti di runtime.

Un vocabolario di annotazioni descrive i nomi e gli argomenti supportati; le istanze di annotazione descrivono quali dichiarazioni portano effettivamente tali annotazioni. Sono due concetti di dati distinti.

La sessione può anche registrare:

- `vs_interop_session_set_instance_call_interceptor`, che restituisce `UNHANDLED`, `HANDLED` o `FAILED`; `proceed` usa il bersaglio e l'overload già risolti;
- `vs_interop_session_set_mutation_callback` per scritture di campi, aggiunte a contenitori, rimozioni, impostazioni e pulizie, con tipo di oggetto, campo, valore e generazione della mutazione;
- `vs_interop_session_apply_class_defaults` per i valori predefiniti di classe forniti dall'host;
- `vs_interop_session_register_generic_host_type_template` e `vs_interop_session_instantiate_generic_host_type` per tipi valore host creati sincronicamente tramite callback;
- `vs_interop_session_register_type_alias` per alias host trasparenti;
- `vs_interop_session_register_external_serializer`, `vs_interop_session_serialize_object`, `vs_interop_session_deserialize_object` e `vs_interop_session_enumerate_object_references` per codifica esterna, decodifica e attraversamento ricorsivo dei riferimenti.

Un deserializzatore esterno può aggiungere assegnazioni di campi con nome a una transazione temporanea ma non può accedere direttamente allo storage dell'oggetto script. I metadati host sconosciuti nei pacchetti vengono preservati byte per byte.

## Pacchetti e hot reload

<a id="package-container-format"></a>

Un `.vslib` è un'immagine di libreria Core. Un'immagine applicativa Core grezza è il payload compilato all'interno di un contenitore ZIP standard `.vsapp`. Con il supporto Application abilitato, le API dei byte di pacchetto accettano anche normali ZIP applicativi e le build applicative restituiscono contenitori ZIP; senza di esso, le build applicative restituiscono immagini Core grezze. Per opzioni esplicite di ambiente host, firma o protezione, usare l'API di caricamento Application. I byte firmati canonici del pacchetto sono i byte originali del contenitore per un contenitore applicativo conservato, oppure i byte canonici Core per un'immagine grezza. Il parsing non stabilisce la fiducia nel publisher.

Interop può leggere, validare, compilare ed eseguire pacchetti `.vsapp` e `.vslib` in memoria:

- `vs_interop_package_read` esegue la validazione core di formato, versione e struttura;
- `vs_interop_package_get_kind`, `vs_interop_package_get_name`, `vs_interop_package_get_version`, `vs_interop_package_metadata_count` e `vs_interop_package_get_metadata` leggono le informazioni del pacchetto;
- `vs_interop_package_get_canonical_signed_bytes` restituisce byte presi in prestito stabili tra piattaforme; l'host deve verificare le firme prima di attraversare un confine di fiducia;
- `vs_interop_session_load_package` carica un pacchetto applicativo o di libreria;
- `vs_interop_session_reload_package` ricarica in modo transazionale e consuma il modulo solo in caso di successo;
- `vs_interop_session_build_package_file` compila i byte del pacchetto in memoria.

I pacchetti e le cache bytecode prodotti dal precedente layout di sviluppo usano un magic bytecode più vecchio. Ricompilarli dal sorgente prima di caricarli con il runtime corrente; `vs_interop_package_read` rifiuta il vecchio layout.

Abilitare l'hot reload dei sorgenti con `vs_interop_session_set_hot_reload_enabled`. `vs_interop_session_reload` e `vs_interop_session_reload_package` possono preparare una sostituzione per l'inizializzazione alla prossima esecuzione. Se `VS_INTEROP_CAP_RELOAD_STATUS` è impostato, inizializzare `vs_interop_reload_status.struct_size` e interrogare `vs_interop_session_get_reload_status` sul thread creatore. `PENDING` significa che il candidato è in staging e la generazione precedente è ancora confermata. `ROLLED_BACK` ripristina la generazione precedente. `APPLIED_WITH_ERRORS` mantiene il candidato confermato dopo un successivo errore di esecuzione o pulizia. `RESET_REQUIRED` richiede di ripulire la sessione e ricaricare il programma. Se `vs_interop_session_clear` segnala un rollback non stabilizzato, distruggere e ricreare la sessione. Usare `operation_id` per correlare gli snapshot lungo la stabilizzazione.

Globali compatibili, campi e identità degli oggetti possono migrare. Modifiche di tipo incompatibili, canali attivi e closure con cattura possono impedire la migrazione. Rilasciare i valori C proprietari legati al modulo corrente prima di sostituirlo. Gli effetti collaterali nativi sono esterni alla transazione dello script.

## Thread, prestito e distruzione

Gli adattatori devono osservare questi confini:

- creazione della sessione, API ordinarie della sessione e distruzione finale sono confinate al thread creatore;
- la distruzione da un thread errato restituisce `VS_INTEROP_STATUS_WRONG_THREAD` senza consumare l'handle;
- un chiamabile conservato con `owner_thread_only == 0` può essere invocato da un altro thread solo quando l'host serializza ogni accesso alla sessione; la sessione stessa non è comunque thread-safe;
- i callback attivati dall'esecuzione dello script possono provenire dai thread worker della VM e sovrapporsi, quindi i runtime esterni devono acquisire il proprio lock di runtime e sincronizzare lo stato condiviso;
- contesti di callback, viste di stringhe, viste di elementi di contenitori e argomenti di metadati host sono presi in prestito per la durata documentata del callback o dell'operazione; copiare le stringhe o clonare i valori prima di conservarli;
- stringhe, byte e viste di proprietà del modulo non devono essere liberati dall'adattatore; gli oggetti `vs_interop_buffer` di proprietà del modulo vengono rilasciati solo con `vs_interop_buffer_destroy`;
- i callback esterni non devono propagare eccezioni attraverso l'ABI C; salvare l'errore nel contesto e restituire `VS_INTEROP_CALLBACK_ERROR`;
- i cicli di vita di valori, oggetti e contenitori seguono la semantica di riferimento di VeroScript; copiare una struttura C non è un'operazione di copia profonda.

## Negoziazione delle funzionalità e compatibilità

`vs_interop_get_capabilities()` segnala i bit di funzionalità opzionali per pacchetti, hot reload, binding host, JSON dei binding, JSON di reflection, intercettazione di istanze, callback di mutazione, valori contenitore, chiamabili conservati, tipi host generici, serializzazione esterna, diagnostica JIT, localizzazione, primitive numeriche distinte, enumerazione dei contenitori, governance dell'esecuzione, caching riutilizzabile del codice di sessione, selezione esplicita del backend e inizializzazione one-shot. Controllare prima l'ABI, poi le funzionalità prima di chiamare gli export opzionali. La scoperta delle funzionalità non modifica `VS_INTEROP_ABI_VERSION`.

`vs_interop_get_capabilities()` pubblicizza le funzionalità API di processo, inclusa `VS_INTEROP_CAP_JIT_BACKEND_SELECTION`. Il suo risultato globale non imposta `VS_INTEROP_CAP_NATIVE_JIT` né `VS_INTEROP_CAP_NATIVE_TYPED_LOOPS`: non esiste alcun backend implicito. Interrogare `vs_interop_session_get_jit_backend_info` e ispezionare `native_code`, `VS_INTEROP_JIT_CAP_NATIVE_CODE` e `VS_INTEROP_JIT_CAP_NATIVE_TYPED_LOOPS` per il backend di sessione selezionato. La stringa della piattaforma host non stabilisce le capacità native. La struttura `vs_interop_jit_stats` corrente include `cost_model_vm_fallbacks` e `native_typed_loop_executions`.

Le regole di compatibilità non modificano firme esistenti, valori degli enum né layout di strutture pubblicati. I nuovi campi delle strutture vengono accodati e protetti da `struct_size`. Gli adattatori possono registrare `vs_interop_get_runtime_version` e `vs_interop_get_host_platform` per la diagnostica invece di codificare rigidamente i layout di piattaforma.

L'SDK non prescrive policy per Python, C#, Rust, Unreal o AOT e non include quei runtime. Dipende dalla superficie di integrazione pubblica `VeroScriptCpp` senza modificare il core del linguaggio. Per punti di ingresso in memoria sicuri per il browser, vedere [SDK WebAssembly/WASM](../../../../../Extensions/Platform/WebAssembly/Resources/Docs/User/it-IT/index.md). Per il formato del catalogo dei binding a livello di campo, vedere [Binding dell'host](../../../../../Extensions/Language/Cpp/Resources/Docs/User/it-IT/bindings.md).

## Modalità di esecuzione

`VS_INTEROP_RUN_EVAL` mantiene la semantica di valutazione incrementale. `VS_INTEROP_RUN_EVAL_ONCE`, pubblicizzato da `VS_INTEROP_CAP_EVAL_ONCE`, esegue l'inizializzatore del modulo una volta senza invocare `main` e consente al backend JIT selezionato di eseguire l'inizializzazione. `VS_INTEROP_RUN_SCRIPT` invoca inoltre `main`. Impostare la policy di esecuzione separatamente; senza un backend selezionato, Mixed usa la VM e il JIT forzato fallisce prima dell'esecuzione.

In una sessione ordinaria, ogni esecuzione inizializza uno stato pulito; EvalOnce non fa saltare l'inizializzazione alle esecuzioni successive. Le sessioni hot-reload conservano i globali inizializzati. L'inizializzazione conservata usa la VM. L'esecuzione idonea usa il backend selezionato.

## Selezione esplicita del JIT

La policy di esecuzione e la selezione del backend sono separate. Senza un ambiente di moduli installato, il Runtime non fornisce alcun modulo predefinito: mixed usa la VM senza backend selezionato; jit forzato fallisce prima dell'esecuzione. Selezionare un file o una directory di libreria compatibile installata indipendentemente con `vs_interop_session_set_jit_backend` mentre la Session è inattiva sul suo thread proprietario. `vs_interop_session_set_jit_backend(session, (vs_interop_string_view){NULL, 0})` disabilita la selezione. Una sostituzione non riuscita preserva il backend precedente. Usare `vs_interop_session_get_jit_backend` / `vs_interop_session_get_jit_backend_info` per l'identità e le capacità native effettivamente selezionate; `backend-services` da solo è il contratto dei servizi Core. Il debug, l'inizializzazione conservata e la pulizia limitata usano la VM. La modalità Mixed governata usa la VM per impostazione predefinita a meno che non sia abilitato `enable_controlled_mixed`; il JIT esplicito è indipendente da tale interruttore. Le voci controllate idonee possono usare il JIT, mentre le voci non supportate o con preferenza VM ricadono sulla VM mantenendo i controlli. Le regole di scoperta di file/directory e ABI sono descritte nella guida JIT.

Inizializzare il campo `struct_size` della struttura info prima di interrogare. Le sue viste di testo sono prese in prestito dalla factory selezionata; copiarle prima di cambiare selezione del backend o distruggere la Session.

[JIT](../../../../../Modules/Execution/VeroScriptAsmJit/Resources/Docs/User/it-IT/index.md)

## Memoria gestita

API host: `vs_interop_memory_*` / `vs_interop_session_set_memory_limits`. Vedere il riferimento di [`std::memory`](../../../../../VeroScript/Resources/Docs/User/it-IT/standard-library/memory.md) per proprietà, quote, scadenza delle viste e lease.

Rilevare questa estensione additiva con `VS_INTEROP_CAP_MEMORY`; i layout esistenti e la versione ABI restano invariati. Fornire esattamente un contesto: una `session` inattiva sul thread proprietario oppure `call` durante il suo callback nativo. Il rientro sulla sessione restituisce `BUSY`; le operazioni nei callback usano i controlli di governance della VM attiva. Inizializzare `struct_size` per limiti, statistiche e lease. Quote pari a zero sono illimitate. L'applicazione della configurazione, Run e Clear preservano il conteggio per le regioni conservate dall'host.

`from_array` richiede elementi uint8; `to_array` e il `clone` di memoria copiano i byte in modo indipendente. Le query di indirizzo richiedono `VS_INTEROP_SCRIPT_CAP_MEMORY_ADDRESS` quando la policy è abilitata; gli ID oggetto e l'accesso limitato ai byte non lo richiedono. Un lease di scrittura esclude l'accesso concorrente ai byte; tutti i lease impediscono il ridimensionamento e l'invalidazione, e un lease di lettura esclude la mutazione dei byte. Sincronizzare il lavoro nativo prima di rilasciare il token esattamente una volta. Il rilascio è thread-safe e rimane valido dopo la distruzione della sessione. Una registrazione esterna riuscita adotta `owner`; il suo callback viene eseguito una volta sull'ultimo thread che esegue il rilascio. In caso di errore l'host conserva la responsabilità di owner. Mantenere vivi il codice del callback e i dati utente fino al rilascio finale.

## Annotazioni di compilazione e severità diagnostica

Verificare `vs_interop_get_compile_capabilities()` per `VS_INTEROP_COMPILE_CAP_ANNOTATION_PROCESSING`. Gli host C++ nativi creano un servizio opaco con `CreateAnnotationProcessingService` da `VeroScriptInteropAnnotation.h` e un registro congelato, usando l'SDK Core e l'ABI compilatore/STL nativa corrispondenti. Gli host C11 passano solo l'handle opaco. `vs_interop_annotation_service_retain` restituisce un altro handle proprietario; rilasciare ciascuno con `vs_interop_annotation_service_release`. Collegare sul thread creatore inattivo con `vs_interop_session_set_annotation_service`. La sessione copia la configurazione, quindi gli handle del chiamante possono essere rilasciati immediatamente; l'ordinaria ApplyConfig la preserva e NULL la cancella esplicitamente. Le modifiche alla configurazione dai callback di compilazione o di rilascio del servizio vengono rifiutate. Mantenere vivi il codice nativo e i dati dei callback finché tutti gli handle e le sessioni collegate non rilasciano il servizio. Gli handle sono locali al processo e non possono essere serializzati.

Il layout diagnostico esistente e l'ABI C 0.1.2 rimangono stabili. Interrogare la severità con `vs_interop_session_get_diagnostic_severity`: `VS_INTEROP_DIAGNOSTIC_SEVERITY_ERROR`, `WARNING`, `INFORMATION` e `HINT` usano rispettivamente i valori 0, 1, 2 e 3 con lo stesso prefisso. Query non valide o da thread estraneo lasciano invariato l'output. Le note possono accompagnare una compilazione riuscita; usare lo stato del risultato e il flag success. Il testo dell'ultimo errore seleziona l'errore primario quando le note precedono un fallimento.

## variant

<a id="exported-value-lifetime"></a>

I valori esportati di proprietà dello script vengono registrati come radici di sessione. Leggerli e usarli sul thread creatore. Il rilascio di un wrapper su un altro thread accoda la pulizia per un safe point del proprietario. Rilasciare tutti gli snapshot proprietari prima di sostituire/ricaricare/ripulire un modulo; la chiusura della sessione invalida i wrapper dipendenti dal modulo ed esegue la pulizia del linguaggio. I box primitivi indipendenti restano utilizzabili dopo la chiusura. Non viene eseguita alcuna mappatura implicita da object/dynamic di C# o da oggetti Python arbitrari.

`VS_INTEROP_VALUE_VARIANT = 33`; `VS_INTEROP_NATIVE_VARIANT = 29`; `VS_INTEROP_CAP_VARIANT = 0x01000000`.

```c
vs_interop_value_set_variant_empty(box);
vs_interop_value_set_variant(session, box, type_name, payload);
vs_interop_variant_has_value(box, &present);
vs_interop_variant_get_type_name(box, &type_name);
vs_interop_variant_get(box, output);
```

Una destinazione variant nota incapsula implicitamente un valore concreto. La lettura usa cast<T> o try_cast<T> espliciti; variant_is<T> verifica il tipo memorizzato esatto senza conversione. optional<T> e try_cast<T> sono builtin di Core e non richiedono l'importazione di core.vs. cast<T> su un variant vuoto fallisce; try_cast<T> su un variant vuoto o in caso di normale mancata corrispondenza di conversione restituisce un optional vuoto. Errori di copia, cancellazione e limiti rimangono errori.

I valori restano HOST_OBJECT; numeric_kind verifica 0 altro/non disponibile, 1 bigint, 2 rational e restituisce 0 per valori di proprietà dello script chiusi o su thread estraneo. Controllare VS_INTEROP_CAP_NUMERICS. numeric_parse/to_text/convert accettano esattamente un contesto: una sessione inattiva sul thread proprietario oppure il contesto di chiamata nativa attivo preso in prestito. Il testo ha una lunghezza UTF-8 esplicita; to_text scrive un valore stringa. convert ha come destinazione i tag VS_INTEROP_NATIVE_* per interi a larghezza fissa/float/double, exact_float è 0 o 1 e gli errori preservano gli output. Inizializzare numeric_limits.struct_size e reserved=0; campi pari a zero selezionano i valori predefiniti finiti di Core, non un tetto all'heap di processo.

`vs_interop_session_set_numeric_limits`
`vs_interop_value_numeric_kind`
`vs_interop_numeric_parse`
`vs_interop_numeric_to_text`
`vs_interop_numeric_convert`

## Proprietà dei valori dipendenti dal modulo

<a id="value-domain-confinement"></a>

Possedere un handle di valore non scollega il payload dalla sua sessione. Oggetti script, funzioni e contenitori con slot di valori di modulo sono confinati al thread creatore della sessione e diventano non disponibili quando questa si chiude, anche se il contenitore è vuoto. Una mappa il cui tipo chiave è una classe script o un set il cui tipo elemento è una classe script segue la stessa regola. I contenitori creati in C si associano al primo utilizzo da parte di una sessione. Alias e cloni preservano la proprietà. I callback dei worker VM possono esportare solo valori proprietari indipendenti. Ciò esclude contenitori con chiavi di oggetti script o slot variant/funzione, inclusi i contenitori vuoti. Rilasciare gli handle proprietari dopo l'uso, anche dopo la chiusura della sessione.

Per mappe e set, incluse le varianti ordinate e multi, una chiave oggetto script attiva viene confrontata per identità. Il tipo chiave dichiarato o il tipo elemento del set deve essere la classe script dell'oggetto o una delle sue classi base script. Ad esempio, due istanze della stessa classe con campi identici sono chiavi distinte.

## Argomenti di selezione del backend di sessione

`vs_interop_session_set_vm_backend` / `vs_interop_session_set_jit_backend`

Questi setter della Session accettano un file/directory compatibile oppure un ID backend installato quando l'ambiente di moduli fornito mette a disposizione il proprio resolver. `auto` richiede i candidati dell'ambiente; per la VM può usare il fallback del prodotto conservato. `none` o una stringa nativa vuota disabilita la selezione; `{NULL, 0}` corrisponde a tale richiesta vuota. Su una nuova sessione, omettere un'impostazione di backend consente la selezione dell'ambiente; è diverso dal cancellare esplicitamente quell'impostazione. Quando si riconfigura una sessione esistente, omettere la selezione VM preserva il suo dominio di esecuzione. Una selezione esplicita non riuscita preserva il backend precedente. Impostare sul thread creatore inattivo; le modifiche alla VM devono precedere l'esecuzione perché il dominio rimane congelato dopo Clear/reload. La selezione del JIT rimane indipendente dalla policy di esecuzione VM/Mixed/JIT.

Le regole unificate di selezione automatica, esplicita e disabilitata sono documentate in [Selezione del backend di servizio](../../../../../VeroScript/Resources/Docs/User/it-IT/introduction.md#backend-selection).

`VS_INTEROP_VM_CAP_COROUTINE` in `vs_interop_session_get_vm_backend_info` descrive il backend VM selezionato. Le chiamate di sessione C rimangono sincrone. Usare l'[API Session C++](../../../../../Extensions/Language/Cpp/Resources/Docs/User/it-IT/embedding.md#host-driven-coroutines) per guidare una coroutine riprendibile.

<a id="host-memory-ownership"></a>

## Proprietà condivisa della memoria host

Creare buffer, viste limitate e snapshot di byte tramite l'API di memoria della Session. Usare il thread proprietario della Session mentre è inattiva; all'interno di un callback nativo registrato, usare il relativo contesto di memoria attivo. Un handle di valore copiato non trasferisce il proprio dominio di accesso alla memoria.

Impostare i limiti prima di allocare. Zero significa illimitato. Il limite per buffer si applica alla capacità; il limite conservato include capacità proprietaria e byte esterni, inclusi i picchi di crescita. Ridurre i limiti al di sotto dell'uso conservato fallisce senza modificare la configurazione. Run, Clear e reload non rilasciano le regioni conservate dall'host né azzerano il loro conteggio. Queste sono quote di archiviazione in byte, non un limite completo dell'heap né una sandbox.

Un lease di scrittura esclude l'accesso concorrente ai byte; tutti i lease impediscono il ridimensionamento e l'invalidazione, e i lease di lettura escludono le scritture. Completare il lavoro nativo prima di rilasciare un lease. Il rilascio di un lease può essere eseguito su un altro thread e rimane valido dopo la distruzione della Session, ma nuove operazioni non possono usare una Session distrutta. La registrazione esterna conserva il proprietario finché non viene rilasciato l'ultimo alias o lease; l'invalidazione fa scadere ogni alias. Le osservazioni di indirizzi grezzi non preservano la proprietà.

Gli ID oggetto preservano l'identità uint64 e non estendono il ciclo di vita dell'oggetto. Le query di indirizzo richiedono la funzionalità host di indirizzo di memoria quando la policy è abilitata. Interrogare gli argomenti per riferimento originali solo durante il relativo callback nativo; le copie per valore non hanno un indirizzo di riferimento originale. Mantenere tutti i contesti di callback entro l'ambito del proprio callback.

<!-- docs-navigation -->

---

[Documentazione utente](index.md) · [VeroScript](../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)