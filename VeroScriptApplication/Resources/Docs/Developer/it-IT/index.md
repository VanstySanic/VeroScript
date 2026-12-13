# Manutenzione del servizio Application

## Architettura e confini

`VeroScriptApplication` si colloca sopra Core. Core codifica le immagini compilate e le librerie `.vslib`; Application gestisce i contenitori ZIP standard `.vsapp`, i descrittori, gli inventari, la preparazione e i cicli di vita dei contenuti. Mantenere ZIP, adattatori crittografici nativi e integrazione GUI al di fuori di Core. `VeroScriptApplicationPackages` adatta il `VeroScriptPackageRuntime` privo di HTTP ad ambienti congelati espliciti; l'apertura di un'applicazione non deve risolvere né installare pacchetti.

`BuildApplication` restituisce file di contenuto sigillati; `WriteArchive` serializza lo ZIP esterno. Il suo overload per immagini grezze deve preservare i byte dell'immagine precompilata e i metadati. `FApplication::Open` convalida il contenuto memorizzato. `ReadEntryPackage` ispeziona i metadati compilati senza caricare provider o eseguire factory d'ambiente. `Prepare` mantiene i proprietari dell'ambiente e dei byte; `FPreparedApplication::CompileSource` applica i valori predefiniti portabili di proprietà per la sorgente. Il caricamento e il ricaricamento della sessione devono utilizzare quel percorso comune.

## Integrità, proprietà e policy

Mantenere coerenti i controlli di inventario, la normalizzazione dei percorsi, le intestazioni ZIP locali, i permessi dei file, i limiti di dimensione/espansione e gli hash dei contenuti tra le forme directory, ZIP e file singolo. Rifiutare file extra, traversal, collisioni di maiuscole/minuscole e file speciali. Le cache scrivibili mantengono ricevute di proprietà e lease cooperativi di processo; le directory estranee falliscono e i consumatori mantengono i lease per il contenuto nativo materializzato. Il ricaricamento prepara insieme codice e ambiente ed esegue il rollback di entrambi in caso di fallimento; un catalogo nativo modificato richiede un nuovo ciclo di vita dell'applicazione.

I servizi di protezione autenticano il contenuto memorizzato prima che Core riceva il testo in chiaro. La verifica della firma utilizza la fiducia del consumatore e soglie di chiavi indipendenti; i servizi richiesti mancanti devono fallire senza ripiegare sul testo in chiaro. Il riassemblaggio di contenuto firmato richiede una nuova policy di firma esplicita. Mantenere i proprietari dei moduli crittografici nativi, non serializzare mai callback o chiavi segrete e mantenere la firma dei contenuti separata dalla firma della piattaforma. Gli ingressi sorgente preservano i valori predefiniti di compilazione senza importare percorsi del file system riservati allo sviluppo.

## Integrazione e verifica

La build radice controlla il modulo opzionale; `CMakeLists.txt` esporta separatamente Application e il suo adattatore per i pacchetti. Mantenere allineati insieme identità Core, esportazioni SDK, schemi in `Resources/Schemas`, adattatori Interop/linguaggio, CLI e delega del runtime. I test `VeroScriptApplicationTests` abilitati alla radice e i test opzionali `VeroScriptApplicationPackageServicesTests` coprono contenitori/preparazione e integrazione d'ambiente. Quando si modificano questi percorsi, verificare corruzione, errori di fiducia, cicli di vita dei proprietari, rollback, compilazione sorgente, rilocazione ed equivalenza tra directory/ZIP/file singolo. Il bootstrap/firma della piattaforma e l'esecuzione effettiva su dispositivo richiedono una propria validazione registrata; i controlli statici dei documenti non stabiliscono tali risultati.

`BuildApplication` accetta anche un'immagine applicativa Core già precompilata, preservandone i byte e i metadati host. `FApplicationServices::PreparePackage` configura i servizi host per l'ingresso compilato dopo che l'ambiente è pronto e prima del caricamento della Session; l'ispezione dell'immagine non la invoca. La callback opzionale `ProvidersReady` in `ConfigurePackageApplicationServices` fornisce agli adattatori di integrazione i provider registrati, il loro ambiente trattenuto e un selettore di backend proprietario. Il selettore preserva la precedenza tra opzioni host, servizi applicativi e valori predefiniti del progetto, inclusi i valori predefiniti di distribuzione integrati e le selezioni esplicitamente disabilitate. La GUI utilizza questi hook per preparare il contenitore `.vsapp` standard senza aggiungere dipendenze GUI o ZIP a Core. `PreparePackage` prepara solo binding e risorse; non deve eseguire il programma di ingresso.

<!-- docs-navigation -->

---

[Guida utente](../../User/it-IT/index.md) · [Documentazione per sviluppatori](../../../../../Resources/Docs/Developer/it-IT/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
