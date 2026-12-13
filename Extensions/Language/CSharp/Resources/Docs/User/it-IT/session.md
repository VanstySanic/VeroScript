# Sessioni e runtime C#

## Distribuzione

Fai riferimento al pacchetto `VeroScript.CSharp` e distribuisci una libreria
condivisa `VeroScriptInterop` attendibile per il sistema operativo e
l'architettura in uso. Il pacchetto gestito non installa un runtime .NET né
asset nativi per RID. Se la libreria nativa non si trova in una directory sicura
del loader, imposta `VEROSCRIPT_INTEROP_LIBRARY` su un percorso assoluto. I
percorsi di libreria relativi vengono rifiutati per evitare ambiguità di ricerca
nella directory di lavoro. Imposta questo percorso prima della prima chiamata
all'SDK. Le chiamate successive riutilizzano la libreria nativa selezionata.

Il pacchetto fornisce asset gestiti per .NET 8 e .NET 9. L'host sceglie la
distribuzione framework-dependent o self-contained; la libreria nativa deve
comunque corrispondere all'architettura del processo.

## Configurazione

`VeroScriptConfiguration` include:

| Proprietà | Significato |
| --- | --- |
| `ImportPaths` | Percorsi aggiuntivi di ricerca dei moduli. |
| `ImplicitImportPaths` | File importati implicitamente in ogni modulo sorgente. |
| `ScriptArguments` | Argomenti passati a `main(string[] args)`. |
| `Defines` | Macro di tipo oggetto o definizioni di compilazione condizionale. |
| `StandardLibrarySearchPaths` | Radici aggiuntive della libreria standard. |
| `SourceOverlays` | Sostituzioni in memoria di percorso/sorgente. |
| `PredefinedMacros` | Macro strutturate in stile host. |
| `BytecodeCacheDirectory` e `UseBytecodeCache` | Posizione e interruttore della cache bytecode. |
| `MaxCallDepth` | Limite di ricorsione per esecuzione; zero usa il valore predefinito del runtime. |
| `MaxInstructions` | Numero massimo di istruzioni eseguite su VM e percorsi JIT controllati idonei; zero significa illimitato. |
| `TimeoutMilliseconds` | Limite di esecuzione in tempo reale; zero significa illimitato. |
| `EnableExecutionControl` | Abilita l'annullamento cooperativo per la sessione. |
| `CapabilityPolicyEnabled` | Abilita la policy sugli effetti collaterali della libreria standard. |
| `AllowedScriptCapabilities` | Concede le capacità per file, ambiente, console e creazione di task quando la policy è abilitata. |
| `ExecutionBackend` | `Vm`, `Mixed` (predefinito) o `Jit`. |
| `AllowCircularImports` | Indica se i grafi di moduli ciclici sono consentiti. |
| `AllowProjectWideAccess` | Indica se le dichiarazioni non esportate sono condivise a livello di progetto. |

Applica la configurazione prima di caricare il sorgente:

```CSharp
session.ApplyConfiguration(new VeroScriptConfiguration
{
	ImportPaths = ["modules"],
	ScriptArguments = ["release"],
	ExecutionBackend = VeroScriptExecutionBackend.Mixed,
	UseBytecodeCache = true,
	AllowCircularImports = true,
});
```

## Caricamento, esecuzione e chiamata

`LoadSource` compila un buffer sorgente in memoria e `LoadFile` carica un file.
`Run(VeroScriptRunMode.Script)` inizializza il modulo e invoca `main`; `Eval`
usa il percorso di valutazione incrementale. `EvalOnce` esegue l'inizializzazione
senza `main` e consente l'esecuzione JIT dell'inizializzatore con un backend
selezionato. Le sessioni ordinarie inizializzano stato nuovo ad ogni esecuzione;
le sessioni con hot reload trattengono le variabili globali inizializzate e
utilizzano la VM per l'inizializzazione trattenuta. Questa modalità richiede
`VeroScriptCapabilities.EvalOnce`; i runtime più vecchi generano
`NotSupportedException` prima dell'esecuzione. Una sessione può anche caricare o
ricaricare un `VeroScriptPackage`. `Clear` scarta lo stato del programma caricato
e `SetInput` fornisce il buffer utilizzato dalle funzioni di input della libreria
standard per l'esecuzione successiva.

Dopo il caricamento, usa `IsLoaded` per ispezionare lo stato della sessione e
usa `CallFunction`, `CallMethod`, `Construct`, `GetField`, `SetField`,
`GetGlobal` e `SetGlobal`. L'overload che accetta un `VeroScriptValue` di
destinazione evita di allocare un wrapper di ritorno separato quando l'host ne
possiede già uno.

Usa `HasFunction` e `HasMethod` prima di chiamate opzionali. Abilita
esplicitamente il ricaricamento del sorgente con conservazione dello stato prima
di chiamare `Reload`:

```CSharp
session.HotReloadEnabled = true;
var reloaded = session.Reload();
```

Chiama `GetReloadStatus()` sul thread creatore dopo `Reload`, `ReloadPackage` o
l'esecuzione che inizializza la sostituzione. `Pending` significa che il
candidato è in attesa di inizializzazione, `RolledBack` ripristina la
generazione precedente e `AppliedWithErrors` indica che il candidato è stato
confermato prima di un errore successivo. Ispeziona `CommittedGeneration` e
`OperationId` per identificare l'esito. Per `ResetRequired`, chiama `Clear` e
ricarica il programma. Ricrea la sessione se non può essere svuotata. Questa
query preserva la diagnostica e richiede `VeroScriptCapabilities.ReloadStatus`.

Quando un resolver di backend rifiuta `ApplyConfiguration`, genera `VeroScriptException` con il motivo nativo e preserva la precedente policy di annullamento. Anche una modifica rifiutata di `HotReloadEnabled` genera un'eccezione. Ispeziona `GetReloadStatus()` e segui l'istruzione di ripristino segnalata. Gli errori di annullamento segnalano l'operazione di annullamento e il relativo stato nativo. Quando il controllo dell'esecuzione è disabilitato, l'errore nativo precedente rimane disponibile per il thread creatore.

`VeroScriptRunResult` segnala `Success`, `ExitRequested`, `ExitCode` e il
conteggio della diagnostica. Gli errori di compilazione e di script/runtime
vengono normalmente restituiti come `Success == false`. Anche un rifiuto nativo
di proprietà può restituire un'esecuzione fallita con diagnostica strutturata;
controlla il risultato e `GetDiagnostics()`. Altri errori di stato nativi
generano `VeroScriptException`; le verifiche gestite su argomenti, ciclo di vita
e compatibilità ABI generano le corrispondenti eccezioni gestite.

## Limiti di esecuzione, annullamento e capacità

`MaxInstructions` e `TimeoutMilliseconds` sono limiti cooperativi per singola
esecuzione; zero disabilita il limite corrispondente. La VM e i percorsi JIT
controllati idonei preservano il conteggio delle istruzioni, i limiti,
l'annullamento e le restrizioni sulle capacità. La modalità `Mixed` governata
usa per impostazione predefinita la VM; abilita
`VeroScriptJitPolicy.EnableControlledMixed` solo dopo aver misurato il carico di
lavoro di destinazione. La selezione esplicita di `Jit` è indipendente da questo
interruttore. I punti di ingresso non supportati o con preferenza VM mantengono
il fallback sulla VM governata. Un limite o una richiesta di annullamento non
termina forzatamente un callback host nativo o gestito già in esecuzione.

Quando `EnableExecutionControl` è true, chiama `RequestCancellation()` per
richiedere l'annullamento dell'esecuzione attiva. È thread-safe ed è l'unica
operazione di sessione che può essere chiamata da un thread non proprietario.
Mantieni attiva la sessione fino al ritorno della chiamata. La richiesta è
cooperativa e può essere osservata solo nei punti sicuri di esecuzione.
L'applicazione riuscita di una configurazione reimposta il token di annullamento
della sessione, consentendo di preparare la sessione per un'altra esecuzione
dopo un annullamento.

Quando `CapabilityPolicyEnabled` è true, solo i flag in
`AllowedScriptCapabilities` sono disponibili per gli effetti collaterali della
libreria standard: `FileRead`, `FileWrite`, `FileDelete`, `EnvironmentRead`,
`EnvironmentWrite`, `ConsoleInput`, `ConsoleOutput`, `TaskSpawn` e
`ProcessDirectoryChange`. `chdir` richiede sia `EnvironmentWrite` sia
`ProcessDirectoryChange`. La policy copre i built-in; i callback host rimangono
responsabili della propria autorizzazione. Con la policy disabilitata, questi
built-in mantengono il comportamento predefinito che consente tutto.

## Diagnostica e localizzazione

Usa `GetDiagnostics()` per i record strutturati e
`GetDiagnosticArguments(index)` per i segnaposto del catalogo. `FormatDiagnostic`
formatta un record nella lingua corrente del processo. `VeroScriptRuntime`
espone `AbiVersion`, `RuntimeVersion`, `HostPlatform`, `Capabilities`,
`CurrentLanguage` e il JSON delle lingue disponibili. `GetLastError()` restituisce
il testo di errore più recente a livello di sessione quando un errore di
trasporto o dell'adattatore richiede ulteriore contesto.

```CSharp
VeroScriptRuntime.CurrentLanguage = "zh-CN";
var diagnostic = session.FormatDiagnostic(0);
```

I messaggi runtime utilizzano il catalogo selezionato. Gli errori esclusivi
dell'adattatore e i segnaposto di fallback utilizzano testo in inglese.

## Backend e policy JIT

`Mixed` utilizza la compilazione JIT per le funzioni supportate e il fallback VM
per il resto. `Jit` richiede la compilazione eager ma non è una modalità rigorosa
senza fallback; `Vm` è solo interprete. Un debugger collegato forza l'esecuzione
in VM. L'hot reload utilizza la VM per l'inizializzazione trattenuta. Le chiamate
idonee possono utilizzare il backend JIT selezionato.

```CSharp
session.SetJitPolicy(new VeroScriptJitPolicy(
	MixedHotCallThreshold: 2,
	MaxCompileAttempts: 256,
	MaxCachedEntries: 256,
	EagerCompileBudget: 64));
VeroScriptJitStats stats = session.GetLastJitStats();
```

Le statistiche descrivono l'attività di compilazione, dispatch, fallback, budget
e fast-path per l'esecuzione più recente. `DirectNativeCalls` conta le chiamate
JIT nell'ambito della generazione che hanno raggiunto un altro punto di ingresso
nativo senza passare attraverso il bridge dei valori della VM. Si tratta di
contatori diagnostici, non di garanzie prestazionali. Misura esecuzioni normali
non di debug con input fissi e tieni conto del warm-up.

### Capacità e contatori JIT nativi

`NativeLeafExecutions`, `NativeCfgExecutions`, `BridgeExecutions`,
`LinearExecutions` e `VmTrampolineExecutions` contano i punti di ingresso
eseguibili ordinari effettivi durante l'esecuzione più recente, inclusi quelli
che terminano con errori o trasferimenti di controllo. Le corrispondenti
proprietà `*Entries` contano gli artefatti generati. Una cache calda può eseguire
senza compilare; `GetJitCacheStats().CompileAttempts` rimane cumulativo per il
contesto cache trattenuto. `ScalarNativeFastPathCalls` conta le chiamate native
host; le chiamate dirette e i kernel per cicli tipizzati sono eventi annidati,
quindi non sommarli ai punti di ingresso ordinari. I runtime compatibili più
vecchi restituiscono zero per i contatori che non forniscono. Si tratta di
statistiche aggregate; la diagnostica JIT opzionale per funzione rimane parte
dell'API nativa Core/C++.

`CostModelVmFallbacks` è il sottoinsieme di `Fallbacks` selezionato
deliberatamente quando si prevede che un percorso compilato valido costi più
della VM; non è un errore di compilazione né una modifica alla semantica dello
script. `NativeTypedLoopExecutions` conta le invocazioni dei kernel nativi per
cicli tipizzati, incluse le invocazioni che segnalano un errore runtime visibile
dal sorgente. Non è un contatore di successi. Controlla separatamente
`session.GetJitBackendInfo().CapabilityFlags` per
`VeroScriptJitBackendCapabilities.NativeCode` e
`VeroScriptJitBackendCapabilities.NativeTypedLoops`. Non dedurre nessuna delle
due capacità da `HostPlatform` o da un contatore diverso da zero.

La capacità `ControlledExecution` del backend segnala il supporto per
l'esecuzione JIT controllata. `ControlledNativeExecutions` conta le invocazioni
controllate di punti di ingresso nativi e `AotExecutions` conta le invocazioni di
punti di ingresso AOT. Né il supporto né l'attivazione tramite policy garantiscono
che un particolare punto di ingresso venga eseguito nativamente.

### Cache riutilizzabile del codice di sessione

Questa cache è separata dalla cache bytecode. Quando
`VeroScriptRuntime.Capabilities` include `SessionJitCache`, usa
`SetJitCacheLimits`, `GetJitCacheLimits` e `GetJitCacheStats` per governare il
codice compilato trattenuto dalle esecuzioni di sessione idonee.
`VeroScriptJitPolicy.ReuseSessionCode` è `true` per impostazione predefinita.
Valori pari a zero per `MaxCompileAttempts` o `MaxCachedEntries` significano
conteggi illimitati, anche nel contesto trattenuto; restano comunque validi i
limiti in byte per il codice nativo e il payload completo. Il riutilizzo richiede
un backend effettivo diverso da VM e una revisione stabile per i binding delle
funzioni native. Modifiche ai binding o ai callback invalidano il contesto.
L'esecuzione governata può riutilizzare un contesto con requisiti di governance
corrispondenti. I valori predefiniti sono 8 MiB di codice nativo e 32 MiB di
payload totale trattenuto; zero non consente alcuna conservazione della risorsa
corrispondente. Le statistiche della cache sono valori cumulativi stabilizzati
per il contesto cache corrente, non contatori di memoria in tempo reale o a
livello di processo. Modificare policy, limiti della cache, backend,
configurazione, generazione del modulo, binding o stato di
hot-reload/osservabilità invalida quel contesto; il raggiungimento di un limite
di risorse ricade in modo sicuro sulla VM senza modificare la semantica dello
script.

## Threading e callback

Le sessioni hanno affinità con il thread creatore. I callback degli script
possono arrivare contemporaneamente dai thread worker della VM, quindi
sincronizza lo stato gestito condiviso. I callback di output, diagnostica e
mutazione non possono segnalare errori attraverso l'ABI; le loro eccezioni
vengono contenute. Le eccezioni di funzioni host, intercettori, factory
generiche e serializzazione vengono convertite in errori del callback.

## Selezione indipendente della VM

<a id="vm-execution-domain"></a>

Il prodotto Interop standard assembla esplicitamente la VM bytecode. La selezione
della VM è indipendente da `ExecutionBackend` e dalla selezione JIT. Sul thread
creatore inattivo, usa `SetVmBackend(path)` per selezionare un file o una
directory di libreria interprete compatibile; null o stringa vuota cancella la
selezione. Una sostituzione fallita preserva la scelta precedente.
`GetVmBackendInfo()` copia identità, versione, target, percorso della libreria,
capacità VM grezze e stato selezionato/congelato. Le selezioni statiche hanno un
percorso di libreria vuoto. I bit di capacità VM descrivono bytecode (1),
governance (2), debug (4), hot reload (8) e cleanup (16), indipendentemente dai
flag di capacità del processo.

Verifica `VeroScriptCapabilities.VmBackendSelection`; i runtime più vecchi con la
stessa ABI privi di questa funzionalità generano `NotSupportedException` prima di
chiamare le esportazioni opzionali. L'esecuzione confermata congela il dominio,
inclusi JIT ed estensioni di compilazione. `Clear` e reload non lo scongelano:
crea una nuova sessione per modificare una scelta congelata. Cancellare la
selezione non ripristina la VM del prodotto e può lasciare l'esecuzione priva di
interprete. Le istantanee dei metadati gestiti rimangono leggibili dopo la
sostituzione o l'eliminazione.

## Selezione esplicita del JIT

La policy di esecuzione e la selezione del backend sono separate. Senza un ambiente di moduli installato, il Runtime non fornisce alcun modulo predefinito: mixed utilizza la VM senza un backend selezionato; jit forzato fallisce prima dell'esecuzione. Seleziona un file o una directory di libreria compatibile installato indipendentemente con `VeroScriptSession.SetJitBackend(path)` mentre la Session è inattiva sul proprio thread proprietario. `SetJitBackend(null)` / `SetJitBackend("")` disabilita la selezione. Una sostituzione fallita preserva il backend precedente. Usa `GetJitBackend()` / `GetJitBackendInfo()` per l'identità e le capacità native effettivamente selezionate; `backend-services` da solo rappresenta il contratto di servizio del Core. L'esecuzione governata segue la policy JIT controllata descritta sopra. Il rilevamento di file/directory e le regole ABI sono descritti nella guida JIT.

[JIT](../../../../../../../Modules/Execution/VeroScriptAsmJit/Resources/Docs/User/it-IT/index.md)

```CSharp
using var session = new VeroScriptSession();
session.SetJitBackend("/absolute/path/to/Jit");
session.LoadSource("int main(){ return 0; }");
var result = session.Run();
```

<a id="jit-backend-capabilities"></a>

Interroga `session.GetJitBackendInfo().CapabilityFlags` con `VeroScriptJitBackendCapabilities` per il backend selezionato. `Capabilities` preserva la maschera nativa grezza, inclusi i bit sconosciuti. L'istantanea possiede le proprie stringhe e sopravvive alla sostituzione del backend o all'eliminazione della sessione. Senza alcun backend selezionato, i relativi flag sono `None`. `VeroScriptRuntime.Capabilities` a livello di runtime segnala i servizi Core piuttosto che le funzionalità native del backend selezionato.

<a id="diagnostic-translation"></a>

`VeroScriptRuntime.Translate(englishMessage)` traduce una diagnostica usando la lingua e i cataloghi correnti a livello di processo. I messaggi sconosciuti, inclusi i caratteri NUL incorporati, vengono restituiti invariati; un input vuoto restituisce una stringa vuota. Input null e UTF-16 non valido vengono rifiutati. Il binding copia il buffer UTF-8 di proprietà del modulo da `vs_interop_locale_translate` in una stringa gestita e lo rilascia con `vs_interop_buffer_destroy` sia in caso di successo sia in caso di errore.

<a id="session-disposal"></a>

## Eliminazione della sessione

Dopo che `VeroScriptSession.Dispose()` ha avuto successo, il wrapper gestito rifiuta qualsiasi ulteriore utilizzo. Una chiamata nativa o una procedura di chiusura già in corso può continuare a recapitare callback fino al proprio ritorno. Mantieni disponibile lo stato dell'applicazione utilizzato da tali callback fino a quel momento. Continuano ad applicarsi le regole del thread creatore e dei valori in prestito.

## Eliminazione dei callable trattenuti

<a id="callable-disposal"></a>

`VeroScriptCallable.Dispose()` invalida immediatamente il wrapper gestito. Se è attiva un'invocazione, la distruzione nativa viene rinviata fino al ritorno dell'ultima invocazione attiva. L'eliminazione non attende dietro l'esecuzione nativa, quindi un callback può attendere che un altro thread elimini questo wrapper. Le invocazioni sullo stesso wrapper rimangono serializzate. Questa regola del ciclo di vita non allenta i controlli sul thread proprietario né il requisito di serializzare esternamente l'accesso alla sessione.

## Servizi di annotazione e gravità della diagnostica

`VeroScriptRuntime.CompileCapabilities` segnala i servizi di compilazione indipendentemente dalle capacità di esecuzione e JIT. `AnnotationProcessing` abilita `SetAnnotationProcessingService(nint)` con un handle di servizio opaco e valido fornito da un'estensione nativa. Collega o rimuovi il servizio sul thread creatore mentre la sessione è inattiva; `0` lo rimuove. La sessione copia la configurazione, quindi il chiamante può rilasciare il proprio handle dopo il collegamento. `ApplyConfiguration` preserva il servizio. Mantieni validi il codice del processore e i dati dei callback fino al loro ultimo utilizzo. I runtime più vecchi con la stessa ABI segnalano `None` e rifiutano questa operazione con `NotSupportedException`.

`GetDiagnostics()` preserva `Severity`: `Error`, `Warning`, `Information` o `Hint`. Un conteggio diagnostico diverso da zero non implica il fallimento della compilazione: avvisi, informazioni e suggerimenti del processore possono accompagnare `Success == true`. I runtime più vecchi privi della query di gravità rimangono leggibili e segnalano `Error`.

## Callback console dell'host

`VeroScriptSessionOptions.ConsoleQuery` segnala `VeroScriptConsoleInfo`: terminale di output, supporto di colore/cursore/pulizia e conteggi visibili di colonne/righe. Dimensioni non positive indicano valore sconosciuto. I controlli richiedono sia una query sia `ConsoleControl`; omettere uno dei due lascia i controlli non supportati. `ConsoleControl` riceve `VeroScriptConsoleOperation` e due interi: colori ANSI primo piano/sfondo `0..15` oppure `-1` predefinito; modalità di pulizia riga dopo/prima/tutto `0/1/2`; colonna/riga in base zero; visibilità del cursore `0/1` nel primo argomento. Gli argomenti inutilizzati sono zero.

`ConsoleWrite` riceve il testo esatto di `std::console::write`, incluso NUL incorporato, senza ritorno a capo aggiunto. Ometterlo mantiene l'output `Print` bufferizzato. Restituisci `true` solo dopo il completamento sincrono riuscito. Le eccezioni nella query segnalano assenza di capacità; le eccezioni di controllo restituiscono fallimento; `false` o un'eccezione dal callback di scrittura fa fallire l'esecuzione dello script.

I callback rimangono radicati fino alla distruzione della sessione, possono essere eseguiti contemporaneamente sui worker della VM e devono sincronizzare lo stato condiviso. Il runtime può reimpostare lo stile e mostrare il cursore al confine di esecuzione, anche dopo un errore o un annullamento. Non eliminare la sessione né rientrare nelle normali operazioni di sessione da questi callback. L'input da terminale è indipendente dalle capacità di output. I nuovi callback richiedono un runtime nativo corrispondente; i runtime più vecchi con la stessa ABI preservano l'output per riga ma ignorano i callback console aggiuntivi.

Gli script caricati tramite l'SDK C# possono utilizzare alias primitivi nella reflection eseguibile e nelle firme callable, inclusi contenitori di valori annidati e archiviazione per riferimento. Ad esempio, `array<long>` può essere richiesto come `array<int64>`. Ciò non allenta segno, larghezza degli interi, identità degli oggetti o constness dei riferimenti. L'esecuzione da sorgente e da pacchetto serializzato utilizza gli stessi controlli del Core.

I callback dei protocolli host (`Clone`, `Equals`, `Hash`, factory di sottoclassi) rimangono radicati fino al rilascio del loro ultimo valore nativo associato, anche dopo l'eliminazione della sessione e su un altro thread. I callback non devono accedere alla sessione eliminata. Fornire callback di protocollo gestiti richiede l'esportazione nativa opzionale di conservazione dei callback; i runtime più vecchi con la stessa ABI generano `NotSupportedException` prima della registrazione. Se la conservazione fallisce dopo la registrazione del protocollo, la sessione viene chiusa per evitare dati di callback non validi. Il rollback della factory generica rilascia una sola volta le radici trasferite o gestite.

## Servizi generali di compilazione e ambienti di moduli

`SetCompileProcessingService(nint)` collega una pipeline di compilazione dell'SDK nativo e richiede `CompileCapabilities.GeneralProcessing`; `0` la rimuove. Chiamalo sul thread creatore di una sessione inattiva con un handle opaco valido. La sessione copia la configurazione, quindi il chiamante può poi rilasciare il proprio handle. `ApplyConfiguration` ordinaria preserva il servizio. Il codice del processore e i dati dei callback devono sopravvivere al loro ultimo utilizzo.

`ApplyConfiguration(configuration, moduleEnvironment)` seleziona esplicitamente un'istantanea immutabile dell'SDK nativo e richiede `Capabilities.ModuleEnvironment`. `0` la rimuove; l'overload a un argomento preserva la selezione. Chiamalo sul thread creatore di una sessione inattiva. Dopo il successo, la sessione trattiene l'istantanea e il chiamante può rilasciare il proprio handle. Chiama `Clear()` prima di cambiare istantanea. I cataloghi di proprietà dell'ambiente vietano registrazioni locali e importazioni di cataloghi; prepara invece un'istantanea nativa combinata. I binding locali in conflitto vengono rifiutati prima che cambino configurazione o stato di annullamento. Mantieni caricati i moduli nativi di provider, binding e processori fino al loro ultimo utilizzo. I runtime più vecchi non supportati generano `NotSupportedException`.

## Argomenti per la selezione del backend di sessione

`VeroScriptSession.SetVmBackend` / `SetJitBackend`

Questi setter della Session accettano un file/directory compatibile oppure un ID backend installato quando l'ambiente di moduli fornito mette a disposizione il proprio resolver. `auto` richiede candidati dell'ambiente; per la VM può usare il fallback trattenuto del prodotto. `none` o una stringa nativa vuota disabilita la selezione; `null` / `""` corrispondono a quella richiesta vuota. Su una nuova sessione, omettere un'impostazione di backend consente la selezione dall'ambiente; ciò differisce dalla cancellazione esplicita dell'impostazione. Quando si riconfigura una sessione esistente, omettere la selezione VM preserva il suo dominio di esecuzione. Una selezione esplicita fallita preserva il backend precedente. Imposta sul thread creatore inattivo; le modifiche VM devono precedere l'esecuzione perché il dominio rimane congelato dopo Clear/reload. La selezione JIT rimane indipendente dalla policy di esecuzione VM/Mixed/JIT.

Le regole unificate per la selezione automatica, esplicita e disabilitata sono documentate in [Selezione del backend di servizio](../../../../../../../VeroScript/Resources/Docs/User/it-IT/introduction.md#backend-selection).

`VeroScriptRuntime.CompileCapabilities` utilizza `VeroScriptCompileCapabilities`, separatamente dalle capacità di esecuzione. I runtime più vecchi con la stessa ABI privi della query segnalano `VeroScriptCompileCapabilities.None`. `GetJitBackendInfo().CapabilityFlags` utilizza `VeroScriptJitBackendCapabilities`, incluso `DirectScalarCalls`; questi flag descrivono il supporto del backend anziché dimostrare che un punto di ingresso nativo sia stato eseguito. `VeroScriptDiagnostic.Severity` classifica ogni diagnostica strutturata.

<!-- docs-navigation -->

---

[Documentazione utente](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../en-US/session.md) · [de-DE](../de-DE/session.md) · [es-ES](../es-ES/session.md) · [fr-FR](../fr-FR/session.md) · [it-IT](session.md) · [ja-JP](../ja-JP/session.md) · [ko-KR](../ko-KR/session.md) · [pt-BR](../pt-BR/session.md) · [ru-RU](../ru-RU/session.md) · [zh-CN](../zh-CN/session.md) · [zh-TW](../zh-TW/session.md)
