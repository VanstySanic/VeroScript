# Backend JIT opzionale

## Selezione e compatibilità

AsmJit è un backend JIT opzionale, distribuito separatamente dal Runtime. Scegli una policy di esecuzione indipendentemente dal backend. Il [riferimento dei backend CLI](../../../../../../../VeroScriptCli/Resources/Docs/User/it-IT/index.md#cli-backend-policy) definisce le scelte ereditate dal progetto, `auto`, `none`, gli ID/percorsi espliciti e il comportamento di fallback. Questa guida illustra il pacchetto AsmJit, la compatibilità nativa e il caricamento manuale.

Con un JIT compatibile installato e abilitato in `MyProject`, questi comandi utilizzano rispettivamente la scelta ereditata e la richiesta esplicita di selezione automatica:

```text
veroscript --path ./MyProject --backend=jit ./MyProject/main.vs
veroscript --path ./MyProject --jit-backend=auto --backend=mixed ./MyProject/main.vs
```

Per la distribuzione manuale da un archivio portabile, scarica l'archivio funzionale da `Release/Modules/Execution/Jit/<target>/<version>/archives/` ed estrailo separatamente dal Runtime. Non viene fornito alcun installer autonomo. Scegli esplicitamente la libreria o la directory estratta. Una stringa di versione corrispondente da sola non dimostra la compatibilità: usa un backend abbinato al Core, all'architettura, al compilatore, alla libreria standard e alla configurazione di runtime dell'host. Un backend portabile selezionato può ottimizzare senza emettere codice macchina nativo.

```text
veroscript --jit-backend="/path/to/Jit" --backend=mixed main.vs
veroscript --jit-backend="/path/to/backend-library" --backend=jit main.vs
```

## Percorsi e sostituzione

Queste regole del caricatore di file e directory si applicano ai percorsi espliciti, separatamente dalla selezione automatica o per ID dell'ambiente dei moduli. Un file di libreria fissa un singolo modulo. Una directory effettua la ricerca nella propria radice e fino a due livelli figli in ordine lessicografico UTF-8 dei percorsi; vince il primo candidato compatibile utilizzabile. Su Windows i nomi iniziano con `VeroScriptJit`; su Linux/macOS iniziano con `libVeroScriptJit`. Sono accettati al massimo 4096 candidati. Le voci figlie illeggibili vengono saltate. I percorsi relativi utilizzano la directory di lavoro corrente. Il caricatore di percorsi non cerca nelle variabili di ambiente, nel registro o in posizioni predefinite implicite. Modifica la selezione solo in stato inattivo; un errore preserva la selezione precedente. Un percorso vuoto nelle API di embedding lo disabilita.

## API di embedding

C++ usa `SetJitBackendPath`; C usa `vs_interop_session_set_jit_backend` e `vs_interop_session_get_jit_backend_info`; C# usa `SetJitBackend` e `GetJitBackendInfo`; Python usa `set_jit_backend` e `get_jit_backend_info`. Scegli la policy di esecuzione separatamente. Il modulo rimane caricato finché factory, istanze, worker o artefatti eseguibili trattenuti ne hanno bisogno.

Il nome ufficiale del pacchetto e il prefisso dell'archivio di rilascio sono `vs-asmjit` (ad esempio `vs-asmjit-0.8.1-win-x64.zip`). L'ID del backend di servizio usato per la selezione basata sul nome rimane `asmjit`.

<a id="jit-execution-diagnostics"></a>

## Ispezionare l'esecuzione JIT

Prima dell'esecuzione in un host C++, imposta `Diagnostics.MaxFunctions` su un valore positivo e applica la policy con `SetJitPolicy`. Imposta anche `MaxSites` per raccogliere i risultati di cicli tipizzati limitati e chiamate dirette. Dopo l'esecuzione, leggi `VeroScriptSession::GetLastJitDiagnostics()` o `VeroScriptVm::GetJitDiagnostics()` per una VM gestita direttamente. `MaxFunctions` ha valore predefinito zero. Se `DroppedRecords` è diverso da zero, considera l'istantanea come parziale.

## Esecuzione nativa controllata e AOT statico

<a id="controlled-native-execution"></a>

Limiti di esecuzione, annullamento, permessi, frame e valori restano di proprietà del Core. Le funzioni non supportate o non strumentate eseguono il fallback prima dell'ingresso; gli errori non rieseguono mai una funzione. Il JIT Mixed controllato è opt-in tramite `FJitPolicy::bEnableControlledMixed` (C ABI `enable_controlled_mixed`, C# `EnableControlledMixed`, Python `enable_controlled_mixed`); la baseline nativa iniziale per singolo passo può risultare più lenta della VM. La modalità Jit esplicita è indipendente da tale policy. `ControlledNativeExecutions` / `AotExecutions` contano gli effettivi ingressi nativi.

Consulta [Embedding mobile sperimentale — Esecuzione nativa controllata e AOT statico](../../../../../../../Extensions/Platform/Mobile/VeroScriptMobile/Resources/Docs/User/it-IT/index.md#mobile-jit-selection).

Le regole unificate di selezione automatica, esplicita e disabilitata sono documentate in [Selezione del backend di servizio](../../../../../../../VeroScript/Resources/Docs/User/it-IT/introduction.md#backend-selection).

## Ottimizzazioni degli hotspot AsmJit 0.6.1 (`JIT-01`)

Sui target con AsmJit abilitato, la versione 0.6.1 estende il percorso rapido di dispatch polimorfico dinamico agli argomenti scalari locali (`int`, `uint`, `int64`, `uint64`, `float`, `double`), introduce una cache diretta dei metodi di trasformazione indicizzata per tipo a runtime (`FDirectI32TransformMethodCache`) e ottimizza le sequenze indirette read-modify-write (RMW) su array che condividono lo stesso indice per eliminare controlli ridondanti di limiti/tipo e riduzioni modulo. Queste ottimizzazioni si applicano esclusivamente al backend AsmJit preservando il 100% di parità semantica tra VM, Mixed e JIT.

<!-- docs-navigation -->

---

[Documentazione utente](../../../../../../../Resources/Docs/User/it-IT/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
