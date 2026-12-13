# Documentazione tecnica VeroScript C#

Questa directory contiene la documentazione per sviluppatori condivisa dal gruppo
del linguaggio C#. È vincolata al codice sorgente C#, all'header Interop, ai
target CMake e ai test gestiti. Non è un tutorial per l'utente finale né un
duplicato della documentazione XML dell'API pubblica.

## Responsabilità dei moduli

Il gruppo include questi moduli:

- `VeroScriptCSharp` è la superficie runtime .NET 8/9 compatibile con NativeAOT.
  Espone sessioni, valori, pacchetti, callback, binding host, contenitori,
  reflection e serializzazione esterna su `VeroScriptInterop`. Gestisce inoltre
  i profili di importazione opzionali per Android/iOS, l'integrazione MAUI e le
  verifiche mobile.
- `VeroScriptCSharpAot` fornisce la superficie del generatore di sorgenti C#
  orientata a NativeAOT e dipende direttamente dal core del linguaggio.
- `VeroScriptCSharpBindGen` legge le dichiarazioni C# supportate ed emette i
  metadati del Binding Catalog insieme al codice generato per la registrazione.
- `VeroScriptCSharpFrontend` fornisce il modello semantico condiviso delle
  dichiarazioni per gli strumenti C# eseguiti in fase di compilazione.
- `VeroScriptCSharpTranspiler` converte la semantica C# supportata in VeroScript.

L'adattatore gestito deve utilizzare l'ABI C stabile. Non deve includere header
privati C++ né riprodurre il comportamento del compilatore o del runtime in
codice gestito.

## Regole ABI e ciclo di vita

Gli handle Interop sono oggetti opachi con semantica di proprietà. Ogni lease,
buffer, pacchetto, callable, registrazione di callback e operazione di sessione
deve rispettare le regole del ciclo di vita dichiarate in `VeroScriptInterop.h`
e rispecchiate dai wrapper gestiti. Non esporre un puntatore, una stringa in
prestito o un contesto di callback oltre il ciclo di vita documentato. Le
operazioni di eliminazione (dispose) devono essere deterministiche e sicure sul
thread richiesto dal contratto sottostante.

Il livello C# è responsabile del marshalling di valori UTF-8/UTF-16, buffer
nativi, codici di stato, diagnostica ed eccezioni dei callback senza alterarne
il significato. Un wrapper può migliorare l'ergonomia nel codice gestito, ma non
deve convertire un errore ABI in successo né scartare silenziosamente
un'operazione fallita.

## Confine tra frontend e generatore

Il frontend analizza le dichiarazioni senza eseguire codice utente. BindGen
consuma il modello del frontend ed emette metadati; non crea thunk di
invocazione nativi. Firme, pattern di proprietà, argomenti predefiniti e forme
di ereditarietà non supportati devono fallire con diagnostica sul sorgente prima
che l'output generato venga sostituito.

La superficie AOT è un percorso di lowering separato. Il linguaggio accettato e
il contratto di output devono essere documentati a partire dal relativo emitter
e dai test, non dedotti dal wrapper runtime.

## Regole di compatibilità

La superficie pubblica C# è governata dal contratto API verificato e dai test di
verifica dei pacchetti. Le modifiche ai tipi pubblici, ai layout di marshalling,
ai valori enum, alle convenzioni di chiamata dei callback, ai metadati dei
pacchetti o ai framework di destinazione richiedono una revisione di
compatibilità corrispondente. I valori di versione, gli identificatori ABI, le
chiavi JSON, le opzioni CLI e gli identificatori C# sono token tecnici e non
vengono mai tradotti.

## Dettagli del runtime gestito

`VeroScriptRuntime` è il gate di compatibilità a livello di processo. Espone la
versione ABI segnalata, la versione semantica del runtime, la piattaforma host,
i bit di capacità, la lingua corrente, il JSON delle lingue disponibili e le
operazioni di caricamento/unione dei cataloghi. `EnsureCompatible()` deve essere
eseguito prima di utilizzare una sessione; la versione del pacchetto e la
versione ABI sono contratti distinti e non devono essere confrontati come un
unico valore.

`VeroScriptSession` possiede l'handle nativo della sessione e le radici gestite
dei callback e degli oggetti host ad essa associati. I valori possono essere
handle proprietari o viste in prestito. I valori in prestito sono validi solo
all'interno del loro ambito di prestito e non devono essere memorizzati,
eliminati o passati a un'operazione dopo la fine dell'ambito. L'enumerazione dei
contenitori cattura le eccezioni dei callback e le segnala dopo il ritorno
dell'enumerazione nativa; un'eccezione gestita non deve attraversare il confine
di un callback non gestito senza controllo.

`VeroScriptCallable` registra il proprio thread creatore quando si utilizza la
modalità owner-thread. L'eliminazione durante un'invocazione attiva viene
rinviata finché l'invocazione non rilascia l'handle nativo. Questa è una
garanzia del ciclo di vita, non il permesso di invocare da un altro thread un
callable riservato al thread creatore. `VeroScriptPackage` possiede un handle
nativo di pacchetto, espone metadati e byte canonici firmati e tiene traccia del
fatto che il modulo compilato sia ancora disponibile per il caricamento in
sessione.

## Dettagli sui binding e sul codice generato

I binding host gestiti preservano la documentazione delle dichiarazioni, le
annotazioni, i parametri di tipo, i metadati dei parametri, i tipi sottostanti
degli enum, i flag dei metodi const/mutabili, gli operatori, i protocolli
clone/uguaglianza/hash, le factory di sottoclassi e i callback per tipi host
generici. Il modello di registrazione generato è costituito da metadati più
callback; da solo non trasforma un catalogo in una tabella nativa di puntatori a
funzione.

## Pagine di approfondimento

- [Runtime e Interop C#](runtime-and-interop.md)
- [Binding, pacchetti e compatibilità C#](bindings-and-packages.md)
- [Toolchain e contratto dei pacchetti C#](toolchain-and-packaging.md)

## Contratto di esecuzione gestita

`VeroScriptConfiguration` trasporta overlay dei sorgenti, impostazioni di import
e cache, profondità di chiamata, `MaxInstructions`, `TimeoutMilliseconds`,
abilitazione del controllo di esecuzione, policy delle capacità, capacità
consentite agli script e `VeroScriptExecutionBackend`. Limiti di istruzioni e
timeout pari a zero indicano esecuzione illimitata. `RequestCancellation` è il
punto di ingresso per l'annullamento cooperativo ed è l'unica operazione di
sessione progettata per essere chiamata da un thread non proprietario; la
sessione nativa deve rimanere attiva fino al suo ritorno.

`VeroScriptJitPolicy` e `GetLastJitStats` espongono la policy di compilazione
adattiva e l'istantanea dell'esecuzione più recente. Le chiamate a funzioni
ordinarie idonee riutilizzano per impostazione predefinita il codice compilato
su stato VM pulito. `SetJitCacheLimits` e `GetJitCacheStats` espongono risorse
trattenute con limiti configurabili e statistiche cumulative del contesto quando
`SessionJitCache` è annunciato. I punti di ingresso JIT non supportati ricadono
sulla VM. Un debugger collegato forza l'esecuzione in VM. Anche
l'inizializzazione trattenuta utilizza la VM, mentre le chiamate idonee possono
riutilizzare il codice all'interno della stessa generazione.

La superficie gestita espone inoltre canali tramite `VeroScriptValue`, callable
trattenuti, intercettazione delle chiamate di istanza, callback di mutazione,
factory di tipi host generici, serializzatori esterni, enumerazione dei
riferimenti, JSON di reflection e JSON di binding. Questi wrapper preservano le
regole di ambito dei callback e di proprietà di Interop; non rendono sicuro
trattenere o invocare su thread arbitrari valori in prestito o callable riservati
al thread creatore.

## Fonte di verità

Utilizza i file in `VeroScriptCSharp/`, i progetti frontend e BindGen, l'header
pubblico Interop, la configurazione CMake e i test gestiti come fonte di verità.
Aggiorna questa documentazione nella stessa modifica di qualsiasi variazione a
ABI, proprietà, threading, codice generato o contratto dei pacchetti.

Il packaging abilitato per mobile usa la stessa identità di progetto e pacchetto: `VeroScriptIncludeMobile=true` include i target desktop .NET 8/9 ed entrambi i target .NET 10 Android/iOS con l'SDK nativo verificato.

[CSharp su Android e iOS](mobile.md)

<!-- docs-navigation -->

---

[Documentazione per sviluppatori](index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/it-IT/index.md)

Lingua: [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
