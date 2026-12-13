# File e output atomico

`VeroScriptNetworkFiles.h` fornisce `FFileExecutor(context, options)`, un singolo pool condiviso delimitato per contesto; gli esecutori creati successivamente devono usare opzioni di pool identiche. Valori predefiniti: 2 worker, 32 attività in sospeso, blocchi da 64 KiB, polling di fallback di 2 ms. Intervalli: 1–8 worker, 1–4096 attività, blocchi al massimo pari al limite del buffer del contesto e 16 MiB. Le attività in eccesso segnalano `QueueFull`; i flussi bloccati non occupano un worker file.

I percorsi sono in UTF-8; i percorsi relativi richiedono un `BaseDirectory` assoluto esplicito, mai la directory corrente implicita. Le directory padre non vengono create; sono supportati solo file regolari. Le letture fissano l'intervallo dalla dimensione all'apertura; un troncamento successivo produce un errore `Read`, non uno snapshot concorrente del contenuto. Drena il `Body` di `Read` durante l'esecuzione prima di attendere. `Write` acquisisce uno stream a lettore singolo non ancora consumato e lo chiude in caso di successo, errore o annullamento; sorgenti riutilizzate o annullate segnalano `State`. `Read` supporta `Offset`/`Length`/`MaxBytes`, `Write` supporta `ExpectedLength`/`MaxBytes`. I conteggi nativi sono `uint64` con controlli di offset nativi con segno; gli script usano `int64` non negativi, con `-1` solo per lunghezza o totale sconosciuto.

L'output utilizza un file temporaneo esclusivo nella stessa directory, esegue il flush prima del commit per impostazione predefinita e non sovrascrive a meno che `ReplaceExisting` sia attivo. Il commit sostituisce atomicamente il contenuto visibile, senza garanzia di durabilità della directory in caso di interruzione di corrente. `PrefixPath`/`PrefixLength` copia un prefisso invariato di lunghezza esatta a blocchi delimitati, eventualmente sullo stesso target solo con sostituzione autorizzata. `ExpectedLength` include il prefisso. Lunghezze dichiarate inferiori o superiori segnalano `Protocol`, il superamento di `MaxBytes` segnala `Limit`. Risultati e quota vengono preparati prima del commit.

I file temporanei non confermati vengono rimossi a meno che `KeepPartial` sia attivo, nel qual caso `PartialPath` li identifica. L'annullamento logico può entrare in corsa con l'I/O o la ridenominazione di sistema e non può annullare file già confermati. `Progress` include `Bytes`, `TotalBytes` opzionale, `Path`, `PartialPath`, `CleanupSystemCode`, `PhysicalComplete` e `Commit` (`0 Uncommitted`, `1 Committing`, `2 Committed`, `3 Failed`). Attendi `PhysicalComplete` e ispeziona `Commit` ed `error`; un errore di pulizia preserva il codice nativo. `Executor.Close` arresta solo le proprie attività; `context.Shutdown` esegue il join di tutti i worker file e può attendere chiamate di sistema non interrompibili. I worker non eseguono script. Le quote gestite escludono le cache del sistema operativo e le copie del chiamante.

Negli script, `create_file_executor` o `create_file_executor_with_limits` configura il pool. `make_file_read_options` e `make_file_write_options` impostano percorso/base, intervalli e limiti di byte/tempo; le opzioni di scrittura aggiungono lunghezza attesa, prefisso e policy di commit. Continua a drenare ed eseguire il polling anziché bloccare il lavoro `HostDriven`.

## Valori predefiniti

| API | Valore |
| --- | --- |
| `FFileReadOptions::MaxBytes` | `256 MiB` |
| `FFileWriteOptions::MaxBytes` | `256 MiB` |
| `bReplaceExisting / bKeepPartial / bFlushToDisk` | `false / false / true` |

<!-- docs-navigation -->

---

[Network](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/it-IT/index.md)

[en-US](../../en-US/Reference/files.md) · [de-DE](../../de-DE/Reference/files.md) · [es-ES](../../es-ES/Reference/files.md) · [fr-FR](../../fr-FR/Reference/files.md) · [it-IT](files.md) · [ja-JP](../../ja-JP/Reference/files.md) · [ko-KR](../../ko-KR/Reference/files.md) · [pt-BR](../../pt-BR/Reference/files.md) · [ru-RU](../../ru-RU/Reference/files.md) · [zh-CN](../../zh-CN/Reference/files.md) · [zh-TW](../../zh-TW/Reference/files.md)
