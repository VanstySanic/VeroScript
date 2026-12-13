# Modulo I/O

File del modulo: `io.vs`

Importarlo con:

```VeroScript
import "io.vs";
```

## File e directory

| Funzione | Descrizione |
| --- | --- |
| `std::io::read_file(string path)` | Legge un intero file di testo. |
| `std::io::write_file(string path, string content)` | Sovrascrive un file di testo. |
| `std::io::append_file(string path, string content)` | Accoda testo e crea il file se mancante. |
| `std::io::read_bytes(string path)` | Legge l'intero file in un buffer di byte di proprietà. |
| `std::io::read_bytes(string path, int64 max_bytes)` | Legge byte con un massimo esplicito; un input in eccesso è un errore. |
| `std::io::write_bytes(string path, region source)` | Sovrascrive con i byte provenienti da un buffer o da una vista. |
| `std::io::append_bytes(string path, region source)` | Accoda i byte provenienti da un buffer o da una vista. |
| `std::filesystem::exists(string path)` | Verifica se un percorso esiste. |
| `std::filesystem::delete_file(string path)` | Elimina un file. |
| `std::filesystem::is_file(string path)` | Verifica se il percorso si risolve in un file regolare. |
| `std::filesystem::is_directory(string path)` | Verifica se il percorso si risolve in una directory. |
| `std::filesystem::remove_dir(string path)` | Rimuove una singola directory vuota. |
| `std::filesystem::list_dir(string path)` | Restituisce un array con i nomi delle voci nella directory. |
| `std::filesystem::mkdir(string path)` | Crea una directory e le relative directory padre. |
| `std::filesystem::cwd()` | Restituisce la directory di lavoro corrente. |
| `std::filesystem::chdir(string path)` | Cambia la directory di lavoro corrente. |

L'ambito accessibile del file system dipende dai permessi dell'host e dalla directory di lavoro corrente. Gli errori di lettura, scrittura, eliminazione, creazione o cambio di directory vengono segnalati a runtime.
`std::filesystem::exists` restituisce `false` solo quando il percorso è assente; gli errori di ispezione vengono segnalati. `std::filesystem::delete_file` accetta file e collegamenti simbolici ma rifiuta le directory vere e proprie. `std::filesystem::chdir` cambia la directory di lavoro del processo host, influenzando altre sessioni e il codice host. Richiede sia il permesso di scrittura dell'ambiente sia il permesso di cambio directory del processo. Gli host C++ nativi impostano `FScriptCapabilities::bAllowProcessDirectoryChange`; gli host C, C# e Python concedono `PROCESS_DIRECTORY_CHANGE` tramite la propria maschera di capacità degli script.

`std::filesystem::is_file` e `std::filesystem::is_directory` seguono i collegamenti simbolici, restituiscono `false` per i percorsi mancanti e richiedono il permesso di lettura dei file. Gli altri errori di ispezione vengono segnalati. `std::filesystem::remove_dir` richiede il permesso di eliminazione dei file, restituisce `false` per un percorso mancante e rifiuta file, directory non vuote e collegamenti simbolici a directory. Non rimuove i contenuti in modo ricorsivo.

## Input standard

| Funzione | Descrizione |
| --- | --- |
| `std::io::read_line()` | Legge una riga senza il carattere di nuova riga finale; restituisce una stringa vuota a EOF. |
| `std::io::try_read_line()` | Restituisce un `optional` vuoto solo al normale EOF. |
| `std::io::try_read_token()` | Restituisce il token successivo, oppure un `optional` vuoto al normale EOF. |
| `std::io::pause()` | Attende una riga di input; restituisce immediatamente a EOF in un host non interattivo. |
| `std::io::read_token()` | Legge il successivo token separato da spazi bianchi. |
| `std::io::read_string()` | Legge un token stringa. |
| `std::io::read_int()` | Legge un token intero. |
| `std::io::read_double()` | Legge un token in virgola mobile. |
| `std::io::read_bool()` | Legge un token booleano. |

Le funzioni di input a token consumano valori separati da spazi bianchi. Usare `std::io::read_line` quando conta l'intera riga e una funzione tipizzata `read_*` quando i valori devono essere letti singolarmente.


- [Fondamenti della libreria standard](foundation.md)

`region` indica gli overload per buffer, vista e `readonly_view`. Le letture di file rifiutano le directory, incluse le directory vuote. I limiti di I/O in byte, il comportamento con zero esplicito e i contratti di EOF sono specificati nel [riferimento dei fondamenti](foundation.md#io-contract).

<!-- docs-navigation -->

---

[Documentazione utente](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../../en-US/standard-library/io.md) · [de-DE](../../de-DE/standard-library/io.md) · [es-ES](../../es-ES/standard-library/io.md) · [fr-FR](../../fr-FR/standard-library/io.md) · [it-IT](io.md) · [ja-JP](../../ja-JP/standard-library/io.md) · [ko-KR](../../ko-KR/standard-library/io.md) · [pt-BR](../../pt-BR/standard-library/io.md) · [ru-RU](../../ru-RU/standard-library/io.md) · [zh-CN](../../zh-CN/standard-library/io.md) · [zh-TW](../../zh-TW/standard-library/io.md)
