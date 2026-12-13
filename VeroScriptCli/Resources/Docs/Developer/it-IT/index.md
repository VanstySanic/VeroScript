# Documentazione tecnica della CLI di VeroScript

`VeroScriptCli` è un sottile livello di processo. Fornisce i punti di ingresso `veroscript`,
`veroscript-lsp` e `veroscript-dap` senza reimplementare il compilatore, la VM,
l'API di integrazione C++ o la semantica dei servizi linguistici.

## Responsabilità del processo

La CLI gestisce il parsing degli argomenti, il dispatch dei comandi, i flussi a livello di processo,
l'orchestrazione di REPL e watch, la selezione di sorgenti/file, la ricerca delle risorse di ambiente e SDK,
la policy dei codici di uscita e i `main` di processo LSP/DAP. I moduli Core, Session C++, AOT e
Tooling rimangono la fonte del comportamento del linguaggio.

Opzioni di comando, nomi di sottocomandi, variabili d'ambiente, codici di uscita, ID diagnostici
e formati di output sono superfici di compatibilità. Non devono essere tradotti né
modificati unicamente per migliorare la prosa.

## Risorse di runtime

I processi autonomi devono individuare la libreria standard e i cataloghi di localizzazione
corrispondenti alla versione. La risoluzione delle risorse deve rimanere rilocabile e non deve
utilizzare silenziosamente copie obsolete della directory di build. Una risorsa mancante o incompatibile
costituisce un errore di avvio/configurazione, non un fallback a una lingua vuota.

## Punti di ingresso dei protocolli

I `main` LSP e DAP delegano il comportamento del protocollo a `VeroScriptTooling`. La CLI
deve preservare il framing dei flussi, l'ordine delle richieste, l'annullamento, la separazione
tra stderr e stdout e il comportamento di uscita del processo attesi da tali servizi.

## Dettagli su comandi e risorse

Il `main` ordinario instrada le operazioni di compilazione/controllo/esecuzione e quelle orientate ai pacchetti;
il REPL e la modalità watch aggiungono l'orchestrazione interattiva dei sorgenti e delle modifiche ai file.
`VeroScriptLspMain` e `VeroScriptDapMain` sono punti di ingresso di processo dedicati esclusivamente ai protocolli
e delegano il comportamento linguistico a `VeroScriptTooling`. La CLI non deve creare una seconda
implementazione di Session, del debugger o dello stato dell'area di lavoro.

Il risolutore di percorsi della CLI deve preservare la distinzione tra radice dei sorgenti,
radice SDK, directory `bin`, directory della libreria standard e directory di localizzazione.
Un eseguibile individuato e le relative risorse devono provenire da un'installazione compatibile;
il fallback tramite variabili d'ambiente e `PATH` è un comportamento di ricerca, non una licenza per mescolare versioni.

## Pagine dettagliate

- [Contratto di processo e risorse della CLI](process-and-assets.md)

## Fonte di verità

Utilizzare `Private/`, il target CMake della CLI, i test di processo, le API pubbliche di Tooling e
gli smoke test di impacchettamento/SDK. Aggiornare questo documento in caso di modifiche al dispatch
dei comandi, alla ricerca delle risorse, al comportamento dei flussi, alle variabili d'ambiente,
ai codici di uscita o ai confini di processo LSP/DAP.

## Inizializzazione del progetto

`Private/VeroScriptCliProject.cpp` implementa `project init` come creazione locale di file in C++17,
senza caricare ambienti di pacchetti né invocare la compilazione. Utilizza la creazione esclusiva
dei file per preservare i file esistenti tra chiamate concorrenti e riserva il comando `project`
nel registro nativo della CLI. Il test di processo `VeroScriptProjectInitCliTests` copre percorsi,
esecuzioni ripetute, conflitti, creazione concorrente e ripristino da errori di scrittura. È registrato
solo per le build native; quando sono presenti i servizi di build, compila ed esegue anche
l'applicazione generata e l'esempio di progetto documentato. Mantenere i modelli di progetto/build
allineati ai relativi schemi `0.1.1` esistenti; l'inizializzazione non genera lock delle dipendenze
né stato di installazione.
La conversione dei percorsi UTF-8 supporta sia C++17 sia C++20; il test di regressione CMake di impacchettamento
compila l'inizializzatore autonomo in entrambe le modalità con gli avvisi trattati come errori.

<!-- docs-navigation -->

---

[Documentazione per sviluppatori](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/it-IT/index.md)

Lingua: [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
