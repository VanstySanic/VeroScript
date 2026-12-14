# Indice degli esempi

I file di esempio validano il comportamento del linguaggio e del runtime e forniscono riferimenti eseguibili per la documentazione; non costituiscono la specifica delle API. Per firme, condizioni di errore e requisiti di compatibilità, consulta i riferimenti del linguaggio, della libreria standard e della toolchain. Gli esempi sono distribuiti tramite Resources o disponibili dal repository dei sorgenti; sostituisci i nomi file elencati di seguito con le loro posizioni effettive quando li esegui.

Esegui un esempio:

```powershell
veroscript hello.vs
veroscript --check reflection.vs
```

## Backend di esecuzione, risorse e permessi

Con un ambiente di moduli installato, omettere `--jit-backend` eredita la scelta JIT dell'ambiente; una scelta non impostata usa `auto` per impostazione predefinita. Senza un backend utilizzabile selezionato automaticamente, la policy predefinita `mixed` utilizza la VM. Per fissare manualmente un file o una directory di backend compatibile:

```powershell
veroscript --jit-backend="/absolute/path/to/backend" --backend=jit integer_aliases.vs
```

Sostituisci il percorso con l'installazione del tuo backend. Usa `--stdlib-path` per una directory della libreria standard esterna al layout delle risorse del runtime. Gli host embedded forniscono i moduli o le risorse sorgente virtuali e catturano l'output esplicitamente.

Inizia l'integrazione embedded/mobile con `portable_basics.vs`: importa `numeric.vs`, verifica una lambda con cattura per valore e stampa `portable basics: 42`. Richiede solo il permesso di output. `runtime_utilities.vs` richiede il permesso di lettura file per `std::filesystem::cwd()`, `script_tool.vs` richiede il permesso di lettura dell'ambiente e `concurrent_demo.vs` richiede il permesso di creazione task e worker VM isolati. Un'attesa di task a tempo zero può restituire un risultato già completato dal worker; consumalo una sola volta. `path_helpers.vs` e `windows_path_text.vs` manipolano testo e non accedono ai file. Esegui gli script su un thread worker dell'applicazione entro il budget di esecuzione configurato dall'host.

La guida mobile C# contiene un esempio MAUI; la guida mobile Python contiene uno script di accettazione per CPython embedded. Compilazione mobile, integrazione dell'applicazione e accettazione su dispositivo rimangono separate dai test degli script desktop.

## Come leggere gli esempi

Scegli un argomento, leggi il commento del file e il riferimento collegato, poi modifica gli input ed esegui nuovamente l'esempio. `int main()` riporta un codice di uscita del processo; `int main(string[] args)` riceve anche gli argomenti dello script. `void main()` è supportato quando non è necessario alcun valore di ritorno.

## Per iniziare e funzionalità combinate

| Esempio | Argomento principale |
| --- | --- |
| `hello.vs` | Script minimale, `main` e output. |
| `portable_basics.vs` | Import esplicito di numeric, array, lambda con cattura per valore e output verificato, con permessi di solo output. |
| `argv_echo.vs` | `int main(string[] args)` e argomenti della riga di comando. |
| `object_basics.vs` | Metodi di struct, istanza dichiarata con il proprio tipo e riferimenti a classi nullable. |
| `language_features.vs` | Vincoli, boxing, overload, valori predefiniti e parametri variadici. |
| `fib.vs` | Funzioni ricorsive e flusso di controllo condizionale. |
| `goto_demo.vs` | `goto` ed etichette. |
| `exceptions.vs` | Eccezioni tipizzate, gestori catch-all, rilancio e `finally`. |

## Valori, array, contenitori e riferimenti

| Esempio | Argomento principale |
| --- | --- |
| `arrays.vs` | Array nativi e accesso agli array. |
| `dynamic_array.vs` | Array dinamici. |
| `brace_initialization.vs` | Inizializzazione con parentesi graffe. |
| `integer_aliases.vs` | Alias di interi e tipi espliciti. |
| `numeric_primitives.vs` | Distinzione tra `float` e `double`, suffissi numerici, letterali in virgola mobile con punto iniziale e interi a 8/16/32/64 bit. |
| `numerics.vs` | `std::bigint` a precisione arbitraria, `std::rational` esatto, `std::numeric::pow`/`divmod` e parsing sicuro. |
| `pair_map.vs` | `pair`, viste delle voci di mappa, destrutturazione e prime scritture di valori struct e weak. |
| `multimap.vs` | Multi-mappe. |
| `multiset.vs` | Multi-insiemi ed elementi duplicati. |
| `priority_queue.vs` | Code di priorità. |
| `ref_foreach.vs` | Variabili di riferimento e iterazione su intervalli. |
| `reference_returns.vs` | Alias di riferimento, valori di ritorno per riferimento e riassociazione di slot handle di classe. |

## Tipi, generici e valori chiamabili

| Esempio | Argomento principale |
| --- | --- |
| `operators.vs` | Argomenti per riferimento degli operatori, riferimenti di indice scrivibili/const, riferimenti di assegnazione e snapshot postfissi. |
| `definite_assignment.vs` | Inizializzazione locale differita attraverso i rami, potatura di condizioni costanti e prima inizializzazione di struct vs assegnazione per copia. |
| `generic_type_aliases.vs` | `template<T> using` generico e `template<T> typedef Type Alias;` con valori predefiniti e deduzione. |
| `two_level_const.vs` | Handle `const` a due livelli, `null`, `shared<T>`/`handle<T>` espliciti, `get()`, forwarding, `weak<const C>::lock()` e `const_cast<T>`. |
| `parameter_annotations.vs` | Annotazioni prefisse per membri di enum e parametri chiamabili con reflection. |
| `static_members.vs` | Membri statici e inizializzazione. |
| `default_delete.vs` | Membri speciali predefiniti ed eliminati. |
| `default_special_members.vs` | Costruttore, costruzione per copia, assegnazione per copia predefiniti esplicitamente e uguaglianza `==`/`!=` opt-in. |
| `nested_types.vs` | Struct annidate, tipi generici annidati, enum annidati, alias di tipo e tipi membro privati. |
| `local_types.vs` | Tipi locali a funzione e blocco, parametri di tipo racchiusi, shadowing e `type<T>().is_local()`. |
| `constructor_initializers.vs` | Liste di inizializzatori del costruttore, campi `const` e ordine di inizializzazione. |
| `friend_access.vs` | Regole di accesso `friend`. |
| `handle_struct.vs` | Identità condivisa di struct con `shared<T>` / `handle<T>`, costruzione per copia e scadenza di `weak`. |
| `pure_virtual_out_of_class.vs` | Definizioni fuori classe e sintassi virtuale pura. |
| `template_prefix.vs` | Sintassi con prefisso nelle definizioni di membri template. |
| `method_templates.vs` | Parametri propri di metodo e riferimenti chiamabili. |
| `value_template_parameters.vs` | Parametri di valore controllati, policy enum ed estensioni di array fisse. |
| `constexpr.vs` | Valori scalari a tempo di compilazione, funzioni pure e chiamate a runtime. |
| `template_methods_main.vs` (con `template_methods_decl.vs`, `template_methods_impl.vs`) | Dichiarazioni e definizioni di metodi template tra più file; i file di supporto sono solo per l'importazione. |
| `generic_constraints.vs` | Vincoli generici e `where`. |
| `type_traits.vs` | [Type traits a tempo di compilazione](standard-library/traits.md) (`std::traits`), pack variadici ed espressioni fold, inizializzatori designati, `decltype`, lambda generiche, inizializzatori `if` e structured binding. |
| `lambda.vs` | Lambda, catture per valore/riferimento inizializzate, contatori mutabili condivisi e variabili statiche locali al primo raggiungimento. |
| `delegates.vs` | `std::delegate` / `std::multicast_delegate`, membri in minuscolo, catture, riassociazione e snapshot di broadcast. |
| `delegate_functions.vs` | Delegati di funzioni con nome, da zero a tre argomenti; VM e AOT C++/C#/Python. |
| `reflection.vs` | Reflection di tipi, campi, metodi, metadati di dichiarazione e campi `mutable`. |
| `reflection_executable.vs` | Letture/scritture tipizzate di campi, chiamate di istanza/statiche/interfaccia predefinita, argomenti/ritorni per riferimento e isolamento degli argomenti per valore. |

## Moduli, preprocessamento e pacchetti

| Esempio | Argomento principale |
| --- | --- |
| `include_alias.vs` | Alias di include/import. |
| `alias_exports.vs`, `alias_reexports.vs` (con `alias_exports_module.vs`, `alias_exports_facade.vs`) | `export using` / `export typedef` tra più file, ricerca nei namespace e riesportazione tramite facade; i file modulo/facade di supporto sono solo per l'importazione. |
| `macro_scope.vs` e `macro_scope_module.vs` | Esegui lo script di ingresso per verificare l'isolamento privato di `#define`; il secondo file è solo per l'importazione. |
| `macro_exports.vs`, `macro_exports_module.vs`, `macro_exports_facade.vs` | Macro pubbliche oggetto/funzione/variadiche, riesportazione tramite facade e isolamento privato; esegui `macro_exports.vs`. |
| `macro_implicit.vs` | Macro pubbliche implicite senza un `import` nel consumer; esegui `veroscript --implicit-import macro_exports_facade.vs macro_implicit.vs`. |
| `reexport_facade.vs` | Una facade di riesportazione di moduli. |
| `reexport_main.vs` | Riesportazione di dichiarazioni da un modulo di ingresso. |
| `preprocessor.vs` | Condizioni e macro del preprocessore. |
| `package/package_library.vs` | Sorgente di libreria pacchetto. |
| `package/package_app.vs` | Punto di ingresso di applicazione pacchetto. |
| Note sull'esempio di pacchetto | Layout e comandi dell'esempio di pacchetto. |

## Libreria standard, runtime e strumenti

| Esempio | Argomento principale |
| --- | --- |
| `memory_operations.vs` | Identità di riferimento, buffer binari, ordine dei byte, viste condivise e copie indipendenti. |
| `formatting.vs` | `print`, `printf`, `format` e `formatf`. |
| `path_helpers.vs` | Libreria standard per i percorsi. |
| `standard_library_algorithms.vs` | Algoritmi generici, intervalli casuali deterministici e mescolamento riproducibile. |
| `standard_namespace.vs` | Scritture `std::` consigliate, binding `const` a due livelli e conversioni esplicite. |
| `windows_path_text.vs` | Testo di percorso in stile Windows su qualsiasi piattaforma; nessun accesso al filesystem. |
| `runtime_utilities.vs` | `range`, directory corrente e utilità temporali. |
| `concurrent_demo.vs` | Canali, task chiamabili con funzioni, metodi statici e lambda, e cancellazione cooperativa. |
| `script_tool.vs` | Argomenti dello strumento script, variabili d'ambiente, stringhe, asserzioni e stato di uscita. |
| `attribute_demo.vs`, `attribute_functions.vs`, `attribute_methods.vs`, `attribute_weak.vs` | [Attributi e metodi chiamabili](standard-library/attribute.md): `std::attribute<T>`, binding di funzioni/metodi e riferimenti deboli. |
| `console_demo.vs` | Controlli terminale `std::console`. |
| `i18n_demo.vs` | [Internazionalizzazione delle applicazioni — std::i18n](standard-library/i18n.md) (con cataloghi in `VeroScript/Resources/Examples/I18n/`). |
| `standard_library_foundation.vs` | Helper di runtime e convenzioni principali di [Fondamenti della libreria standard](standard-library/foundation.md). |
| `variant.vs` | Contenitori di valori dinamici [variant — Contenitore dinamico di valori](standard-library/variant.md) (`veroscript variant.vs`). |

## Campioni di configurazione host e binding

| File | Argomento principale |
| --- | --- |
| `workspace.analysis.sample.json` | Configurazione di analisi del server del linguaggio. |
| `bindings.sample.json` | Catalogo minimale di binding host. |

Passa il contenuto di `workspace.analysis.sample.json` come `initializationOptions.veroscript` o `workspace/didChangeConfiguration.settings.veroscript`, oppure applica le corrispondenti impostazioni IDE. Il server del linguaggio non carica automaticamente questo file. Imposta `bindingCatalogPaths` sulla posizione effettiva del catalogo; usa percorsi assoluti quando inoltri direttamente le impostazioni.

Usa le [note della directory degli esempi](../../../Scripts/examples/README.md) per le convenzioni complete degli esempi. Usa il [riferimento del linguaggio](language-reference/index.md) per le regole del linguaggio, il [riferimento della libreria standard](standard-library/index.md) per le firme e il [riferimento CLI](../../../../../VeroScriptCli/Resources/Docs/User/it-IT/index.md) per le opzioni.

<!-- docs-navigation -->

---

[Documentazione utente](index.md) · [VeroScript](../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../en-US/examples.md) · [de-DE](../de-DE/examples.md) · [es-ES](../es-ES/examples.md) · [fr-FR](../fr-FR/examples.md) · [it-IT](examples.md) · [ja-JP](../ja-JP/examples.md) · [ko-KR](../ko-KR/examples.md) · [pt-BR](../pt-BR/examples.md) · [ru-RU](../ru-RU/examples.md) · [zh-CN](../zh-CN/examples.md) · [zh-TW](../zh-TW/examples.md)
