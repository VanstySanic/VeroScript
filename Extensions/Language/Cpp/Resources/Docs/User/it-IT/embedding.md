# Embedding C++

VeroScript può essere incorporato in un host C++. Gli host utilizzano comunemente `VeroScriptEngine` per controlli o esecuzioni singole e `VeroScriptSession` per moduli a lunga durata, binding, stato runtime e hot reload.

## Selezionare una VM esplicitamente

Il Core non fornisce un interprete implicito. Gli esempi seguenti utilizzano la VM bytecode statica distribuita separatamente: individuare entrambi i pacchetti SDK, collegare entrambi i target e configurare esplicitamente ciascuna configurazione di engine o Session. Il solo collegamento non seleziona alcun backend.

```cmake
find_package(VeroScriptCpp 0.8.1 EXACT CONFIG REQUIRED COMPONENTS Runtime)
find_package(VeroScriptBytecodeVm 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE
	VeroScript::VeroScriptCpp VeroScript::VeroScriptBytecodeVm)
```

Per il caricamento dinamico, impostare `FEngineConfig::VmBackendPath` o chiamare `Session::SetVmBackendPath`, usando il file o la directory della VM distribuita. Una factory e un percorso si escludono a vicenda. La selezione del backend rimane fissata dopo l'inizio dell'esecuzione; `Clear()` non la sblocca. Gli script di compilazione ereditano la VM selezionata a meno che `ScriptCompileExtensions` non specifichi una propria factory o un proprio percorso. La compilazione ordinaria senza script di compilazione non richiede alcuna VM.

Per una Session esistente, un `FEngineConfig` privo sia di factory sia di percorso VM preserva la selezione corrente. Impostare `bClearVmBackend=true` per richiedere una rimozione esplicita prima che il dominio venga congelato; factory, percorso e clear si escludono a vicenda. `Clear()` reimposta il programma caricato, mentre il dominio VM rimane congelato dopo l'esecuzione. Utilizzare una nuova Session per cambiare l'interprete dopo quel punto.

## Entry point di alto livello dell'engine

Includere l'header pubblico `VeroScriptEngine.h` fornito dall'SDK. `VeroScriptEngine` offre entry point per buffer sorgente e per file:

- `CheckSource` / `CheckFile` eseguono il controllo lessicale, sintattico e semantico;
- `RunSource` / `RunFile` caricano ed eseguono uno script.

Questi entry point possono ricevere percorsi di import, argomenti dello script, definizioni, percorsi di ricerca della libreria standard, directory per la cache bytecode, backend di esecuzione e cataloghi di binding.

`FEngineConfig` espone inoltre macro predefinite strutturate, percorsi di import impliciti, overlay sorgente in memoria, profondità massima di chiamata, interruttori per import circolari e accesso a livello di progetto e un flusso di input. `RunFile` embedded ha la cache bytecode disabilitata per default; abilitarla esplicitamente con `bUseBytecodeCache` e `BytecodeCacheDirectory` quando opportuno. Il backend di esecuzione è `Vm`, `Mixed` o `Jit`, con valore predefinito `Mixed`.

Le cache bytecode includono le identità dell'implementazione Core e dell'API pubblica. La modifica del codice Core invalida le cache esistenti anche quando le versioni del prodotto e del bytecode restano invariate; esecuzioni ripetute della stessa build le riutilizzano.

`ExecutionLimits.MaxInstructions` e `ExecutionLimits.TimeoutMilliseconds` sono limiti cooperativi per singola esecuzione; zero significa illimitato. `ExecutionControl` accetta un `FExecutionControl` condiviso; chiamare `RequestCancel()` da un altro thread per richiedere l'annullamento. Il Core applica gli stessi controlli su istruzioni, annullamento e permessi per l'esecuzione interpretata e per quella nativa supportata. L'esecuzione `Mixed` governata usa la VM per default; una Session può abilitare l'esecuzione nativa dinamica con `SetJitPolicy` e `FJitPolicy::bEnableControlledMixed=true`. La modalità `Jit` esplicita e un programma Core AOT statico selezionato sono indipendenti da tale interruttore. Il codice privo delle capacità di governance richieste ricade sulla VM prima dell'ingresso. Un callback nativo già in esecuzione non viene interrotto forzatamente. Il token di controllo non si reimposta automaticamente; chiamare `Reset()` prima di riutilizzarlo.

`Capabilities` controlla gli effetti collaterali della libreria standard. I suoi flag coprono lettura/scrittura/eliminazione di file, lettura/scrittura dell'ambiente, input/output su console e avvio di task. Il valore predefinito li consente tutti; le restrizioni si applicano solo ai builtin, quindi l'host rimane responsabile dell'autorizzazione all'interno dei callback registrati. `bAllowProcessDirectoryChange` nega separatamente a `chdir` di modificare la directory di lavoro del processo host; `chdir` richiede inoltre il permesso di scrittura sull'ambiente.

Gli entry point restituiscono `FRunResult`. `bSuccess` segnala la compilazione/esecuzione regolare; un `int main` riuscito o `exit(n)` può comunque produrre un `ExitCode` diverso da zero. `bExitRequested` viene impostato solo da un `exit(n)` esplicito, incluso `exit(0)`; un normale ritorno da `int main` non lo imposta. Leggere `Error` e `Diagnostics` per i dettagli degli errori.

Quando un callback nativo invoca codice script tramite `FNativeCallContext::ScriptInvoker`, controllare `TryGetRequestedExitCode` prima di usare il risultato o proseguire nel callback. Un'invocazione riuscita può richiedere `exit(0)` o un altro codice di uscita senza produrre un valore di ritorno. Uscire dal callback e lasciare che l'esecuzione contenitrice segnali l'uscita in `FRunResult`.

```cpp
#include "VeroScriptBytecodeVmAssembly.h"
#include "VeroScriptEngine.h"

#include <iostream>

int main()
{
	VeroScript::FStreamEngineHost host(std::cout, std::cerr);
	VeroScript::FEngineConfig config;
	VeroScript::BytecodeVm::Configure(config);
	config.ExecutionBackend = VeroScript::EExecutionBackend::Mixed;
	config.ScriptArgs = {"alpha", "beta"};

	const VeroScript::FRunResult result = VeroScript::VeroScriptEngine::RunFile(
		"main.vs",
		host,
		config);

	if (!result.bSuccess)
	{
		return result.ExitCode;
	}
	return result.ExitCode;
}
```

`ERunMode` è indipendente dal backend: `Eval` usa il percorso di inizializzazione incrementale/REPL, `EvalOnce` valuta il sorgente una sola volta e `Script` invoca `main` dopo il caricamento. Le esecuzioni con debugger, gli intervalli di inizializzazione trattenuti e la pulizia delimitata utilizzano il percorso VM; le funzioni persistenti ordinarie possono utilizzare il JIT selezionato.

## Debugger VM embedded

`VeroScriptDebugger` è il debugger sincrono in-process per gli host che possiedono direttamente una `VeroScriptVm`. È separato da DAP: non apre connessioni di rete né codifica JSON. Includere `VeroScriptCompile.h`, `VeroScriptDebugger.h` e `VeroScriptVm.h`, compilare un buffer sorgente o un file in un `FBytecodeModule`, collegare un debugger non proprietario con `SetDebugger` ed eseguire il modulo.

Per usare l'interprete bytecode, includere `VeroScriptBytecodeVmAssembly.h` e chiamare `VeroScript::BytecodeVm::Configure(vm)` prima dell'esecuzione.

```cpp
#include "VeroScriptCompile.h"
#include "VeroScriptDebugger.h"
#include "VeroScriptVm.h"
#include "VeroScriptBytecodeVmAssembly.h"

#include <iostream>
#include <sstream>

int main()
{
	VeroScript::FCompileResult compiled =
		VeroScript::VeroScriptCompile::CompileFile("main.vs");
	if (!compiled.bSuccess || !compiled.Module)
	{
		return 1;
	}

	std::ostringstream output;
	std::ostringstream errors;
	VeroScript::VeroScriptVm vm(output, std::cin, errors);
	VeroScript::BytecodeVm::Configure(vm);
	VeroScript::VeroScriptDebugger debugger;
	debugger.SetBreakpoint("main.vs", 4);
	debugger.SetStopCallback(
		[](VeroScript::VeroScriptDebugger& active,
			VeroScript::EDebugStopReason reason)
		{
			if (reason == VeroScript::EDebugStopReason::Breakpoint)
			{
				const auto frames = active.GetStackTrace();
				const auto locals = active.GetLocals();
				(void)frames;
				(void)locals;
			}
			active.SetRunMode(VeroScript::EDebugRunMode::Continue);
		});

	vm.SetDebugger(&debugger);
	const bool ok = vm.Execute(
		*compiled.Module,
		VeroScript::ERunMode::Script);
	vm.SetDebugger(nullptr);
	return ok ? vm.GetProcessExitCode() : 1;
}
```

`SetBreakpoint` utilizza numeri di riga sorgente a base 1. Un'etichetta file vuota corrisponde a qualsiasi file; un'etichetta non vuota corrisponde all'etichetta completa o al suo nome base. Un breakpoint condizionale valuta la propria espressione nel frame superiore. Errori di valutazione e condizioni false saltano l'arresto; valori booleani, numeri diversi da zero e altri risultati non vuoti vengono considerati veri.

Il callback di arresto viene eseguito in modo sincrono mentre la VM è in pausa. Usare `GetStackTrace`, `GetLocals` e `GetChildren` per ispezionare lo stato. `Evaluate` è di sola lettura e valuta nel frame selezionato; usare `SetLocal` o `SetChild` per scrivere un valore tramite una variabile del debugger. Continuare l'esecuzione, oppure scegliere `StepIn`, `StepOver` o `StepOut`, chiamando `SetRunMode` dal callback. Se il callback non sceglie una modalità, rimane in vigore la modalità corrente.

`RequestPause()` è una richiesta cooperativa thread-safe osservata nei safe point della VM e segnalata come `EDebugStopReason::Pause`. Non interrompe forzatamente un callback nativo. Chiamare `ResetPauseRequest()` prima di riutilizzare un debugger quando una precedente richiesta di pausa potrebbe essere ancora pendente. `SetDebugger` non trasferisce la proprietà: il debugger deve sopravvivere all'esecuzione della VM e la VM deve sopravvivere a qualsiasi callback che la utilizzi. Il collegamento di un debugger forza il backend di esecuzione effettivo su `Vm` e invalida la cache JIT.

Per l'integrazione asincrona con gli editor, usare `VeroScriptDebugSession` o gli adattatori DAP descritti in [Tooling](../../../../../../../VeroScriptTooling/Resources/Docs/User/it-IT/index.md) e [Debug](../../../../../../../VeroScriptTooling/Resources/Docs/User/it-IT/debugging.md).

## Debug di una Session esistente

[Debug di una Session esistente](session-debugging.md). `SetDebugBridge`, `ISessionDebugBridge`, `SetDebugBridge(nullptr)`.

## Localizzazione delle diagnostiche

Gli entry point dell'engine inizializzano automaticamente la localizzazione del core. Preferiscono `VERO_LOCALIZATION_DIR`, quindi utilizzano l'ordine di ricerca di distribuzione descritto in [Localizzazione delle diagnostiche](../../../../../../../VeroScript/Resources/Docs/User/it-IT/localization.md) e selezionano una lingua da `VERO_LANG` o dalla lingua dell'interfaccia di sistema. Un host non necessita di una chiamata di inizializzazione aggiuntiva solo per ricevere diagnostiche in inglese.

Per il controllo esplicito dei cataloghi e della lingua, usare direttamente `VeroScript::Locale`:

```cpp
#include "VeroScriptLocale.h"

#include <iostream>
#include <string>

int main()
{
	std::string error;
	if (!VeroScript::Locale::LoadCatalogDirectory("localization", &error))
	{
		std::cerr << error << '\n';
		return 1;
	}

	if (!VeroScript::Locale::TrySetLanguageFromTag("zh-CN"))
	{
		return 2;
	}

	const std::string language = VeroScript::Locale::GetLanguageTag();
	std::cout << language << '\n';
	return 0;
}
```

`LoadCatalogDirectory` sostituisce l'albero dei cataloghi a livello di processo. Una libreria o una radice di libreria standard può usare `MergeCatalogDirectory` per aggiungere un albero fratello `localization/`; gli ID di messaggio esistenti vengono preservati a meno che non sia richiesta la sovrascrittura. Le operazioni del core su lingua e cataloghi sono thread-safe, ma `VeroScriptSession` stessa non è internamente thread-safe. Gli host dovrebbero definire quando sono consentiti i cambi di lingua affinché i processi condivisi non riscrivano la lingua di visualizzazione nel mezzo di una richiesta. Vedere [Localizzazione delle diagnostiche](../../../../../../../VeroScript/Resources/Docs/User/it-IT/localization.md) per ID di messaggio, segnaposto e regole di fallback in inglese.

## Sessioni a lunga durata

`VeroScriptSession` è progettata per editor, giochi o strumenti host che gestiscono script attraverso più esecuzioni. Una sessione può:

- caricare, eseguire, ricaricare e ripulire moduli;
- registrare funzioni native, tipi host, campi, proprietà, metodi, operatori e template di tipi host generici;
- installare callback di output, diagnostica, intercettazione delle chiamate e mutazione;
- selezionare l'esecuzione VM, mista o JIT e configurare la cache bytecode;
- impostare limiti cooperativi di istruzioni/tempo, annullamento e capacità della libreria standard;
- abilitare esplicitamente l'hot reload con conservazione dello stato.

Le chiamate alla sessione non sono sincronizzate internamente. L'host dovrebbe usare un unico thread di controllo per `Load`, `Run`, `Reload` e `Clear`, e richiedere i ricaricamenti mentre l'esecuzione è inattiva.

Una tipica sessione a lunga durata è:

```cpp
#include "VeroScriptBytecodeVmAssembly.h"
#include "VeroScriptSession.h"

#include <iostream>
#include <string>

int main()
{
	VeroScript::FStreamEngineHost host(std::cout, std::cerr);
	VeroScript::VeroScriptSession session(host);

	VeroScript::FEngineConfig config;
	VeroScript::BytecodeVm::Configure(config);
	config.ExecutionBackend = VeroScript::EExecutionBackend::Mixed;
	std::string configError;
	if (!session.ApplyConfig(config, &configError))
	{
		std::cerr << configError << '\n';
		return 1;
	}

	const VeroScript::FRunResult load = session.LoadFile("main.vs");
	if (!load.bSuccess)
	{
		return load.ExitCode;
	}

	const VeroScript::FRunResult run = session.Run();
	return run.ExitCode;
}
```

<a id="apply-config-result"></a>

`ApplyConfig` restituisce `false` su una configurazione rifiutata e può riportarne il motivo tramite `OutError`. Controllarlo prima di caricare o eseguire. I rifiuti di validazione avvengono prima che la configurazione sia applicata; eccezioni di allocazione o di copia dei callback possono propagarsi dopo modifiche parziali, quindi non garantiscono il rollback.

`IEngineHost` deve sopravvivere alla sessione e riceve i callback per `print` e per le righe diagnostiche. Completare la registrazione con `RegisterNative`, `RegisterHostType` e `RegisterHostMember` prima di `Load` in modo che il compilatore possa risolvere le dichiarazioni host. Il registro sopravvive a `Reload` e `Clear`; leggerlo tramite `GetBindingCatalog` oppure esportarlo con `ExportBindingsToFile` per i consumer IDE, LSP e DAP.

La sessione espone anche `CompileFile`/`CommitCompiledFile`, `ReloadCompiledModule`, `LoadPackage` e `ReloadPackage`. Questi consentono a editor, caricatori di pacchetti e sistemi di hot-update di separare la compilazione dal commit. Verificare `CanonicalSignedBytes` di un pacchetto prima di attraversare un confine di fiducia.

`BuildPackage`/`ReadPackage` e `LoadPackage`/`ReloadPackage` di Session operano su immagini Core (`.vslib` o un'immagine applicativa compilata grezza). Uno ZIP `.vsapp` standard è un contenitore applicativo esterno; usare il servizio Application e `LoadApplication`/`ReloadApplication` per tale formato. Non salvare un'immagine applicativa Core grezza con estensione `.vsapp` trattandola come un contenitore standard.

## Confine dei binding

Gli script possono chiamare solo funzioni o membri host che l'host ha registrato e che il compilatore può risolvere. Le descrizioni dei binding devono fornire informazioni su parametri e valore di ritorno, insieme alle informazioni sul tipo host, sul tipo di elemento del contenitore o sui tipi chiave/valore. Nomi duplicati, callback null e conflitti con i builtin vengono rifiutati.

Le copie per valore di struct host richiedono un callback di clonazione appropriato. Gli handle di oggetti host seguono le regole di ciclo di vita e proprietà stabilite dalla registrazione host. L'API completa dei binding è definita dagli header pubblici di `VeroScriptCpp`.

La superficie pubblica di chiamata ed estensione include inoltre:

- `CallFunction`, `CallMethod`, `CallMethodBypassingInterceptor`, `ConstructObject`, `GetField`/`SetField` e accesso alle globali;
- write-back degli argomenti `ref` mutabili, senza write-back in caso di errore o uscita;
- `RetainCallable`/`InvokeCallable` per mantenere un valore funzione dello script oltre la durata di un callback nativo;
- `SetInstanceCallInterceptor`, `SetMutationCallback` e `ApplyClassDefaults`;
- `RegisterGenericHostTypeTemplate`/`InstantiateGenericHostType`, alias di tipo, serializzazione esterna ed enumerazione dei riferimenti degli oggetti;
- `SetJitPolicy`, `SetJitCacheLimits`, `GetJitCacheStats`, `GetLastJitStats`: il riutilizzo richiede una factory selezionata, una policy effettiva non-VM e `FJitPolicy::bReuseSessionCode`. Le invocazioni idonee di `Run`, `CallFunction`, `CallMethod` e callable trattenuti condividono una cache di generazione e una quota di compilazione. Un valore zero per `MaxCompileAttempts` o `MaxCachedEntries` significa illimitato, non disabilitato. Le sessioni persistenti e i callback stabili possono riutilizzare il codice; i cataloghi nativi devono pubblicare una revisione runtime tramite `IHostBindingCatalog::GetRevision()`. L'esecuzione nativa governata può riutilizzare il codice quando il backend fornisce tutte le capacità di governance richieste; la Session preserva quel contesto di capacità tra le VM. Modifiche a configurazione, policy, backend, modulo o binding invalidano il codice trattenuto; un ricaricamento fallito preserva il programma precedente. I valori predefiniti sono 8 MiB eseguibili e 32 MiB di payload trattenuto. `GetJitCacheStats` riporta la contabilizzazione consolidata della generazione; `GetLastJitStats` descrive l'invocazione più recente, non la memoria dell'intero processo.

`VeroScriptSession` non è internamente thread-safe. Usare il thread creatore per le normali chiamate di sessione e per la distruzione finale. I callback host possono essere eseguiti sui thread worker della VM, quindi sincronizzare lo stato esterno. Per default, `RetainCallable` imposta `bOwnerThreadOnly = true`: invocare il callable trattenuto da un altro thread fallisce, anche se l'host serializza gli accessi. Per consentire l'invocazione cross-thread, passare esplicitamente `false` come secondo argomento a `RetainCallable` e serializzare esternamente tutti gli accessi alla sessione, inclusi esecuzione, configurazione, ricaricamento e distruzione.

Anche la pulizia degli script è un'operazione attiva della Session: ripulire o sostituire un programma, disabilitare l'hot reload, rilasciare un callable trattenuto e distruggere la Session possono invocare distruttori dello script e callback dell'host. Questi callback non devono rientrare in API che eseguono o mutano la stessa Session. `RetainCallable` rifiuta inoltre nuove radici durante la pulizia. Pianificare eventuale lavoro aggiuntivo sulla Session dopo il ritorno dalla pulizia; i normali callback di esecuzione possono continuare a trattenere valori callable.

## Osservabilità del JIT nativo

`FJitStats::CostModelVmFallbacks` è il sottoinsieme di `Fallbacks` lasciato deliberatamente sulla VM perché un percorso compilato valido è previsto come più lento. Non è un errore di compilazione né una modifica semantica. `FJitStats::NativeTypedLoopExecutions` conta le invocazioni dei kernel nativi di cicli tipizzati, incluse le invocazioni che segnalano un errore runtime visibile allo script. Non è un contatore di successi. Entrambe sono osservazioni relative all'esecuzione più recente; zero non dimostra che un target o una funzionalità non siano disponibili.

<a id="threads-and-hot-reload"></a>

## Thread e hot reload

L'host è responsabile del coordinamento dei confini di thread tra esecuzione VM, controllo della sessione e callback nativi. L'hot reload è opt-in. Le chiusure compatibili, incluso il loro `this` catturato, possono migrare quando l'identità della funzione e i nomi e tipi delle catture restano compatibili. Catture aggiunte o rimosse, tipi di cattura modificati, funzioni non rimappabili, canali attivi e modifiche di tipo incompatibili vengono rifiutati. Gli handle di callable trattenuti dall'host scadono quando la loro generazione di registrazione viene sostituita con successo; la pulizia preserva i grafi condivisi con globali vive o radici di valore. Gli effetti collaterali nativi rimangono al di fuori della transazione dello stato dello script.

Con l'hot reload con conservazione dello stato abilitato, globali, oggetti e identità di contenitori compatibili possono migrare; i campi aggiunti ricevono i valori predefiniti del linguaggio. Un ricaricamento compila, valida e migra prima del commit, e un errore di inizializzazione lascia disponibile l'ultimo modulo valido. Disabilitare l'hot reload o chiamare `Clear` rilascia normalmente i valori trattenuti, inclusi i cicli di riferimento. L'hot reload salta la cache bytecode in modo che `Reload` ricompili il sorgente corrente.

Per l'ABI C stabile multipiattaforma/multilinguaggio, vedere [SDK Interop](../../../../../../../VeroScriptInterop/Resources/Docs/User/it-IT/index.md).
Per gli entry point in memoria per browser e WebAssembly, vedere [SDK WebAssembly/WASM](../../../../../../Platform/WebAssembly/Resources/Docs/User/it-IT/index.md).

## Quote di byte trattenuti

Un valore zero in `MaxNativeBytes` o `MaxRetainedPayloadBytes` non consente alcun byte trattenuto in quella categoria; questi limiti in byte differiscono dai budget di policy in cui zero indica illimitato.

## Selezione esplicita del backend JIT

Senza un ambiente di modulo installato, il Core e l'SDK C++ non selezionano automaticamente un'implementazione JIT concreta. Usare `LoadJitBackend` da `VeroScriptJitBackendLoader.h` per caricare un file o una directory di backend, quindi assegnare la factory condivisa a `FEngineConfig::JitBackendFactory`. Le sessioni accettano `SetJitBackendFactory` o `SetJitBackendPath`. Un percorso vuoto rimuove il backend; un caricamento fallito preserva il backend e la cache correnti.

Gli overload con flussi di `RunSource` / `RunFile` possono accettare una factory JIT seguita da una factory VM; gli overload più brevi non forniscono un interprete. Usare `FStreamEngineHost` con `FEngineConfig` per la selezione basata su percorso o i valori predefiniti dell'ambiente di modulo, seguendo [Selezione dei backend di servizio](../../../../../../../VeroScript/Resources/Docs/User/it-IT/introduction.md#backend-selection). `Vm` e le parti interpretate di `Mixed` necessitano di una factory VM disponibile; `Jit` esplicito richiede anche una factory JIT. Un host configurato può risolverle dal proprio ambiente di modulo o ricevere factory esplicite. Debug e hot reload con conservazione dello stato richiedono una VM idonea. Core AOT statico può usare `Mixed` senza una factory JIT dinamica, ma l'inizializzazione interpretata e il fallback richiedono comunque una VM.

L'installazione di un debug bridge rilascia il codice JIT trattenuto dalla Session. Se in seguito il bridge non restituisce alcun debugger, le chiamate successive possono compilare nuovamente con la factory selezionata. La disconnessione non annulla lo script né distrugge la Session. I layout pubblici Core e C++ sono cambiati; ricompilare i consumer nativi con gli SDK corrispondenti.

## Annullamento cooperativo

Configurare un `FExecutionControl` condiviso tramite `ApplyConfig` o `SetExecutionControl`. `Session::RequestCancel()` può essere eseguito su un thread di protocollo, anche mentre il proprietario sostituisce quel controllo in un punto di inattività. Annulla uno snapshot condiviso del controllo corrente; null è un no-op e l'annullamento non viene trasferito a un controllo diverso. `GetExecutionControl()` è un riferimento preso in prestito sul thread proprietario. L'annullamento è cooperativo e non può interrompere un callback nativo. Reimpostare il token prima di riutilizzarlo. Attendere il completamento dei chiamanti di annullamento e dell'esecuzione prima di distruggere la Session; la disconnessione di un debugger rimane un'operazione separata.

Le sessioni che condividono lo stesso token `FExecutionControl` condividono il suo stato di annullamento. Attendere il completamento dei chiamanti di annullamento precedenti prima di `Reset()` e del riutilizzo, in modo che una vecchia richiesta non possa annullare l'esecuzione successiva che riutilizza il token.

## Memoria gestita in un host C++

Includere `VeroScriptMemory.h` per le funzioni Core `Memory::*`. `FEngineConfig::MemoryLimits` si applica sia a `RunSource` sia a `RunFile` configurati. `MaxBufferBytes` limita la capacità di un singolo buffer posseduto; `MaxRetainedBytes` limita il budget condiviso per regioni possedute e prese in prestito. Il limite per regione si applica anche alla lunghezza di una regione esterna. Zero significa illimitato per questi due limiti.

Una Session possiede un solo contesto di memoria attraverso le VM di esecuzione. Usare `GetMemoryContext()`, `SetMemoryLimits()` e `GetMemoryStats()` sul thread proprietario. La modifica dei limiti richiede che l'esecuzione sia inattiva; una riduzione rifiutata lascia intatti i vecchi limiti. Anche un limite di memoria rifiutato in `ApplyConfig` lascia intatte le altre impostazioni di esecuzione. I worker condividono il budget e usano i propri domini di thread. All'interno di un callback nativo, usare il campo preso in prestito `FNativeCallContext::MemoryServices` per il contesto di quella esecuzione, i controlli sul lavoro, il catalogo di binding e gli indirizzi degli argomenti. Non conservare questi servizi dopo il callback. `Capabilities.bAllowMemoryAddress` governa l'accesso agli indirizzi; un indirizzo grezzo non mantiene vivi i byte. Prima di esporre un indirizzo tramite un callback nativo personalizzato, controllare `MemoryAddressesAllowed()`; le chiamate dirette dell'host alle funzioni di memoria Core restano responsabilità dell'host.

`Clear` e il ricaricamento preservano il contesto. L'hot reload compatibile mantiene l'identità delle regioni; un'inizializzazione sostitutiva fallita ripristina il vecchio programma. La distruzione della Session esegue la pulizia degli script prima di chiudere il dominio di accesso. Non chiudere manualmente il contesto preso in prestito né conservarne il riferimento dopo la distruzione della Session. Un lease acquisito trattiene i byte fino a `Memory::ReleaseLease`, anche dopo la distruzione della Session; il rilascio è thread-safe, ma l'host deve completare o sincronizzare l'accesso nativo prima di rilasciarlo. Il proprietario di una regione esterna e i dati del suo callback di rilascio devono sopravvivere a tutti gli alias e lease della regione, e il callback non deve lanciare eccezioni.

Vedere l'esempio SDK `CppMinimal/memory.cpp` e il [riferimento sulla memoria](../../../../../../../VeroScript/Resources/Docs/User/it-IT/standard-library/memory.md) del Core. Le operazioni di memoria runtime e i tipi di regione non sono supportati nell'output C++ AOT autonomo; il generatore segnala un errore. Un import inutilizzato di `memory.vs` o `core.vs` rimane supportato.

Passare `false` a `RetainCallable` non trasferisce il dominio di memoria della Session. Anche con accesso serializzato esternamente, le operazioni sulle regioni richiedono comunque il thread proprietario della Session; un callable che accede a una regione da un altro thread fallisce con `diag.memory_wrong_thread`. I worker degli script utilizzano i propri domini di memoria.

## Macro pubbliche dei moduli

`Defines` e `PredefinedMacros` inizializzano ciascun modulo indipendentemente. Engine e Session usano il caricatore di moduli del core: gli import espliciti espongono le macro `#export define`, ed `export import` le inoltra (la grafia legacy `#define_export` viene rifiutata in fase di compilazione nella 0.8.1). Un `#define` ordinario rimane privato; `ImplicitImportPaths` espone solo le dichiarazioni. `SourceOverlays` segue le stesse regole. Vedere il [riferimento del preprocessore](../../../../../../../VeroScript/Resources/Docs/User/it-IT/language-basics/preprocessor.md).

Dopo aver modificato una dipendenza macro, ricaricare una Session basata su file con `Reload()` ed eseguirla nuovamente per completare l'inizializzazione, oppure caricare il sorgente aggiornato con `LoadSource()`. Con l'hot reload abilitato, `Reload()` migra lo stato globale compatibile; `LoadSource()` sostituisce il modulo e ne reimposta lo stato. L'interfaccia pubblica delle macro modifica il layout del bytecode: ricompilare i file `.vslib`/`.vsapp` distribuiti con questo core e ricompilare i consumer nativi rispetto agli SDK Core e C++ corrispondenti.

## Elaborazione delle annotazioni in fase di compilazione

Configurare Engine e Session con `FEngineConfig::AnnotationProcessing`; Session espone anche `SetAnnotationProcessing`/`GetAnnotationProcessing`. Congelare il registro dei processori con `Freeze()` e mantenerlo immutabile. Le factory creano processori indipendenti per ciascuna preparazione di dichiarazione. Mantenere vive le rispettive librerie native e le catture dei callback. Configurare `FCppCodegenBackend` tramite `FCodegenOptions::AnnotationProcessing` per C++ AOT.

I processori vengono eseguiti in modo sincrono sul thread di compilazione. I callback di preparazione non devono eseguire o mutare la stessa Session; tali operazioni rientranti vengono rifiutate. L'annullamento propaga l'eccezione core `FAnalysisCancelled`. L'annullamento o un errore di compilazione preserva il programma attivo. `FRunResult::Diagnostics` conserva Warning/Information/Hint e anche il flusso di errore li segnala; le diagnostiche non fatali non trasformano il successo in fallimento. I risultati di `RunSource`/`RunFile` includono le diagnostiche di compilazione e di esecuzione.

Usare `ReadDependency` per gli input esterni che influenzano la generazione. Gli hit di cache preparano comunque prima le dichiarazioni; identità del processore, configurazione, contenuto generato e dipendenze partecipano alla chiave di cache. Impostare `Cacheable=false` per i processori i cui risultati non sono riproducibili. I budget personalizzati si applicano anche alle librerie importate che contengono dichiarazioni generate. Vedere `VeroScriptAnnotationProcessing.h` e `VeroScriptProgramPreparation.h` del Core e il consumer SDK compilabile in `CppMinimal/main.cpp`.

## Integrazione della console dell'host

`IEngineHost` può implementare `QueryConsole` ed `ExecuteConsole` usando i tipi in `VeroScriptConsole.h`. Le implementazioni predefinite non segnalano capacità di terminale. `HasConsoleTextOutput`/`WriteConsoleText` abilitano il testo esatto senza ritorno a capo; `FlushConsoleText` completa il testo pendente. `FStreamEngineHost` inoltra queste operazioni al proprio flusso sottostante. Gli host basati su callback devono sincronizzare le chiamate dei worker e rimanere vivi durante la pulizia. La VM ripristina stile e visibilità modificati ai confini di esecuzione. Lo stato del terminale è condiviso: coordinare sequenze complete di colore/testo/cursore tra i task.

L'interfaccia del terminale aggiunge metodi virtuali. Durante l'aggiornamento, ricompilare l'host e le relative estensioni native usando librerie SDK Core/C++ della stessa build. Se si usa JIT, distribuire anche il backend corrispondente.

## Elaborazione generale in fase di compilazione

Engine e Session inoltrano `FEngineConfig::CompileProcessing`; Session fornisce anche `SetCompileProcessing`/`GetCompileProcessing`. C++ AOT utilizza `FCodegenOptions::CompileProcessing`. Congelare `FCompileProcessorRegistry` prima di compilare. Ogni compilazione possiede le proprie istanze di processore nelle fasi `RawSource`, `ActiveSource`, `Types`, `Members` e `Bodies`; l'emissione AOT preparata riutilizza la generazione accettata. I callback vengono eseguiti sul thread di compilazione e non possono rientrare nella stessa Session.

Usare `ReadDependency` per gli input di generazione e `Cacheable=false` per i processori non deterministici. Generazione, dipendenze, definizioni di annotazione, conservazione dei commenti e budget entrano nell'identità della cache bytecode; l'elaborazione viene comunque eseguita prima di un hit di cache. Una sostituzione fallita o annullata mantiene attivo il programma della Session. `CompileProcessing` e il registro legacy `AnnotationProcessing` condividono transazioni e budget del core. Per gli host solo annotazioni, aumentare il budget legacy di operazioni/sorgenti aumenta anche il valore predefinito generale invariato; un registro o budget generale configurato esplicitamente rimane autorevole.

I nomi delle annotazioni sono sensibili alle maiuscole/minuscole per default. Per accettare varianti di maiuscole/minuscole ASCII, passare `false` come ultimo argomento di `RegisterAnnotation` oppure impostare `FAnnotationDefinition::CaseSensitive=false` in `CompileProcessing.AnnotationDefinitions`. Session utilizza il proprio registro dei binding, un ambiente di modulo immutabile utilizza il proprio catalogo pubblicato e C++ AOT accetta il catalogo tramite `FCodegenOptions::Bindings`. La politica governa le sottoscrizioni dei processori e la reflection a runtime; `annotation_info.matches_name()` e `annotation_definition_info.case_sensitive()` la espongono. La grafia del sorgente viene preservata. I nomi degli argomenti e le chiavi dei metadati rimangono esatti. `@` è significativo per `matches_name()` e `find_annotations()`; `has_annotation()` accetta anche nomi senza `@`. Le registrazioni sovrapposte sensibili/insensibili alle maiuscole/minuscole vengono rifiutate e le modifiche alla politica invalidano le cache bytecode. Queste query di reflection richiedono il runtime Core (VM, Mixed o JIT ospitato); l'AOT C++ autonomo le rifiuta.

`CommentRetention` controlla i commenti sorgente conservati; le query runtime su annotazioni e commenti sono disponibili tramite la VM. Ricompilare i consumer nativi e i pacchetti script binari rispetto alle librerie Core/C++ corrispondenti dopo questa modifica del formato dei metadati sorgente. Vedere `VeroScriptCompileProcessing.h`, `VeroScriptSourceMetadata.h` e l'esempio SDK `CppMinimal/main.cpp`.

Quando si aggiornano gli SDK Core/C++, usare una directory di build pulita oppure ricompilare tutti gli oggetti nativi. Con MSVC localizzato e Ninja su Windows, eseguire `chcp 65001` nel Developer Command Prompt prima sia della configurazione CMake sia delle build, affinché il prefisso di inclusione rilevato e l'output del compilatore usino la stessa codifica. In caso contrario le modifiche agli header possono non essere tracciate da Ninja.

### Ispezionare le dichiarazioni

<a id="declaration-inspection"></a>

Usare `VeroScriptCompile::InspectFile(path, options)` per dichiarazioni e diagnostiche. Usare `InspectSource(source, fileLabel, options, mode)` per sorgenti in memoria, oppure l'overload di `InspectFile` che accetta una modalità. Passare le stesse opzioni di compilazione e lo stesso ambiente di modulo dell'host. Import, preprocessazione ed estensioni di compilazione partecipano in entrambe le modalità.

`Declarations` è il valore predefinito. Dopo aver controllato `bSuccess`, leggere le dichiarazioni con `GetDeclarations()`. Selezionare `EDeclarationInspectionMode::FullCompile` per verificare i corpi delle funzioni ordinarie e ottenere `CompiledModule` dalla stessa preparazione.

Per riutilizzare risultati di ispezione riusciti, impostare `FCompileOptions::bTrackInputSnapshot`. Mantenere allineati le opzioni di compilazione e qualsiasi piano di build applicabile. Verificare che l'opzionale `InputSnapshot` sia presente e che `InputSnapshot->AreInputsCurrent()` restituisca vero prima del riutilizzo.

## Estensioni di compilazione tramite script

`FEngineConfig::ScriptCompileExtensions` configura gli script di compilazione; Session espone `SetScriptCompileExtensions`/`GetScriptCompileExtensions`. Configurare `Roots`, l'opzionale `RegistrationEntry`, `Configuration`, gli overlay sorgente e i percorsi della libreria standard prima del caricamento. La direttiva sorgente `import compiler "builder.vs";` è abilitata per default; `bAllowSourceImports=false` disabilita tale percorso di ingresso. Distribuire il `compiler.vs` corrispondente con l'SDK.

Le estensioni vengono eseguite in una VM isolata sul thread di compilazione, preservando lo stato tra le fasi. Il codice applicativo generato viene eseguito nel backend selezionato. I binding applicativi non sono automaticamente disponibili alle estensioni; fornire esplicitamente `Bindings` solo di compilazione e mantenerli vivi durante tutta la compilazione. I callback di compilazione non devono eseguire o mutare la stessa Session. I callback nativi associati rimangono sotto l'autorizzazione dell'host.

Un `ExecutionControl` null sull'estensione eredita il token runtime di Engine/Session. In Session segue `SetExecutionControl`; un token fornito esplicitamente rimane indipendente, anche se inizialmente identico al token runtime. I setter influiscono sulle compilazioni e sui ricaricamenti successivi. `MaxInstructions`, `TimeoutMilliseconds`, limiti sui percorsi e limiti del bridge dell'estensione sono separati dai limiti dell'esecuzione applicativa; l'annullamento è cooperativo e non può interrompere callback nativi.

Identità dell'estensione, configurazione, sorgenti, risultati generati e dipendenze dichiarate partecipano alla validazione della cache. Leggere gli input di generazione tramite i servizi di dipendenza del compilatore; binding nativi aggiuntivi disabilitano il riutilizzo a meno che non siano dichiarati esplicitamente deterministici con una `BindingConfiguration` stabile. Una compilazione o un ricaricamento falliti dell'estensione preservano il programma attivo della Session. Ricompilare tutti i consumer nativi e i pacchetti script binari con librerie SDK Core/C++ corrispondenti dopo l'aggiornamento. Il consumer SDK `CppMinimal` esercita i percorsi delle estensioni di Session e AOT.

`GetScriptCompileExtensions` restituisce le opzioni configurate, conservando un controllo ereditato null. Leggere le opzioni, modificare campi non correlati e reimpostarle preserva l'ereditarietà.

## Ambienti di modulo ed estensioni native

Impostare `FEngineConfig::ModuleEnvironment` su uno snapshot immutabile `FModuleEnvironment::Create` prima di controllare, caricare o eseguire. Engine e Session usano la sua mappatura dei moduli, gli ambiti di dipendenza, le risorse, la politica del compilatore e i contratti nativi. Un modulo in memoria mappato può essere passato a `CheckFile`/`RunFile`/`LoadFile` usando il suo percorso canonico `veroscript-module:/...`. Gli import sono autorizzati dallo snapshot; l'installazione non importa automaticamente le dichiarazioni.

Quando l'ambiente fornisce `Bindings`, `GetBindingCatalog`, l'esportazione dei binding e la vista di debug della Session espongono quel catalogo. Costruire i binding combinati prima di pubblicare l'ambiente, usando un unico registro di staging (o il registro base di `FNativeExtensionRegistry`) per preservare gli ID di tipo. La Session rifiuta binding locali in conflitto e registrazioni successive; `GetBindingRegistry` lancia `std::logic_error` mentre l'ambiente pubblicato possiede il catalogo. Un ambiente privo di catalogo può comunque usare registrazioni locali della Session.

Un ambiente non può essere sostituito mentre una Session ha un programma caricato. Completare l'esecuzione, chiamare `Clear`, quindi applicare la nuova configurazione e caricare di nuovo. Una configurazione rifiutata dalla validazione preserva il programma e le impostazioni precedenti; un errore di compilazione preserva il programma attivo. Le eccezioni provenienti da `ApplyConfig` seguono il suo [contratto sul risultato della configurazione](#apply-config-result). I callback e gli oggetti nativi sfuggiti mantengono il codice della propria estensione; rilasciare task, handle di callable e oggetti prima di scaricare le risorse dell'host. Caricare le librerie native tramite l'API esplicita `VeroScriptNativeExtensionLoader.h`; ricompilare i consumer e i moduli nativi con l'SDK Core/C++ corrispondente e la CRT condivisa. I backend JIT mantengono il proprio protocollo di caricamento separato.

Il percorso corrente di compilazione dell'ambiente utilizza direttamente la preparazione del Core e non utilizza la cache bytecode persistente di Session/Engine. L'AOT per soli script supporta lo snapshot; i programmi che richiedono contratti di pacchetto nativi a runtime vengono rifiutati finché non viene fornito un adattatore runtime per il target.

`GetModuleEnvironment` conserva lo snapshot corrente; il `ModuleEnvironment` preso in prestito dalla vista di debug espone i sorgenti in memoria mappati e i contratti dei provider. Gli overlay sorgente espliciti hanno precedenza. Questi descrivono gli input di compilazione, non una copia congelata del sorgente principale caricato; l'host continua a pubblicare le effettive revisioni di `LoadSource`.

## Usare la libreria host C++ condivisa

<a id="shared-cpp-host"></a>

La libreria opzionale `VeroScriptCppHost` è disponibile per le build Windows, Linux e macOS. Una distribuzione C++ desktop compilata con `VEROSCRIPT_BUILD_CPP_HOST_LIBRARY=ON` include la libreria e il contratto di esecuzione corrispondente nel proprio componente `Runtime`. Per verificare il proprio pacchetto, cercare `lib/cmake/VeroScriptCppHost/VeroScriptCppHostConfig.cmake` all'interno di quel componente. Gli SDK C++ Android e iOS usano il layout statico.

Quando si compila da sorgente, abilitare la stessa opzione con il target della VM bytecode disponibile, quindi installare i componenti `VeroScriptExecutionContract` e `VeroScriptCppHost` nello stesso prefisso. Impostare `CMAKE_PREFIX_PATH` del proprio progetto host sulla directory `Runtime` estratta o installata, oppure sul prefisso di installazione della build da sorgente. Sostituire `my_host` con il proprio target esistente. Su Windows, rendere disponibile la directory `bin` del prefisso scelto all'host all'avvio affinché possa caricare la DLL e le sue dipendenze runtime.

```cmake
find_package(VeroScriptCppHost CONFIG REQUIRED)
target_link_libraries(my_host PRIVATE VeroScript::VeroScriptCppHost)
```

Includere `VeroScriptCppHost.h` e chiamare `CreateCppHostSession(host)` con il proprio `IEngineHost`. Controllare un risultato null, incluso il caso in cui l'identità ABI dell'SDK differisca. Sul thread di creazione, chiamare `Configure` prima di caricare il sorgente. La libreria fornisce la propria VM bytecode collegata come fallback quando si lascia aperta la selezione della VM. Usare `LoadSource`, `Run` e `CallFunction` tramite `ICppHostSession`.

Un'estensione nativa indipendente può collegare il target solo header `VeroScript::VeroScriptExecutionContract`. Passare il suo percorso e le opzioni di registrazione come `FCppHostExtension` a `CreateEnvironment` e usare l'ambiente risultante nella propria configurazione. Utilizzare la stessa build SDK, la stessa modalità del linguaggio C++ e lo stesso runtime tra host, libreria ed estensioni. Mantenere vivi `IEngineHost` e la libreria durante l'uso. Chiamare `Release()` sul thread di creazione e rilasciare tutti i valori, gli ambienti e i servizi restituiti prima di scaricare la libreria.

## API numeriche esatte

`SetNumericLimits`/`GetNumericLimits` su Session configurano `FNumericLimits`. `VeroScriptNumerics.h` fornisce `FBigInteger`/`FRational` immutabili e le operazioni controllate `Numerics::Try*` con `FNumericOperationContext` (`Limits`/`Work`). Zero seleziona i valori predefiniti finiti; lavoro/annullamento, errori e output invariati in caso di errore restano espliciti. L'AOT sorgente autonomo attualmente rifiuta le operazioni numeriche esatte del Core.

## Pulizia delimitata dopo un'interruzione

<a id="bounded-interruption-cleanup"></a>

Un limite di istruzioni, un timeout o un annullamento terminano l'esecuzione ordinaria. Il Core esegue i blocchi `finally` degli ambiti già entrati e i distruttori di script necessari con una riserva condivisa separata di **16.384 istruzioni logiche e 50 ms**. Le chiamate sincrone annidate e le VM temporanee di pulizia condividono questa riserva. Il limite esaurito originale o il token di annullamento non rifiutano immediatamente la pulizia; i permessi esistenti rimangono in vigore. La pulizia non può avviare task, attendere input da console o sostituire l'errore originale con `exit`.

La prima terminazione rimane l'errore primario. Gli errori secondari compaiono in `FRunResult.Diagnostics` e `VeroScriptVm::GetCleanupDiagnostics()`. Dopo una pulizia riuscita, l'host può rimuovere i limiti o reimpostare il token di annullamento e chiamare nuovamente. Le modifiche applicative non vengono annullate.

Una pulizia incompleta, un errore di pulizia non catturato o l'esaurimento della riserva rendono veri `VeroScriptVm::RequiresReset()` e `VeroScriptSession::RequiresReset()`. Se l'interruzione avviene all'interno di un blocco `finally` o di un distruttore già in esecuzione, la pulizia incompleta non viene rieseguita e richiede un reset. Ulteriori esecuzioni e operazioni sullo stato trattenuto falliscono con `diag.execution_state_reset_required`. Chiamare `Session.Clear()` e caricare un programma nuovo. `Clear` abbandona la pulizia di script incompiuta in quello stato inutilizzabile rilasciando la proprietà nativa; non reimposta il token di annullamento dell'host. Scartare la VM autonoma e lo stato Core trattenuto prima del riutilizzo. La scadenza è cooperativa e non può interrompere forzatamente un callback host bloccante. I percorsi VM, Mixed, JIT e AOT applicabili condividono questo contratto Core. Se un ricaricamento fallito lascia il ripristino incompleto o radici esterne impediscono `Clear()`, verificare `RequiresReset()` e `IsLoaded()` dopo `Clear` e ricreare la Session quando non può essere reimpostata. Non riprendere l'esecuzione nell'istanza inutilizzabile.

## Argomenti di selezione del backend della Session

`VeroScriptSession::SetVmBackendPath` / `SetJitBackendPath`

Questi setter di Session accettano un file/directory compatibile oppure un ID di backend installato quando l'ambiente di modulo fornito mette a disposizione il relativo resolver. `auto` richiede i candidati dell'ambiente; per la VM può usare il fallback di prodotto trattenuto. `none` o una stringa nativa vuota disabilita la selezione; `""` corrisponde a tale richiesta vuota. Su una nuova sessione, omettere un'impostazione di backend consente la selezione dall'ambiente; differisce dal cancellare esplicitamente tale impostazione. Quando si riconfigura una sessione esistente, omettere la selezione VM ne preserva il dominio di esecuzione. Una selezione esplicita fallita preserva il backend precedente. Impostare sul thread creatore inattivo; le modifiche alla VM devono precedere l'esecuzione perché il dominio rimane congelato dopo `Clear`/ricaricamento. La selezione JIT rimane indipendente dalla policy di esecuzione VM/Mixed/JIT.

Le regole unificate di selezione automatica, esplicita e disabilitata sono documentate in [Selezione dei backend di servizio](../../../../../../../VeroScript/Resources/Docs/User/it-IT/introduction.md#backend-selection).

`BytecodeVm::Configure(FEngineConfig&)` fornisce `FallbackVmBackendFactory`; `VmBackendFactory` / `VmBackendPath` espliciti hanno precedenza. Una Session conserva il fallback di prodotto affinché `SetVmBackendPath("auto")` possa ripristinarlo prima dell'esecuzione.

## Esecuzione persistente e consolidamento del ricaricamento

Le funzioni ordinarie in una Session persistente possono utilizzare il backend Mixed/JIT selezionato. Gli intervalli di inizializzazione trattenuti, il debug e la pulizia delimitata mantengono il percorso VM. Le operazioni native non supportate ricadono comunque sulla VM prima dell'ingresso; le regole su istruzioni, tempo, annullamento, permessi e profondità di chiamata restano invariate.

Anche i corpi di metodi intercettati supportati utilizzano la negoziazione delle capacità del backend; le chiamate annidate tramite `Proceed` mantengono intercettazione, write-back dei riferimenti e controlli di esecuzione. Gli errori dell'intercettore privi di una posizione fornita dall'host usano il punto di chiamata; le posizioni esplicite e gli errori originali del corpo vengono preservati.

Inoltrare direttamente il risultato originale di `Proceed` preserva il suo confine di copia del valore di ritorno esistente, incluse struct, tipi valore nativi e array a dimensione fissa. Un risultato sostituito o preso in prestito riceve comunque la normale validazione di tipo e copia per valore. I metodi dichiarati con ritorno per riferimento mantengono la semantica di riferimento.

Binding nativi e callback stabili possono riutilizzare il codice della generazione. `IHostBindingCatalog::GetRevision()` pubblica una revisione dei binding runtime; zero mantiene non idonei i cataloghi personalizzati con callback nativi. `FHostBindingRegistry` la aggiorna automaticamente. Usare `InvalidateRuntimeBindings()` quando modifiche esterne influenzano il codice dei callback o la proprietà del ciclo di vita. I normali dati mutabili letti da un callback non richiedono revisione. Non mutare un catalogo durante l'esecuzione. I setter dei callback della Session invalidano il codice trattenuto; ogni invocazione riceve i propri callback e servizi correnti.

`RetainMigratableValue(value, root, error)` unisce esplicitamente un grafo detenuto dall'host al normale grafo di migrazione globale. Sono condivise le regole di compatibilità per oggetti, contenitori, alias, cicli e chiusure. `root.Read()` restituisce null mentre l'inizializzazione della sostituzione è in sospeso e riprende dopo un commit riuscito o un rollback completato. Gli handle grezzi copiati non devono essere acceduti durante lo staging e non vengono rilocati automaticamente. Le radici ordinarie continuano a bloccare la sostituzione, le radici di generazione continuano a scadere e `Load`/`Clear` richiedono che le radici migrabili siano rilasciate. Il ricaricamento da sorgente richiede `SetHotReloadEnabled(true)`; anche i ricaricamenti transazionali di pacchetti e applicazioni utilizzano questo servizio di migrazione.

Per il ricaricamento esplicito delle applicazioni, chiamare `PrepareReloadApplication` sul thread proprietario inattivo. Inizializza il candidato senza eseguire `main` e segnala `Prepared` quando è pronto. Chiamare `CommitReload` per pubblicarlo oppure `RollbackReload` per ripristinare il programma precedente. L'esecuzione ordinaria, le letture dei valori trattenuti e le modifiche di configurazione restano sospese fino al completamento.

L'overload che accetta `FReloadMigration` mappa i vecchi nomi canonici ai nuovi per tipi, globali e funzioni. Ogni mappatura è uno-a-uno. Includere la qualificazione del modulo e le firme di overload quando presenti. `HostKeys` reindicizza le chiavi host trattenute nella stessa transazione. Usare handle separati dello stesso tipo registrato e protocollo di chiave e mantenere stabili i rispettivi hash durante la validazione.

<a id="selective-root-retirement"></a>

Per ritirare radici specifiche durante la pubblicazione di una sostituzione, chiamare `PrepareReloadApplication(app, migration, retire)` con un `std::vector<FValueRoot>` di radici vive trattenute da `RetainMigratableValue` su quella Session. Fino al completamento, le letture sono sospese. `CommitReload` invalida le radici selezionate, incluse le copie dello stesso handle. Dopo un `RollbackReload` riuscito, le radici possono essere lette nuovamente con i loro valori precedenti. Gli overload a uno e due argomenti migrano tutte le radici idonee senza selezionarne alcuna per il ritiro. Se una radice separata trattiene lo stesso valore, tale radice segue comunque le normali regole di migrazione.

Leggere `GetReloadStatus()` sul thread proprietario. `OperationId` è indipendente da `PreviousGeneration`, `CandidateGeneration`, `CurrentGeneration` e `CommittedGeneration`. Il rollback ripristina la generazione attiva. I candidati successivi ricevono nuovi numeri di generazione. `Rejected` lascia intatto il programma corrente; `Pending` indica che è preparato (staged); `RolledBack` indica che il ripristino è completato; `Applied` indica che l'inizializzazione è stata confermata; `AppliedWithErrors` indica che una successiva esecuzione applicativa o la pulizia dei valori ritirati è fallita. `ResetRequired` concorda con `RequiresReset()` e vieta ulteriori esecuzioni; ricreare la Session se il rollback o la pulizia non possono completarsi. Lo snapshot descrive la richiesta di ricaricamento accettata più recente. Il rollback dello script non annulla gli effetti collaterali nativi dell'host.

Il sorgente di Core, embedding C++ e Application supporta percorsi UTF-8 in C++17 e C++20 tramite `PathUtil::FromUtf8` / `ToUtf8`. Mantenere abilitato il normale supporto `char8_t`. Ricompilare backend nativi e moduli rispetto all'implementazione Core corrispondente anche quando le stringhe di versione del prodotto coincidono.

### Validare un ricaricamento preparato

<a id="prepared-reload-validation"></a>

Utilizzare questo flusso di lavoro con un SDK Session il cui `VeroScriptSession.h` dichiara `ValidatePreparedReload`. Dopo il successo di `PrepareReloadApplication`, è possibile passare un validatore a `ValidatePreparedReload` sul thread proprietario inattivo. Leggere i metadati del candidato e la sua generazione con `FPreparedReloadView::GetModule()` e `GetGeneration()`. Usare `VisitGlobal` per una variabile globale. Usare un nome qualificato se un nome non qualificato è ambiguo. `VisitClassDefaults` valuta gli inizializzatori di campo e i blocchi predefiniti, inclusi quelli delle classi base, su un prototipo temporaneo scollegato sotto le restrizioni di esecuzione del ricaricamento preparato.

La vista e il riferimento al modulo sono validi durante il validatore. I valori e i riferimenti al prototipo sono validi durante i rispettivi visitor. Copiare tutti i dati semplici necessari prima di tornare. Mantenere di sola lettura i valori script presi in prestito e lasciarli alla Session. Un visitor di valore può leggere altre globali. Chiamare `VisitClassDefaults` dopo il ritorno di qualsiasi visitor attivo.

Un validatore riuscito lascia il candidato in stato `Prepared` per `CommitReload` o `RollbackReload` espliciti. Un ritorno `false`, un'eccezione o una valutazione fallita del prototipo rifiutano il candidato ed eseguono il rollback. Ispezionare le diagnostiche e `GetReloadStatus()`. Il rollback ripristina la generazione attiva e riabilita le letture per le sue radici di generazione sopravvissute. Il commit ritira le radici della vecchia generazione e consolida le radici migrabili. Ricreare la Session se `RequiresReset()` è vero.

## Coroutine guidate dall'host

<a id="host-driven-coroutines"></a>

Selezionare un backend VM che dichiari `VmCoroutineCapability` prima di abilitare le coroutine. Sul thread proprietario della Session, chiamare `SetCoroutinesEnabled(true)` prima di caricare il programma. `StartCoroutine(name, arguments, handle)` esegue una funzione libera e accetta valori argomento senza storage di esecuzione preso in prestito. Usare `ResumeCoroutine(handle)` e `GetCoroutineState(handle)` sullo stesso thread. Usare `CancelCoroutine(handle)` o `CancelCoroutines()` per annullare. Completare o annullare le coroutine attive prima di caricare o ricaricare un altro programma.

Leggere `FCoroutineResult.State` ed `Execution`. `Yielded` mette in pausa su `yield`. `Value.Read()` restituisce null per uno `yield` vuoto e un puntatore al valore per `yield false`. `Waiting` indica un `await` non completato. Riprendere mentre il task è ancora in sospeso restituisce `Waiting`. `Completed`, `Cancelled` e `Failed` terminano l'invocazione.

L'avvio cattura i limiti di esecuzione e il token di annullamento. Le istruzioni si accumulano tra le riprese e la scadenza continua a decorrere durante la sospensione. L'interruzione utilizza la [pulizia delimitata](#bounded-interruption-cleanup). Se `RequiresReset()` restituisce vero, seguire la procedura di reset prima di riutilizzare la Session.

## Ereditarietà delle classi host e prototipi di oggetti

`FHostBindingRegistry::SetTypeBase(derived, base, errorId)` registra l'ereditarietà tra due classi host registrate dello stesso provider. Rifiuta i cicli. Per consentire a una classe script di derivare da una classe host, abilitare separatamente `SetTypeInheritable` su quel tipo host. Configurare il registro prima di compilare gli script che usano quei tipi.

`CreateObjectPrototype` inizializza lo storage dei campi scollegato e salta la factory delle sottoclassi dell'host. Usare `ApplyClassDefaults` sul prototipo quando sono necessari i blocchi predefiniti della classe. Durante `CreateObjectStorage`, la factory delle sottoclassi può chiamare `ConstructionReceiver->FillFromPrototype` tramite il proprio contesto di callback. Utilizzare un prefisso di layout dei campi compatibile proveniente dalla stessa Session e dalla stessa generazione di programma. La vista del ricevitore è valida solo per la durata del callback.

## Osservazione dei campi contenitore e sostituzione delle chiavi host

`ObserveContainerField(object, field, error)` segnala le mutazioni eseguite attraverso alias del contenitore condiviso come mutazioni di quel campo finché il suo proprietario è vivo. Chiamarlo sul thread proprietario della Session inattivo. Un contenitore condiviso può avere un solo proprietario di campo osservato alla volta. Gli array a dimensione fissa mantengono la semantica per valore.

`RemapHostKeyIdentity(current, replacement, error)` reindicizza una chiave host memorizzata nei contenitori persistenti. Richiede una Session caricata e inattiva senza coroutine attive o rollback pendenti. Preservare entrambi i payload delle chiavi durante la validazione. I normali riferimenti al vecchio oggetto non vengono influenzati. Usare una sostituzione con lo stesso tipo registrato e protocollo di chiave. Una collisione di chiavi rifiuta la modifica prima della pubblicazione.

## Chiave della cache bytecode (`CPP-01`) e opzioni di compilazione incrementale

- **Cache bytecode su file (`vs-env-vsbc-v2`)**: la chiave della cache su file dell'SDK C++ (`vs-env-vsbc-v2`) incorpora la politica di compilazione effettiva completa (definizioni, macro predefinite, radici di import/stdlib, politiche sugli import circolari e sull'accesso di progetto ed estensioni di compilazione attive), e il relativo sidecar `vs-env-proof-v1` registra `ver=3` (`CompileInputProofVersion = 3`; le voci legacy `ver=2` si invalidano automaticamente e vengono ricompilate). Quando la compilazione produce avvisi, l'engine ricade sulla compilazione da sorgente affinché gli avvisi non vadano mai persi silenziosamente tra esecuzioni in cache (`CPP-01`).
- **Riutilizzo incrementale e compilazione parallela (`FCompileReuseSession` / `FCompileOptions`)**: `FCompileOptions` aggiunge `MaxParallelCompileThreads`, `IncrementalCacheDirectory` e `IncrementalCacheMaxBytes` (predefinito 64 MiB) rigorosamente in coda con valori predefiniti, preservando l'inizializzazione aggregata e l'ABI C Interop `0x102`. Qualsiasi mancata corrispondenza della cache `VSIC v3`, shard legacy `VSIC v1`/`v2`, corruzione, processore con `Cacheable = false`, avviso o directory non scrivibile ricade silenziosamente sulla compilazione in memoria.

<!-- docs-navigation -->

---

[Documentazione utente](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../en-US/embedding.md) · [de-DE](../de-DE/embedding.md) · [es-ES](../es-ES/embedding.md) · [fr-FR](../fr-FR/embedding.md) · [it-IT](embedding.md) · [ja-JP](../ja-JP/embedding.md) · [ko-KR](../ko-KR/embedding.md) · [pt-BR](../pt-BR/embedding.md) · [ru-RU](../ru-RU/embedding.md) · [zh-CN](../zh-CN/embedding.md) · [zh-TW](../zh-TW/embedding.md)
