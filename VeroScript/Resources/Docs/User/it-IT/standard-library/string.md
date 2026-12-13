# Modulo stringhe

File del modulo: `string.vs`

Importarlo con:

```VeroScript
import "string.vs";
```

## Interrogazioni ed estrazione di sottostringhe

| Funzione | Descrizione |
| --- | --- |
| `std::strings::substring(string s, int64 start, int64 count)` | Restituisce fino a `count` byte UTF-8 a partire dall'offset in byte `start`. |
| `std::strings::find(string haystack, string needle)` | Restituisce il primo offset in byte UTF-8 corrispondente come `int64`, oppure `-1` se assente. |
| `std::strings::char_code(string s, int64 index)` | Restituisce il byte all'indice `index` come `int` (`0`–`255`). |
| `std::strings::contains(string s, string sub)` | Verifica se è presente una sottostringa. |
| `std::strings::starts_with(string s, string prefix)` | Verifica se una stringa inizia con un prefisso. |
| `std::strings::ends_with(string s, string suffix)` | Verifica se una stringa termina con un suffisso. |

Gli indici di stringa sono offset in byte UTF-8 in base zero, non indici di code point
Unicode. Un indice fuori intervallo produce un errore a runtime. `std::strings::find`, `std::strings::last_find`,
`std::strings::substring` e `std::strings::char_code` utilizzano lo stesso contratto di offset in byte.

## Suddivisione, unione e trasformazione

| Funzione | Descrizione |
| --- | --- |
| `std::strings::split(string s, string separator)` | Suddivide una stringa in un `array<string>`. |
| `std::strings::join(array<string> parts, string separator)` | Unisce un array di stringhe utilizzando un separatore. |
| `std::strings::trim_left(string s)` | Rimuove gli spazi bianchi ASCII da sinistra (tab, LF, tab verticale, form feed, CR, spazio). |
| `std::strings::trim_right(string s)` | Rimuove gli spazi bianchi da destra. |
| `std::strings::trim(string s)` | Rimuove gli spazi bianchi da entrambi i lati. |
| `std::strings::to_lower(string s)` | Converte il testo in minuscolo. |
| `std::strings::to_upper(string s)` | Converte il testo in maiuscolo. |
| `std::strings::replace(string s, string from, string to)` | Sostituisce le sottostringhe corrispondenti; restituisce la stringa originale quando `from` è vuota. |
| `std::strings::last_find(string haystack, string needle)` | Restituisce l'offset in byte dell'ultima occorrenza, oppure `-1` se assente. Una stringa di ricerca vuota restituisce `len(haystack)`. |
| `std::strings::repeat(string value, int64 count)` | Ripete una stringa `count` volte. Un conteggio negativo genera un errore a runtime. |
| `std::strings::remove_prefix(string value, string prefix)` | Rimuove `prefix` se presente; altrimenti restituisce la stringa originale. |
| `std::strings::remove_suffix(string value, string suffix)` | Rimuove `suffix` se presente; altrimenti restituisce la stringa originale. |

`std::strings::to_lower` e `std::strings::to_upper` modificano solo le lettere ASCII e preservano tutti gli altri byte UTF-8; non eseguono il case folding Unicode.

## Formattazione

Questo modulo fornisce due funzioni di formattazione: `format` usa campi tra parentesi graffe e `formatf` usa conversioni in stile printf. Le due grammatiche sono indipendenti e non devono essere mescolate.

Le firme pubbliche sono:

```text
string format(string fmt, array<string> args);
string formatf(string fmt, array<string> args);
```

Il codice di script può passare direttamente `string`, booleani, valori in virgola mobile e interi con o senza segno; il compilatore converte questi scalari in stringhe e li raccoglie in un `array<string>`. È inoltre possibile passare direttamente un `array<string>` esistente come secondo argomento.

```VeroScript
import "string.vs";

string text = format("value={}, name={}", 42, "VeroScript");
string hex = format("{:8X}", 255);
string legacy = formatf("value=%d", 42);
```

### Campi di `format`

| Forma | Significato |
| --- | --- |
| `{}` | Usa il successivo argomento automatico. |
| `{N}` | Usa un indice esplicito in base zero. |
| `{:spec}` / `{N:spec}` | Usa una specifica nella forma `[alignment][width][.precision][type]`. |
| `{{` / `}}` | Emette parentesi graffe letterali. |

L'allineamento è `<`, `>` o `^`, con allineamento a destra come predefinito. Larghezza e precisione sono limitate a valori compresi tra `0` e `1024` e usano il riempimento con spazi. Gli unici codici di tipo sono `x` e `X` per l'esadecimale minuscolo e maiuscolo. La precisione analizza un valore numerico finito ed emette cifre in virgola fissa. Non mescolare indici automatici ed espliciti; argomenti mancanti, parentesi graffe non bilanciate e specifiche non valide producono errori a runtime.

<a id="integer-formatting"></a>

`format` `x`/`X` gestisce ora interi decimali completi a 64 bit: valori positivi fino a `UINT64_MAX`, valori negativi fino a `INT64_MIN`, con complemento a due a 64 bit per i negativi. Pertanto `-1` diventa 16 caratteri `f`. Anche le conversioni intere di `printf` usano il parsing diretto a 64 bit. Larghezza e precisione restano limitate a `1024`.

### Conversioni di `formatf`

La forma della conversione è `%[flags][width][.precision][length]conversion`. I flag supportati sono `-`, `+`, spazio, `#` e `0`; larghezza e precisione sono limitate a valori compresi tra `0` e `1024` e `*` dinamico non è supportato. I modificatori di lunghezza `h`, `hh`, `l`, `ll`, `j`, `z` e `t` sono accettati per compatibilità sorgente ma non modificano la larghezza dei valori o l'ABI di VeroScript.

Le conversioni supportate sono:

| Conversione | Significato |
| --- | --- |
| `%d`, `%i` | Intero con segno. |
| `%u`, `%o`, `%x`, `%X` | Intero decimale, ottale o esadecimale minuscolo/maiuscolo non negativo. |
| `%f`, `%F`, `%e`, `%E`, `%g`, `%G` | Virgola mobile; la precisione predefinita è `6`. |
| `%c` | Un intero da `0` a `255` o una stringa di un byte; la precisione non è valida. |
| `%s` | Stringa; la precisione limita i byte emessi. |
| `%%` | `%` letterale senza consumare alcun argomento. |

`printf` utilizza la stessa grammatica di conversione di `formatf` e scrive direttamente sullo standard output. La forma multi-argomento di `print` utilizza la grammatica con parentesi graffe di `format`. Gli argomenti extra non consumati da una conversione vengono ignorati. Per le regole complete e i limiti di errore, vedere [Comportamento delle stringhe nel linguaggio](../language-basics/strings.md#formatting).
`std::strings::trim_left`, `std::strings::trim_right` e `std::strings::trim` rimuovono i byte ASCII da `0x09` a `0x0D` e lo spazio (`0x20`) alle rispettive estremità; i byte interni e non ASCII vengono preservati.

`len(s)`, `std::strings::find` e `std::strings::last_find` restituiscono `int64`; una corrispondenza mancante è `-1`. `std::strings::substring` utilizza un offset in byte e un conteggio `int64`: `start` può essere uguale a `len(s)`, `count` non deve essere negativo e un conteggio superiore ai byte rimanenti viene troncato al suffisso disponibile. `std::strings::char_code` accetta un indice in byte `int64` e restituisce il valore del byte come `int` (`0`–`255`). `std::strings::repeat` accetta un conteggio `int64` e rifiuta lunghezze oltre l'intervallo `int64`; continuano ad applicarsi i limiti di allocazione.

- [Fondamenti della libreria standard](foundation.md)

<!-- docs-navigation -->

---

[Documentazione utente](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../../en-US/standard-library/string.md) · [de-DE](../../de-DE/standard-library/string.md) · [es-ES](../../es-ES/standard-library/string.md) · [fr-FR](../../fr-FR/standard-library/string.md) · [it-IT](string.md) · [ja-JP](../../ja-JP/standard-library/string.md) · [ko-KR](../../ko-KR/standard-library/string.md) · [pt-BR](../../pt-BR/standard-library/string.md) · [ru-RU](../../ru-RU/standard-library/string.md) · [zh-CN](../../zh-CN/standard-library/string.md) · [zh-TW](../../zh-TW/standard-library/string.md)
