# Contratto di processo e risorse della CLI

## Punti di ingresso

`VeroScriptCli` è un sottile livello di processo per `veroscript`, `veroscript-lsp` e
`veroscript-dap`. Il `main` ordinario instrada le operazioni di compilazione/controllo/esecuzione
e gestione dei pacchetti. Il codice REPL e watch aggiunge l'orchestrazione interattiva dei sorgenti
e delle modifiche ai file. I `main` LSP e DAP delegano il comportamento linguistico a Tooling.

La CLI non deve duplicare la semantica del compilatore, della VM, del debugger o dell'area di lavoro.
Nomi di sottocomandi, opzioni, variabili d'ambiente, codici di uscita, ID diagnostici
e formati di output sono token di compatibilità e non vengono localizzati.

## Risoluzione delle risorse

La risoluzione distingue radici dei sorgenti, radici SDK, directory `bin`, directory della libreria
standard e directory di localizzazione. Un eseguibile e le relative risorse di runtime devono provenire
da un'installazione compatibile. Il fallback tramite variabili d'ambiente e `PATH` è un comportamento
di ricerca, non un permesso di mescolare installazioni.

## Comportamento del processo

Stdout, stderr, gestione delle righe diagnostiche, flussi di input, annullamento del processo
e propagazione dei codici di uscita devono rimanere stabili per IDE, SDK e consumatori da shell.
Il framing LSP/DAP appartiene alle implementazioni di trasporto di Tooling; la CLI gestisce solo
l'avvio e la terminazione del processo.

## Confine di processo Unicode

Il punto di ingresso `wmain` su Windows converte una sola volta gli argomenti UTF-16 in UTF-8 prima di chiamare `VeroScript::Cli::Run`. Mantenere in vita le stringhe proprietarie e l'array di puntatori agli argomenti per l'intera durata della chiamata. Le operazioni sui file utilizzano gli helper per percorsi UTF-8. `VeroScriptUnicodeCliTests` copre percorsi sorgente e di importazione non ASCII, argomenti di script ed esecuzione di pacchetti nelle modalità VM, mixed e JIT-preferred. La visualizzazione sul terminale e la decodifica delle pipe rimangono responsabilità del consumatore.

## Contratto di registrazione e dispatch

Core espone `VeroScriptCommandLine.h`; la CLI possiede il registro, il parser degli argomenti e il dispatch. La funzione nativa `Create` acquisisce `INativeExtensionHost::GetService("veroscript.cli", "0.1.1", error)`, esegue il cast del servizio corrispondente a `ICommandLineExtensionService` e registra in modo sincrono un descrittore `FCommandLineModule` di proprietà. La registrazione si chiude prima del dispatch; una dichiarazione fallita invalida il batch. Un modulo con ruoli combinati deve tollerare l'assenza del servizio CLI in host non CLI. Ogni modulo deve dichiarare almeno un comando o un'opzione; dichiarare qualsiasi opzione richiede una callback `Configure`.

ID e nomi sono lettere/cifre ASCII, trattini bassi e trattini con distinzione tra maiuscole e minuscole, lunghi al massimo 64 caratteri, senza trattino iniziale o finale. I comandi e le opzioni Core sono riservati. Il registro accetta al massimo 256 moduli e 256 tra comandi e opzioni per modulo; descrizioni, uso ed etichette dei valori rifiutano i caratteri di controllo e sono limitati a 8192 byte. Le opzioni per impostazione predefinita richiedono un valore e non sono ripetibili; un flag presente fornisce una stringa vuota e un'opzione assente non ha alcuna voce nella mappa. Usare `--name=value` quando il valore assomiglia a un'altra opzione.

Le callback `Configure` convalidano e memorizzano lo stato una sola volta in ordine di ID modulo prima dell'esecuzione ordinaria o del dispatch dei comandi; vengono forniti solo i valori del modulo proprietario. Non devono eseguire script. La guida (`--help`) salta la configurazione e l'esecuzione del comando, mentre il caricamento e la registrazione nativi avvengono comunque. Le callback `Run` ricevono argomenti UTF-8 intatti, tag di lingua, flussi e l'ambiente selezionato. Mantenere i cicli di vita di contesto e stato presi in prestito vincolati al dispatch; non trattenere riferimenti forti verso l'ambiente proprietario della registrazione. Eseguire il join dei worker prima che la funzione nativa `Destroy` termini. L'host trattiene il codice, cattura le eccezioni delle callback e convalida i codici di uscita in `0..255`. I comandi nativi bloccanti gestiscono il proprio annullamento.

L'[esempio sorgente NativeModule](../../../Examples/NativeModule/README.md) dimostra la compilazione con SDK corrispondente e l'integrazione in pacchetto. `VeroScriptCliModulesTests` e `VeroScriptCliRegistryTests` coprono parsing, conflitti di nome, Unicode, cicli di vita, abilitazione/disabilitazione e confini degli argomenti.

<!-- docs-navigation -->

---

[Documentazione per sviluppatori](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/it-IT/index.md)

Lingua: [en-US](../en-US/process-and-assets.md) · [de-DE](../de-DE/process-and-assets.md) · [es-ES](../es-ES/process-and-assets.md) · [fr-FR](../fr-FR/process-and-assets.md) · [it-IT](process-and-assets.md) · [ja-JP](../ja-JP/process-and-assets.md) · [ko-KR](../ko-KR/process-and-assets.md) · [pt-BR](../pt-BR/process-and-assets.md) · [ru-RU](../ru-RU/process-and-assets.md) · [zh-CN](../zh-CN/process-and-assets.md) · [zh-TW](../zh-TW/process-and-assets.md)
