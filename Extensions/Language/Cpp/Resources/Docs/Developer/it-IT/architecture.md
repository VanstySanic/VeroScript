# Architettura del gruppo C++

## Direzione delle dipendenze

Il gruppo C++ è un livello di adattamento e toolchain sopra `VeroScript/`. `VeroScriptCpp` fornisce le operazioni di embedding e sessione. `VeroScriptCppAot` dipende direttamente dal core. `VeroScriptCppFrontend` gestisce il modello di dichiarazione C++17 condiviso; `VeroScriptCppBindGen` e `VeroScriptCppTranspiler` consumano quel modello in modo indipendente. Nessuno dei due consumer è autorizzato a modificare l'AST del frontend per rendere più comoda la propria politica di lowering.

Il core non include header degli strumenti C++. `VeroScriptInterop` è un'ABI C stabile separata e non è una dipendenza di implementazione del frontend C++, di BindGen o del Transpiler. Il livello di embedding C++ può usare le interfacce pubbliche di runtime e binding del core.

## Confine di debug nativo

`VeroScriptSessionDebug.h` definisce il bridge di Session C++ consumato da un host o da un dominio live di Tooling. La Session gestisce la registrazione del bridge e delimita la proprietà condivisa del debugger attorno alle proprie VM di esecuzione effettive. Sostituzione/rollback del codice e teardown notificano il bridge; le VM di teardown deliberatamente non ereditano il suo debugger. Il confine esporta dati presi in prestito relativi a programma, binding, sorgente e contesto di esecuzione. L'host copia i metadati sincronizzati ed elabora i comandi di debug in coda sul thread di esecuzione in un safe point di arresto. Non esiste alcuna dipendenza da Cpp verso Tooling. Tooling gestisce il registro dei domini, l'adattatore DAP e il ciclo di vita del trasporto; UE gestisce editor/PIE, integrazione del ciclo di vita degli oggetti e politica di pausa del game thread.

`VeroScriptCppSessionDebugTests` verifica la mutazione live degli argomenti, le chiamate su oggetti, i callback trattenuti, la selezione dell'interprete, il rollback del ricaricamento, la pulizia delle eccezioni, la rimozione/sostituzione del bridge e la pianificazione dei comandi dal thread di protocollo. Questo confine pubblico modifica il layout C++ della Session: ricompilare gli host nativi con l'SDK. `VeroScriptCppJitContractTests` usa un'implementazione pubblica indipendente della factory per verificare la selezione esplicita del backend tramite configurazione e voci di flusso, nonché le transizioni da codice riscaldato al debug su VM reale e ritorno dopo la disconnessione. Non dipende da un'implementazione JIT concreta. Il consumer dell'SDK installato verifica il collegamento del debugger, la mutazione live delle variabili locali e l'esecuzione successiva alla rimozione usando gli header e le librerie esportati. I test di esempio TCP usano un processo figlio isolato con I/O e arresto delimitati; non staccano un thread server che prende in prestito lo stato locale della Session.

## Layout dei sorgenti

Ogni modulo nativo espone gli header supportati da `Public/` e mantiene implementazioni e test sotto `Private/`. CMake individua ricorsivamente i sorgenti privati, esclude i sorgenti dei test mirati dal target della libreria e crea separatamente gli eseguibili di test. Un header pubblico deve compilare nei test degli header pubblici senza dipendere da un percorso di inclusione privato.

## Modello di output condiviso

Il frontend segnala le diagnostiche con codice, messaggio, posizione nel sorgente e dati di token/dichiarazione. BindGen e Transpiler preservano tali diagnostiche nei propri oggetti risultato. Le operazioni di progetto raccolgono tutti gli input prima di produrre cataloghi, riferimenti, source map o manifest. Gli helper di output rifiutano percorsi che puntano allo stesso file e sostituiscono i file solo dopo il completamento con successo dell'intera operazione.

## Regole di modifica

Le modifiche a una struct pubblica, un enum, una posizione sorgente, un formato di file generato, un target CMake o una regola del sottoinsieme supportato richiedono l'aggiornamento dei corrispondenti test mirati e della relativa pagina tematica. Un file README può spiegare un comando, ma gli header pubblici e i test sono autorevoli per il comportamento.

<!-- docs-navigation -->

---

[Documentazione per sviluppatori](index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/it-IT/index.md)

Lingua: [en-US](../en-US/architecture.md) · [de-DE](../de-DE/architecture.md) · [es-ES](../es-ES/architecture.md) · [fr-FR](../fr-FR/architecture.md) · [it-IT](architecture.md) · [ja-JP](../ja-JP/architecture.md) · [ko-KR](../ko-KR/architecture.md) · [pt-BR](../pt-BR/architecture.md) · [ru-RU](../ru-RU/architecture.md) · [zh-CN](../zh-CN/architecture.md) · [zh-TW](../zh-TW/architecture.md)
