# Il namespace standard `std`

VeroScript fornisce un namespace `std` riservato dal linguaggio per i contenitori incorporati, i tipi valore di utilità, i tipi di riflessione e le funzioni di runtime pubbliche. Il nuovo codice dovrebbe utilizzare la grafia qualificata `std::`. Le utilità di modulo utilizzano namespace figli organizzati per responsabilità; forme piatte obsolete come `std::contains` e `std::read_file` non sono alias.

## Regole di risoluzione

Usa `std::name` o la forma qualificata dalla radice `::std::name` (`std.name` è un errore a tempo di compilazione). Le forme esplicite `std::` e `::std::` risolvono direttamente la dichiarazione standard del linguaggio o della libreria standard e restano isolate da tipi o funzioni utente con lo stesso nome breve: ad esempio, dichiarare una `class pair<K, V>` o una `class handle<T>` utente non dirotta `std::pair<K, V>`, `std::handle<T>` o `std::shared<T>`. Quando nessuna dichiarazione utente nasconde il nome breve, `pair<K, V>` non qualificato e `std::pair<K, V>` si riferiscono allo stesso tipo standard. Gli alias non creano una seconda ABI dei contenitori né aggiungono dispatch a runtime. Le funzioni di formattazione sono punti di ingresso pubblici forniti dal compilatore; le altre funzioni sorgente della libreria standard seguono comunque le normali regole di importazione.

```VeroScript
import "math.vs";

int main()
{
	std::array<int> values = {2, 3, 5};
	std::optional<int> selected = std::optional<int>(values[0]);

	std::print("selected={}, root={}", selected.get(), std::sqrt(81.0));
	return 0;
}
```

I tipi core del linguaggio e le funzioni di runtime dirette mantengono le loro grafie canoniche non qualificate: `array<int>` e `std::array<int>`, oppure `print(...)` e `std::print(...)`, si riferiscono alla stessa funzionalità del linguaggio. Le API appartenenti a moduli sono intenzionalmente accessibili solo tramite namespace; usa nomi come `std::algorithm::sort` e `std::strings::contains` dopo aver importato il relativo modulo. Non si tratta di un livello di inoltro di compatibilità per vecchi nomi `std`; le grafie piatte `std` rimosse non vengono risolte.

`std` è riservato. Uno script non può aggiungere dichiarazioni a `std` o a uno dei suoi namespace figli. Inoltre, gli alias di namespace non modificano la visibilità dei moduli: un alias verso una funzione sorgente della libreria standard richiede comunque di importare il modulo che la fornisce.

## Alias di tipo

La tabella seguente elenca gli alias di tipo pubblici. La colonna di destra indica l'identità del tipo di linguaggio o di riflessione esistente.

| Grafia `std::` | Nome canonico |
| --- | --- |
| `string`, `wstring` | `string`, `wstring` |
| `array`, `map`, `multimap` | Contenitori omonimi |
| `ordered_map`, `ordered_multimap` | Mappe ordinate omonime |
| `set`, `multiset`, `ordered_multiset` | Set omonimi |
| `queue`, `priority_queue`, `stack`, `deque` | Contenitori sequenziali omonimi |
| `channel`, `task`, `concurrent::task_group`, `concurrent::mutex`, `concurrent::counting_semaphore` | Tipi canale, task concorrente, mutex e semaforo |
| `pair` | `pair` |
| `optional`, `weak` | Tipi opzionale e riferimento debole omonimi |
| `shared`, `handle` | `handle` |
| `delegate`, `multicast_delegate` | `delegate`, `multicast_delegate` |
| `type`, `field_info`, `method_info` | Tipi di informazioni di riflessione |
| `module_info`, `function_info`, `global_info` | Tipi di informazioni su modulo, funzione e globale |
| `enum_member_info` | Tipo di informazioni su membro di enum |
| `Equatable<T>`, `Hashable<K>` | Concept standard per la confrontabilità con `==` e l'idoneità come chiave di contenitore |

Gli alias modificano solo la grafia nel sorgente. Gli argomenti generici continuano a essere verificati secondo le regole originali del tipo, quindi `std::map<string, int>` rimane una mappa a due parametri.

## Grafie di conversione

Le funzioni di conversione incorporate rimangono globali: usa `cast<T>`, `try_cast<T>`, `const_cast<T>` e `(T)expression` tra parentesi senza prefisso `std::`. Forme come `std::cast<T>` e `std::try_cast<T>` non sono alias documentati. Vedi [Conversioni di tipo](../language-reference/type-conversions.md) per il loro comportamento e le regole di fallimento.

```VeroScript
const int published = 41;
double precise = cast<double>(published);
optional<int> narrowed = try_cast<int>(precise);
```

## Alias di funzione

### Funzioni di runtime dirette

Questi nomi si riferiscono a funzioni incorporate o fornite direttamente dal runtime:

| Categoria | Funzioni |
| --- | --- |
| Output e formattazione | `print`, `eprint`, `printf`, `format`, `formatf`, `assert`, `std::console::{write, error, flush, clear, is_interactive}` |
| Lunghezza e conversione | `len`, `to_string`, `to_wstring`, `to_int`, `to_unsigned`, `to_int64`, `to_uint64`, `to_double`, `to_float` |
| Numeriche | `abs`, `min`, `max` |
| Protocollo chiavi contenitore | `std::hash(k)`, `std::key_equal(a, b)` |
| Utilità di runtime | `range`, `exit` |

Le funzioni relative a tempo, console, thread e ambiente utilizzano nomi organizzati per responsabilità: `std::chrono::now`, `std::chrono::steady_now`, `std::this_thread::sleep`, `std::environment::getenv` e `std::environment::setenv`. Non viene mantenuto alcun corrispondente alias piatto sotto `std`:

```VeroScript
int main()
{
	std::print("elapsed={}", std::chrono::now() > 0.0);
	string mode = std::environment::getenv("MODE");
	std::this_thread::sleep(1);
	return 0;
}
```

### Funzioni di modulo

I nomi seguenti sono le grafie nel namespace standard delle funzioni esportate dalla libreria standard. Seguono comunque le normali regole di `import`:

| Modulo | Funzioni |
| --- | --- |
| `io.vs` | `std::io::{read_file, write_file, append_file, read_line, pause, read_token, read_string, read_int, read_double, read_bool}` |
| `io.vs` | `std::filesystem::{delete_file, exists, is_file, is_directory, remove_dir, list_dir, mkdir, cwd, chdir}` |
| `string.vs` | `std::strings::{substring, find, last_find, char_code, contains, starts_with, ends_with, trim_left, trim_right, trim, split, join, to_lower, to_upper, replace, repeat, remove_prefix, remove_suffix}` |
| `path.vs` | `std::filesystem::{basename, dirname, join_path, extension, change_extension}` |
| `concurrent.vs` | `std::concurrent::{channel_send, channel_recv, channel_close, send, recv, close, make_channel, try_send, send_for, try_recv, recv_for, is_closed, pending, capacity, spawn, spawn_task, join_task, cancel_task, cancel_requested, when_all, cancel_all, make_mutex, mutex_lock, mutex_try_lock, mutex_lock_for, mutex_unlock, make_semaphore, semaphore_acquire, semaphore_try_acquire, semaphore_acquire_for, semaphore_release, make_synchronized, synchronized_load, synchronized_store, synchronized_exchange, synchronized_fetch_add}` |
| `math.vs` | Nomi numerici piatti: `std::{sqrt, sin, cos, tan, floor, ceil, round, trunc, pow, exp, log, log2, asin, acos, atan2, isfinite, isnan, pi, e, clamp, clamp_int}` |
| `algorithm.vs` | `std::algorithm::{sort, reverse, find_index, count, lower_bound, binary_search, fill, copy, contains, equal, is_sorted, min_index, max_index, rotate, shuffle}` |
| `numeric.vs` | `std::numeric::{accumulate, sum, average}` |
| `random.vs` | `std::random::{make_engine, seed, next_uint, next_bounded_uint, next_int, next_double, next_double_range, next_bool}` |
| `traits.vs` | Query e trasformazioni di tipo a tempo di compilazione in `std::traits::*` (vedi [Type traits a tempo di compilazione](../standard-library/traits.md)); indipendente da `std::i18n` |

Ad esempio, `std::sqrt` è disponibile nell'esempio precedente perché il file importa `math.vs`. Scrivere semplicemente `std::sqrt` non carica un modulo della libreria standard; `std::format` e `std::formatf` sono punti di ingresso di formattazione forniti dal compilatore e non richiedono `string.vs` solo per essere risolti.

## Chiamate di estensione uniformi

Una funzione libera visibile può essere chiamata utilizzando il suo primo argomento come ricevitore:

```VeroScript
int grow(Counter& self, int amount)
{
	/* ... */
}

counter.grow(2); // grow(counter, 2)
```

I membri reali di script, virtuali, dell'host e incorporati hanno sempre la precedenza. Solo quando nessun membro reale corrisponde il compilatore prova la chiamata equivalente a funzione libera. Inferenza generica, risoluzione degli overload, importazioni, visibilità dei pacchetti, valori predefiniti, conversioni e regole `T&`/`const T&` sono condivisi con le chiamate ordinarie. Un ricevitore per riferimento si lega implicitamente; se esistono entrambe le forme, un overload compatibile con ricevitore per riferimento è preferito rispetto alla copia del ricevitore. Questa trasformazione avviene esclusivamente a tempo di compilazione.

`concurrent.vs` utilizza questo meccanismo per i canali:

```VeroScript
import "concurrent.vs";

channel<int> messages = channel<int>();
messages.send(42);
int value = messages.recv();
messages.close();
```

## Confini

- Uno script non può dichiarare `namespace std` né registrare un tipo o una funzione utente sotto l'albero dei nomi `std`.
- Gli alias `std::` non sono importazioni di moduli; i moduli restano controllati da `import`, `export` e dalle regole di visibilità dei pacchetti.
- Non fare affidamento su nomi che iniziano con `__`. Le grafie `std::` documentate e le pagine della libreria standard costituiscono l'interfaccia pubblica stabile.

La tabella completa degli alias è gestita dal registro della libreria standard del runtime. Vedi [Namespace](namespaces.md) per le regole ordinarie sui namespace e [Riferimento della libreria standard](../standard-library/index.md) per le firme dei moduli.

<!-- docs-navigation -->

---

[Documentazione utente](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../../en-US/language-basics/standard-namespace.md) · [de-DE](../../de-DE/language-basics/standard-namespace.md) · [es-ES](../../es-ES/language-basics/standard-namespace.md) · [fr-FR](../../fr-FR/language-basics/standard-namespace.md) · [it-IT](standard-namespace.md) · [ja-JP](../../ja-JP/language-basics/standard-namespace.md) · [ko-KR](../../ko-KR/language-basics/standard-namespace.md) · [pt-BR](../../pt-BR/language-basics/standard-namespace.md) · [ru-RU](../../ru-RU/language-basics/standard-namespace.md) · [zh-CN](../../zh-CN/language-basics/standard-namespace.md) · [zh-TW](../../zh-TW/language-basics/standard-namespace.md)
