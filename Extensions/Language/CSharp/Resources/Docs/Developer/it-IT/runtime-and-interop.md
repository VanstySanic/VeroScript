# Runtime C# e adattatore Interop

## Statistica dei cicli tipizzati

`NativeTypedLoopExecutions` conta le invocazioni dei kernel nativi per cicli tipizzati, inclusa un'invocazione che termina dopo aver segnalato un errore runtime visibile dal sorgente. È un contatore di osservabilità dell'esecuzione, non un contatore di successi.

`VeroScriptCSharp` è un wrapper gestito sopra `VeroScriptInterop`. Il wrapper
gestisce conversioni ergonomiche, lease, radici dei callback ed eccezioni
gestite; l'ABI C gestisce layout nativo, valori di stato e regole del ciclo di
vita.

## Gate di compatibilità

`VeroScriptRuntime` espone versione ABI, versione semantica del runtime,
piattaforma host, bit di capacità, lingua corrente, JSON delle lingue
disponibili e operazioni di caricamento/unione dei cataloghi. `EnsureCompatible()`
è il gate di ingresso gestito. La versione ABI e la versione semantica del
prodotto sono valori distinti e non devono mai essere combinati in un'unica
stringa di versione visualizzata.

`EnsureCompatible()` confronta il valore ABI completo con `SupportedAbiVersion`, attualmente `0x00000102` (0.1.2). Qualsiasi discrepanza genera `NotSupportedException`; una versione principale corrispondente o un'ABI numericamente più recente non è sufficiente. Mantieni allineati `NativeMethods.AbiVersion`, l'header nativo, il contratto API pubblico e la documentazione del pacchetto quando l'ABI cambia.

`LoadCatalogDirectory` sostituisce l'albero dei cataloghi runtime dopo averne
validato la base `en-US`. `MergeCatalogDirectory` aggiunge un albero validato ai
cataloghi correnti e può consentire esplicitamente la sovrascrittura di ID
esistenti. Un host gestito deve scegliere deliberatamente tra sostituzione e
estensione; non deve emulare l'unione dei cataloghi copiando file JSON in una
directory di output o codificando un elenco statico di lingue.

## Sessione e handle

`VeroScriptSession` possiede l'handle nativo della sessione e le radici gestite
registrate. Le operazioni di sessione devono rispettare le regole sottostanti di
stato inattivo/in esecuzione e del thread creatore. `VeroScriptValue` può
possedere un valore nativo o esporre una vista in prestito dentro un
`BorrowScope`; i valori in prestito non possono uscire dall'ambito.
`VeroScriptPackage` possiede un handle di pacchetto, espone i metadati del
pacchetto e i byte canonici firmati e tiene traccia del fatto che il modulo
compilato sia ancora disponibile per il caricamento.

`VeroScriptCallable` registra un thread proprietario quando richiesto.
L'eliminazione durante un'invocazione attiva viene rinviata finché la chiamata
nativa non rilascia l'handle. Ciò protegge solo il ciclo di vita e non rende
lecita l'invocazione cross-thread.

## Marshalling

L'adattatore esegue il marshalling esplicito di interi a larghezza fissa, valori
in virgola mobile, booleani, stringhe UTF-8, wide string, enum, oggetti host,
buffer, array, mappe, insiemi, code, stack, deque e canali. Gli helper
UTF-8/UTF-16 e i lease di buffer nativi devono preservare la proprietà e copiare
una vista in prestito prima che il relativo proprietario venga rilasciato.

Le eccezioni gestite vengono catturate ai confini dei callback nativi e
convertite nel canale di errore ABI. Non devono attraversare un frame di callback
C senza gestione.
## Domini di esecuzione VM

Consulta [Sessioni e runtime C# — Selezione indipendente della VM](../../User/it-IT/session.md#vm-execution-domain).

## Configurazione, annullamento e JIT

`VeroScriptConfiguration` viene applicata prima di caricare o eseguire una
sessione. I suoi campi di esecuzione sono `MaxCallDepth`, `MaxInstructions`,
`TimeoutMilliseconds`, `EnableExecutionControl`, `CapabilityPolicyEnabled`,
`AllowedScriptCapabilities` e `ExecutionBackend`, oltre agli overlay dei sorgenti
e alla policy di importazione. Valori pari a zero per istruzioni e timeout
lasciano quel limite illimitato. Quando la policy delle capacità è abilitata, i
flag consentiti governano gli effetti collaterali della libreria standard su
file, ambiente, console e task; la VM deve applicare la restrizione prima che
qualsiasi punto di ingresso JIT possa aggirarla.

`RequestCancellation` contrassegna l'oggetto nativo di controllo dell'esecuzione
ed è sicura da chiamare da un thread non proprietario. È cooperativa e non
interrompe un callback già in esecuzione nel codice nativo o gestito.
`SetJitPolicy` applica le impostazioni di compilazione adattiva e invalida lo
stato compilato riutilizzabile. `GetLastJitStats` restituisce il delta
dell'esecuzione più recente. Le invocazioni ordinarie idonee di `CallFunction`
riutilizzano per impostazione predefinita il codice compilato su nuove istanze VM;
le variabili globali e gli oggetti dello script non persistono tra una chiamata e
l'altra. Imposta `VeroScriptJitPolicy.ReuseSessionCode` su false per
disabilitare il riutilizzo. Il riutilizzo richiede un backend effettivo non VM e
un catalogo di binding nativo con revisione. Le modifiche ai binding, agli
osservatori o alla generazione del programma invalidano il codice trattenuto.
L'esecuzione governata può riutilizzare un contesto con requisiti di governance
corrispondenti. Budget pari a zero per tentativi di compilazione o voci nella
cache indicano conteggi illimitati; restano comunque validi i limiti in byte per
il codice nativo trattenuto e il payload completo.

L'esecuzione `Mixed` governata usa per impostazione predefinita la VM. Abilita
`VeroScriptJitPolicy.EnableControlledMixed` solo dopo aver misurato il carico di
lavoro di destinazione. La selezione esplicita di `Jit` è indipendente da questo
interruttore. I punti di ingresso non supportati o con preferenza VM mantengono
il fallback sulla VM governata. La capacità `ControlledExecution` del backend
segnala il supporto, mentre `ControlledNativeExecutions` e `AotExecutions`
segnalano le effettive invocazioni controllate native e AOT.

`SetJitCacheLimits` e `GetJitCacheLimits` controllano i limiti per il codice
nativo e per il payload completo trattenuto. I valori predefiniti sono 8 MiB e
32 MiB; zero non consente alcuna conservazione di quella risorsa.
`GetJitCacheStats` restituisce i tentativi di compilazione cumulativi, i byte
trattenuti stabilizzati e il latch del limite di risorse per il contesto cache
corrente. Non è un contatore in tempo reale o di picco della memoria del
processo. Questi metodi opzionali richiedono
`VeroScriptCapabilities.SessionJitCache` e generano `NotSupportedException`
quando un runtime compatibile distribuito separatamente ne è privo.
L'inizializzazione trattenuta utilizza la VM. Le chiamate idonee nella stessa
generazione possono riutilizzare il codice compilato. `GetReloadStatus()` legge
l'istantanea nativa dell'operazione e della generazione sul thread creatore
quando `VeroScriptCapabilities.ReloadStatus` è disponibile.

## Operazioni di sessione

La sessione gestita supporta `LoadSource`, `LoadFile`, `LoadPackage`, `Reload`,
`ReloadPackage`, `BuildPackageFile`, `Run`, diagnostica, input, controlli di
esistenza di funzioni e metodi, `CallFunction`, `CallMethod`,
`CallMethodBypassingInterceptor`, `Construct`, accesso a campi/globali e
`ApplyClassDefaults`. La forma di bypass salta solo l'intercettore di ingresso;
le chiamate annidate effettuate dal corpo invocato rimangono intercettabili.

L'integrazione host include la registrazione di funzioni, annotazioni, tipi e
membri host, protocolli, alias di tipo, tipi host generici, intercettori di
istanza, gestori di mutazione e serializzatori esterni. I JSON di reflection e di
binding sono output di ispezione. `VeroScriptValue` espone inoltre operazioni su
sequenze, mappe, insiemi e canali, mentre `VeroScriptCallable` trattiene e invoca
una funzione secondo la policy configurata per il thread proprietario e il ciclo
di vita weak-`this`.

## Diagnostica e ciclo di vita gestito

`GetDiagnostics`, `GetDiagnosticArguments` e `FormatDiagnostic` preservano l'ID
del messaggio strutturato, l'etichetta del file, le coordinate nel sorgente e gli
argomenti di sostituzione. `VeroScriptRunResult` segnala successo
dell'esecuzione, stato di uscita, codice di uscita e conteggio della diagnostica;
i chiamanti non devono sostituire il risultato con un messaggio stampato. I
valori in prestito scadono con il proprio `BorrowScope`, le eccezioni dei
callback vengono catturate e rigenerate dopo l'enumerazione nativa e i buffer
nativi vengono copiati prima che il loro lease venga rilasciato.
## Mappatura delle statistiche JIT

L'istantanea gestita VeroScriptJitStats preserva la separazione tra percorsi
rapidi scalari, tipi di ingresso trampoline e chiamate native annidate dirette.
DirectNativeCalls non è un conteggio di compilazioni e non deve essere combinato
con ScalarNativeFastPathCalls. Questi valori descrivono l'istantanea dell'ultima
esecuzione; non cambiano il backend richiesto né stabiliscono un nuovo contratto
ABI/di versione. I punti di ingresso non supportati o protetti continuano a
ricadere sulla VM. `CostModelVmFallbacks` è il sottoinsieme di `Fallbacks`
selezionato perché si prevede che un percorso compilato valido costi più della
VM. `NativeTypedLoopExecutions` conta le invocazioni dei kernel, incluse quelle
che terminano dopo un errore runtime visibile dal sorgente; non è un conteggio di
successi. Verifica rispettivamente `VeroScriptJitBackendCapabilities.NativeCode` e
`VeroScriptJitBackendCapabilities.NativeTypedLoops`; nessuna delle due capacità
può essere dedotta da `HostPlatform`. `VeroScriptJitCacheStats` ha un ciclo di
vita diverso: descrive il contesto riutilizzabile cumulativo e stabilizzato e
viene reimpostato quando policy, limiti, backend, modulo o stato rilevante di
osservabilità host invalidano quel contesto.

Consulta [Sessioni e runtime C# — Selezione esplicita del JIT](../../User/it-IT/session.md#jit-backend-capabilities).

Consulta [Sessioni e runtime C# — Selezione esplicita del JIT](../../User/it-IT/session.md#diagnostic-translation).

## Eliminazione dei callable trattenuti

Consulta [Sessioni e runtime C# — Eliminazione dei callable trattenuti](../../User/it-IT/session.md#callable-disposal).

Contrassegna le chiamate native che possono eseguire callback gestiti con `NativeLifetime(..., mayInvokeCallbacks: true)`, incluse le chiamate che rilasciano valori e attivano la pulizia degli script. Dopo una chiusura riuscita, rinvia il rilascio delle radici dei callback finché la chiamata più esterna di questo tipo su quel thread non è ritornata. Consulta [Eliminazione della sessione](../../User/it-IT/session.md#session-disposal).

<a id="managed-marshalling-maintenance"></a>

Le chiamate native mantengono attivi i proprietari gestiti di valori e pacchetti fino al completamento dell'esecuzione e della copia delle viste native. Le operazioni bloccanti sui canali e i visitor di mappe/insiemi trattengono il proprio ricevitore, e gli elenchi di argomenti o elementi trattengono ogni wrapper di valore prodotto dal proprio indexer fino al termine dell'uso nativo. Ciò impedisce la finalizzazione prematura da parte del GC; le regole di eliminazione esplicita e di ambito dei callback continuano ad applicarsi. I controlli di regressione forzano il GC durante ricezioni native, visitor e marshalling on-demand delle liste, utilizzando l'esecuzione .NET 8/9 ottimizzata e consumer del pacchetto NativeAOT.

Il marshalling nativo di argomenti ed elementi trattiene un'istantanea degli esatti wrapper di valore che hanno fornito gli handle. Se un indexer di lista o un callback gestito sostituisce uno slot di un array di input, il wrapper originale rimane attivo fino al termine dell'uso nativo e la riscrittura `ref`/`out` aggiorna quel wrapper originale. I test di regressione forzano il GC dopo la sostituzione durante la costruzione di mappe, le chiamate dirette a funzioni e l'invocazione di callable trattenuti.

[Android e iOS / MAUI](../../User/it-IT/mobile.md): `VeroScriptCSharp`, `__Internal`, `AndroidNativeLibrary`, `NativeReference`, `ForceLoad`, `ReferenceNativeSymbol`, `VeroScriptMobileResources`, `MobileContracts.csproj`, `test_mobile_sdk.py`.

Il packaging abilitato per mobile usa la stessa identità di progetto e pacchetto: `VeroScriptIncludeMobile=true` include i target desktop .NET 8/9 ed entrambi i target .NET 10 Android/iOS con l'SDK nativo verificato.

<!-- docs-navigation -->

---

[Documentazione per sviluppatori](index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/it-IT/index.md)

Lingua: [en-US](../en-US/runtime-and-interop.md) · [de-DE](../de-DE/runtime-and-interop.md) · [es-ES](../es-ES/runtime-and-interop.md) · [fr-FR](../fr-FR/runtime-and-interop.md) · [it-IT](runtime-and-interop.md) · [ja-JP](../ja-JP/runtime-and-interop.md) · [ko-KR](../ko-KR/runtime-and-interop.md) · [pt-BR](../pt-BR/runtime-and-interop.md) · [ru-RU](../ru-RU/runtime-and-interop.md) · [zh-CN](../zh-CN/runtime-and-interop.md) · [zh-TW](../zh-TW/runtime-and-interop.md)
