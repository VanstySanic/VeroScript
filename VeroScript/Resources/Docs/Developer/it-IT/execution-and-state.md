# Esecuzione, stato e pacchetti del core

[Backend VM sostituibili](vm-backends.md)

## Stato della VM

Vedi [Backend VM sostituibili](vm-backends.md#vm-provider-assembly).

## Metadati bytecode e flusso di controllo

Il bytecode trasporta i metadati necessari per preservare il comportamento del sorgente e dei pacchetti: flag dei parametri per riferimento, nomi e tipi delle catture delle closure, stato delle funzioni solo dichiarazione o astratte, tabelle di interfacce ed enum, proprietà dei file di debug, regioni di eccezione, intervalli `finally`, intervalli di inizializzazione globale e proprietà dei componenti di pacchetto. Gli opcode di riferimento, i cast controllati e opzionali, `throw` e la pulizia delle regioni protette sono operazioni semantiche, non ottimizzazioni VM intercambiabili. Serializzazione, hot reload, reflection e tooling devono mantenere i metadati associati allineati con le tabelle eseguibili.

## Worker e sincronizzazione

Le variabili globali degli script e i campi statici delle classi sono isolati per singolo worker nativo. Il registro dei task di un worker e i relativi ID task sono locali al worker. `channel<T>` è la capacità esplicita sincronizzata tra worker; i callback host e lo stato nativo raggiungibile richiedono sincronizzazione fornita dall'host. Un worker non può utilizzare un ID task di un altro worker come se fosse locale.

## Pacchetti e ricaricamento

Il caricamento dei pacchetti valida i metadati del modulo e la forma di ingresso applicazione/libreria. Il ricaricamento della sessione è opt-in e prepara una sostituzione prima del commit. Ricaricamenti da file, da modulo compilato e da pacchetto hanno input distinti. Un ricaricamento fallito deve conservare il modulo funzionante precedente ed esporre una diagnostica strutturata.

## Debug e diagnostiche

Posizioni di debug, stack frame, variabili, breakpoint, valutazione e motivi di arresto sono contratti dati pubblici consumati da Tooling e DAP. ID delle diagnostiche, intervalli sorgente e argomenti di sostituzione sono dati macchina stabili; i messaggi localizzati sono presentazione.

## Governance dell'esecuzione

`FExecutionLimits` contiene un limite di istruzioni e un timeout di tempo reale; zero significa illimitato per quel campo. `FExecutionControl` è un oggetto di controllo condiviso thread-safe. Un host può chiamare `RequestCancel` mentre `Run` è attivo e la VM osserva la richiesta nei punti cooperativi di esecuzione. La cancellazione non interrompe mai forzatamente un callback nativo o gestito già in corso, quindi lo stato dei callback host richiede comunque la propria normale sincronizzazione.

`FScriptCapabilities` è la policy sugli effetti collaterali della libreria standard. La policy può limitare operazioni su file, ambiente, console e task. La configurazione predefinita è permissiva; quando un host fornisce restrizioni, il percorso di esecuzione deve applicarle prima che qualsiasi ingresso JIT possa essere eseguito. Questa è una policy di sicurezza, non un semplice suggerimento di ottimizzazione. `FEngineConfig` trasporta questi limiti, controllo e capacità insieme agli overlay sorgente e all'`EExecutionBackend` richiesto.

Limiti di esecuzione, controllo di cancellazione attivo e capacità ristrette utilizzano il percorso interprete quando necessario per l'applicazione. Il collegamento del debugger, gli intervalli di inizializzazione trattenuti e la pulizia limitata usano `Vm`; il backend richiesto rimane un valore di configurazione e non deve essere segnalato come backend effettivo nelle diagnostiche.

## Pulizia rientrante e trasferimenti di eccezioni

Il rilascio dei valori può invocare distruttori script che rientrano nell'esecuzione e rilocano lo storage dei frame di chiamata. Mantieni gli indici di frame attraverso queste chiamate e riacquisisci i riferimenti di frame successivamente. Le letture degli operandi bytecode devono rimanere sopra lo `StackBase` del frame corrente; la pulizia di unwind tra frame rilascia esplicitamente gli operandi salvati.

Un `return` o un'eccezione in sospeso appartiene alla propria continuazione `finally` racchiudente. I cicli e i `throw` catturati localmente all'interno di `finally` preservano tale trasferimento; un trasferimento che esce dalla regione rilascia i valori sostituiti tramite il normale percorso di ownership. Un'eccezione di pulizia non catturata può sostituire un'eccezione script in propagazione, mentre un'eccezione catturata all'interno di un distruttore deve preservare l'eccezione esterna. Un errore di esecuzione e il riutilizzo della VM devono rilasciare gli oggetti eccezione in sospeso. Verifica questi casi in `VeroScriptExceptionTests`, incluse le modalità debugger e limite di istruzioni; l'esecuzione governata deve comunque contare e controllare `throw` indipendentemente.

## Servizi numerici

`VeroScriptNumerics.h` fornisce valori immutabili `FBigInteger`/`FRational` e operazioni transazionali `noexcept` `Numerics::Try*`. `FNumericError` utilizza metadati fissi; gli errori di allocazione non allocano stringhe di errore. Copia/spostamento/scambio/distruzione non allocano e i valori da cui si è spostato sono zero. I valori immutabili possono essere condivisi tra thread host; ogni operazione necessita del proprio contesto e di un callback di lavoro sincronizzato.

`FNumericOperationContext` combina `FNumericLimits` con un callback di lavoro sincrono in prestito. Un limite pari a zero seleziona un valore predefinito finito: 65.536 bit di valore (massimo rigido 1.048.576), 1 MiB di input/output, 16 MiB di scratch e 16.777.216 unità di lavoro per operazione. Lo scratch misura lo storage di lavoro nativo richiesto, inclusi gli output in sospeso; non è l'heap della VM né l'RSS del processo. Le operazioni rifiutate preservano gli output.

Imposta i limiti prima dell'esecuzione tramite `VeroScriptVm::SetNumericLimits`, `FEngineConfig::NumericLimits` o `VeroScriptSession::SetNumericLimits`. I worker ereditano i limiti. Il lavoro numerico partecipa al budget di istruzioni attivo, al timeout e alla cancellazione, inclusa l'inizializzazione globale. `VeroScriptNumericBindings.h` converte valori Core verificati da/verso `FValue` e fornisce l'interfaccia di servizio nativa. C Interop espone `VS_INTEROP_CAP_NUMERICS`, `vs_interop_numeric_parse/to_text/convert`, query di tipo verificate e un setter di limiti di sessione; le stringhe mantengono la propria lunghezza esplicita. La mappatura diretta BigInteger/Fraction specifica del linguaggio non è automatica. L'AOT standalone rifiuta le operazioni numeriche a runtime.

Gli hook dei pacchetti usano gli stessi servizi con `Packages::FLimits::HookNumericLimits` prima dell'inizializzazione. Il formato dei pacchetti, il protocollo di registro e le regole sui numeri JSON non cambiano.

```cpp
#include "VeroScriptNumerics.h"

VeroScript::FNumericOperationContext context;
VeroScript::FNumericError error;
VeroScript::FBigInteger value;
bool parsed = VeroScript::Numerics::TryParse("18446744073709551616", value, context, error);
```

## variant / FValueRoot

Vedi [SDK Interop — variant](../../../../../VeroScriptInterop/Resources/Docs/User/it-IT/index.md#exported-value-lifetime).

`FVariantTypeDescriptor` viene validato dalla VM prima del boxing. `Variant::Box` e `Variant::Snapshot` riutilizzano la normale clonazione. I box non espongono storage di payload mutabile. `VisitValueGraph` include box, oggetti, closure e contenitori; il ritiro non invoca mai script su un thread finalizzatore. Riserva gli slot risultato prima di eseguire callback o clonare payload, poi esegui il commit senza allocazione. L'attività più esterna svuota i valori ritirati dopo l'esecuzione. Una chiusura di sessione richiesta all'interno di un callback completa il teardown dopo la chiamata attiva.

La VM supporta la semantica completa. Mixed/asmjit eseguono un fallback sicuro sulla VM per le istruzioni `variant` non supportate. Bytecode portabile e pacchetti preservano dichiarazioni e istruzioni. L'AOT standalone C++, C# e Python rifiuta esplicitamente le dipendenze `variant` prima di generare l'output. Il debugger espone figli di sola lettura `$present`, `$type` e `$value`; `type<variant>().kind()` restituisce `"variant"`.
I safe point di chiamata proteggono argomenti e ricevitori in prestito durante l'esecuzione. All'uscita mantengono in vita valori di ritorno, oggetti costruiti e risultati di argomenti scrivibili finché il chiamante non può trattenerli; i prestiti di solo input terminano con la chiamata. Un errore durante lo svuotamento dei valori ritirati trasforma una chiamata altrimenti riuscita in un errore a runtime; un errore di esecuzione esistente rimane primario. La chiusura segnala gli errori di pulizia tramite lo stream diagnostico dell'host.

## Radici di callback asincroni nativi

Una chiamata nativa attiva può trattenere funzioni e catture tramite `IScriptCallInvoker::RetainForGeneration`. Memorizza il suo `FValueRoot`, mai l'invoker, la VM o gli `Args` in prestito. Il ritiro può avvenire su un altro thread; accesso e pulizia del linguaggio rimangono sul thread proprietario. Esportazioni ordinarie e radici di completamento proteggono lo stesso grafo attivo.

I safe point nativi svuotano le radici di completamento; `DrainGeneration` preserva le normali radici di prestito dell'host. Il lavoro dei distruttori conta rispetto al budget di esecuzione attivo, alla cancellazione e alla scadenza assoluta. Le Sessioni persistenti trattengono le radici per la propria generazione. Il ritorno di livello superiore, la sostituzione, il ricaricamento o la chiusura di una VM diretta le invalida. Le esportazioni ordinarie continuano a bloccare la sostituzione. Un errore di compilazione preserva la vecchia generazione; l'invalidazione dopo l'inizio della migrazione non viene annullata dal rollback.

## Cache di preparazione e servizi di esecuzione JIT

`VeroScriptProgramPreparation::TryGetCacheInputFingerprint` ammette una ricerca anticipata in cache solo quando l'input analizzato non richiede esecuzione di processori, replay di pacchetti o validazione di binding host. Combina questo fingerprint con i fingerprint completi di sorgente e risoluzione del caricatore e l'identità di build del compilatore. Una ricerca declinata utilizza la preparazione normale e la validazione delle dipendenze del programma preparato. Metadati sorgente e limiti effettivi di valutazione delle costanti partecipano a questa identità.

`ICompiledFunctionServices::ExecuteBlock` ammortizza il confine nativo-Core per una sequenza limitata di istruzioni. Ogni istruzione esegue comunque i normali controlli di budget, timeout, cancellazione e permessi; un salto, un ritorno o un errore termina la sequenza. Ciò non abilita l'esecuzione governata senza controlli né modifica la policy Mixed governata predefinita.

Le cache JIT in prestito, non trattenute e dei worker isolati preparano prima l'ingresso; i callee raggiunti rimangono idonei alla compilazione. Le cache trattenute riutilizzano una preparazione completata solo per gli stessi requisiti di esecuzione. I percorsi non supportati o non convenienti continuano tramite VM.

Queste modifiche ai servizi C++ richiedono la ricompilazione di Core, backend e consumer SDK da sorgenti corrispondenti.

L'ingresso dell'intero modulo segue comunque il budget di compilazione eager configurato.

`FJitCompiledFunction::bPreferVmForExecution` consente a un backend di pubblicare una preferenza VM indipendente dall'input. Il Core applica le preferenze in cache prima di attivare i servizi backend; statistiche di fallback, normali controlli VM e dispatch indipendente dei callee rimangono disponibili.

## Pulizia limitata dopo interruzione

Vedi [Integrazione C++ — Pulizia limitata dopo interruzione](../../../../../Extensions/Language/Cpp/Resources/Docs/User/it-IT/embedding.md#bounded-interruption-cleanup).

## Proprietà del memo di compatibilità dei tipi

`VeroScriptVm::IsActiveObjectTypeAssignableTo` memorizza in cache la compatibilità esatta canonica di classe/interfaccia per modulo e `ProgramGeneration`. Il memo appartiene a ciascun contesto di esecuzione e si svuota al cambio di modulo/generazione o al raggiungimento del limite di 4096 voci. I programmi immutabili di proprietà consentono il riutilizzo fuori dalle chiamate attive. I programmi in prestito memorizzano in cache solo durante l'esecuzione e si svuotano tra le chiamate in `BeginExecutionGovernance`; alias e nomi non canonici mantengono la risoluzione autorevole tramite metadati. Preserva queste condizioni di ownership e invalidazione quando ottimizzi chiamate JIT, copie di valori o query host.

<!-- docs-navigation -->

---

[Documentazione sviluppatori](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/it-IT/index.md)

Lingua: [en-US](../en-US/execution-and-state.md) · [de-DE](../de-DE/execution-and-state.md) · [es-ES](../es-ES/execution-and-state.md) · [fr-FR](../fr-FR/execution-and-state.md) · [it-IT](execution-and-state.md) · [ja-JP](../ja-JP/execution-and-state.md) · [ko-KR](../ko-KR/execution-and-state.md) · [pt-BR](../pt-BR/execution-and-state.md) · [ru-RU](../ru-RU/execution-and-state.md) · [zh-CN](../zh-CN/execution-and-state.md) · [zh-TW](../zh-TW/execution-and-state.md)
