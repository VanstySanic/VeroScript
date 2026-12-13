# Fondamenti della libreria standard

<a id="foundation-imports"></a>

Importare `core.vs` o i singoli moduli per stringhe, I/O, percorsi, aggregazioni numeriche e concorrenza. `std::io::read_*` richiede `io.vs`; le funzioni d'ambiente, di orologio e di console rimangono fornite dal runtime. I nomi qualificati non sostituiscono le importazioni.

Il parsing accetta interi primitivi a larghezza fissa, `float`, `double` e `bool`, inclusi gli alias. Rimuove gli spazi bianchi ASCII esterni e confronta l'intera stringa. È consentito un solo segno; i valori senza segno rifiutano il segno meno, incluso `-0`. Una base esplicita (solo interi, `2..36`) non rimuove prefissi. I numeri decimali in virgola mobile rifiutano `NaN`, `Infinity`, testo esadecimale e valori fuori intervallo. `bool` accetta solo `true`/`false`. Un normale fallimento di parsing fa restituire `false` a `try_parse` senza modificare l'output. Argomenti non validi, limiti e annullamento sono errori.

Le posizioni nelle stringhe rimangono offset in byte UTF-8. `replace` usa corrispondenze non sovrapposte; un pattern vuoto restituisce l'input. `split` preserva le parti vuote. `trim` e la conversione di maiuscole/minuscole usano regole ASCII. La validazione UTF-8 rifiuta codifiche malformate; `encode`/`decode` preservano NUL, BOM e ritorni a capo e non eseguono alcuna sostituzione. `region` di seguito indica un overload effettivo per `buffer`, `view` o `readonly_view`.

<a id="io-contract"></a>

Solo il normale EOF produce un `optional` vuoto. Una riga vuota è una stringa vuota presente; un'ultima riga non terminata viene comunque restituita. LF e un singolo CR finale vengono rimossi. `MaxTextBytes` conta il contenuto rimanente della riga; un CR interno continua a essere conteggiato. Le letture a token lasciano il delimitatore finale. La funzione legacy `read_line` restituisce una stringa vuota a EOF; le letture rigorose a token segnalano EOF come errore. `read_bytes` con un massimo esplicito rifiuta l'overflow invece di troncare; zero consente solo un file vuoto. L'I/O in byte utilizza lease di memoria controllati. Le scritture su file possono aver già modificato il file quando si verifica un errore; `flush` non costituisce una garanzia di durabilità.

Le interrogazioni sui percorsi sono puramente lessicali e non accedono al file system. `native` usa la sintassi dell'host; `posix`/`windows` selezionano una sintassi esplicita portabile. `C:a` e `/a` non sono percorsi assoluti su Windows; i percorsi UNC completi sono assoluti. L'output Windows usa `/`. Rifiuta NUL, UNC incompleti e prefissi di dispositivo/verbatim. La normalizzazione non dimostra il contenimento in sandbox. `sum_as` converte ciascun elemento in `R` prima dell'addizione controllata. `sum_as` rifiuta gli array vuoti; `accumulate_as` restituisce il proprio valore iniziale. `R` deve essere un tipo numerico primitivo esplicito non booleano. `clamp` deduce un unico tipo comune, rifiuta tipi impliciti misti e limiti invertiti o NaN, e preserva un input NaN.

Le factory di sincronizzazione creano ruoli di canale privati. Le operazioni generiche di invio/ricezione/cambio capacità li rifiutano; restano disponibili la chiusura e le interrogazioni in sola lettura. I mutex sono non ricorsivi e di proprietà dell'esecutore logico; lo sblocco da parte di un altro esecutore è un errore, il tentativo o il blocco a tempo sullo stesso esecutore restituisce `false` e l'uscita del proprietario chiude i lock detenuti. I semafori memorizzano un conteggio di permessi e rifiutano il rilascio in eccesso. Le operazioni `synchronized` `load`/`store`/`exchange`/`fetch_add` utilizzano snapshot preparati e commit; un'operazione aritmetica fallita non svuota la cella. Queste operazioni non promettono assenza di lock a livello hardware.

Gli alias di task condividono lo stato Core. `await` consuma esattamente un risultato dopo il completamento del worker; il fallimento del worker o risultati mancanti/extra sono un errore, non una ricezione infinita. `await_for` restituisce un `optional` vuoto solo in caso di timeout e mantiene attivo il task. Un errore di preparazione o di limite prima del consumo preserva il risultato. Un gruppo convalida preventivamente capacità nulle, non valide e duplicate. I task precedentemente consumati rimangono consumati dopo un fallimento parziale; `size` segnala l'intervallo rimanente e un elemento terminale fallito viene rimosso da tale intervallo. `when_all` lascia invariato l'array di input consumando lo stato dei task. `cancel_all` richiede tutti gli annullamenti prima della pulizia; i worker rimangono di proprietà finché non escono effettivamente. L'annullamento non può forzare l'arresto di una chiamata host bloccata.

I limiti dell'host sono per operazione: `MaxTextBytes`, `MaxReadBytes` e `MaxSplitParts` sono `uint64`; zero non aggiunge alcun limite. Continuano ad applicarsi i limiti della piattaforma e della VM. I worker ereditano questa configurazione. Il lavoro nativo a blocchi utilizza il budget di esecuzione e l'annullamento correnti. `reverse`/`rotate`/`shuffle` preservano il multiset degli elementi in caso di interruzione; i percorsi osservatori preparano un riordinamento privato e pubblicano una sola volta senza invocare `clone`. `shuffle` rifiuta un array usato come proprio motore casuale e non annulla la casualità consumata. L'AOT autonomo rifiuta esplicitamente le operazioni che richiedono questi servizi Core prima di produrre output; le importazioni della libreria standard inutilizzate rimangono consentite.

Vedere [Modulo stringhe — Campi di `format`](string.md#integer-formatting).

`setenv(name, "")` memorizza un valore vuoto esistente. Usare `unsetenv` per eliminare; l'eliminazione di una variabile assente ha successo. `try_getenv` distingue tra assente e vuota. I nomi non devono essere vuoti né contenere `=` o NUL; i valori non devono contenere NUL. I nomi d'ambiente su Windows mantengono la semantica della piattaforma senza distinzione tra maiuscole e minuscole; i nomi POSIX mantengono la distinzione tra maiuscole e minuscole.

## API

```text
// string.vs
T std::strings::parse<T>(string text);
T std::strings::parse<T>(string text, int base);
bool std::strings::try_parse<T>(string text, T& output);
bool std::strings::try_parse<T>(string text, T& output, int base);
std::memory::buffer std::strings::encode_utf8(string text);
string std::strings::decode_utf8(region bytes);
bool std::strings::is_valid_utf8(string text);
bool std::strings::is_valid_utf8(region bytes);
// io.vs
optional<string> std::io::try_read_line();
optional<string> std::io::try_read_token();
std::memory::buffer std::io::read_bytes(string path);
std::memory::buffer std::io::read_bytes(string path, int64 max_bytes);
void std::io::write_bytes(string path, region source);
void std::io::append_bytes(string path, region source);
// path.vs: each query has both one- and two-argument overloads
bool std::filesystem::is_absolute(string path);
bool std::filesystem::is_absolute(string path, std::filesystem::path_style style);
string std::filesystem::root_path(string path);
string std::filesystem::root_path(string path, std::filesystem::path_style style);
string std::filesystem::lexically_normal(string path);
string std::filesystem::lexically_normal(string path, std::filesystem::path_style style);
// path_style: native, posix, windows
// numeric.vs / math.vs: R explicit, T inferred
R std::numeric::accumulate_as<R, T>(array<T> values, R initial);
R std::numeric::sum_as<R, T>(array<T> values);
T std::clamp<T>(T value, T low, T high);
// runtime-provided
optional<string> std::environment::try_getenv(string name);
void std::environment::unsetenv(string name);
```

## SDK

```text
C++: FEngineConfig.StandardLibraryLimits;
     VeroScriptSession::SetStandardLibraryLimits(FStandardLibraryLimits);
     VeroScriptVm::SetStandardLibraryLimits(FStandardLibraryLimits);
C:   vs_interop_session_set_stdlib_limits(session, &limits);
     vs_interop_stdlib_limits { struct_size, reserved=0, max_text_bytes,
                                max_read_bytes, max_split_parts };
C#:  VeroScriptSession.SetStandardLibraryLimits(VeroScriptStandardLibraryLimits);
Python: Session.set_stdlib_limits(max_text_bytes=0, max_read_bytes=0, max_split_parts=0);
WebAssembly: runtime.setStandardLibraryLimits(maxTextBytes, maxReadBytes, maxSplitParts);
```

Vedere [Modulo concorrenza — Richieste di annullamento dei task](concurrent.md#concurrency-aot-boundary).

<!-- docs-navigation -->

---

[Documentazione utente](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../../en-US/standard-library/foundation.md) · [de-DE](../../de-DE/standard-library/foundation.md) · [es-ES](../../es-ES/standard-library/foundation.md) · [fr-FR](../../fr-FR/standard-library/foundation.md) · [it-IT](foundation.md) · [ja-JP](../../ja-JP/standard-library/foundation.md) · [ko-KR](../../ko-KR/standard-library/foundation.md) · [pt-BR](../../pt-BR/standard-library/foundation.md) · [ru-RU](../../ru-RU/standard-library/foundation.md) · [zh-CN](../../zh-CN/standard-library/foundation.md) · [zh-TW](../../zh-TW/standard-library/foundation.md)
