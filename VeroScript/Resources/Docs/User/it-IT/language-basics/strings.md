# Stringhe

VeroScript fornisce due tipi di testo: `string` e `wstring`. Entrambi rappresentano valori testuali, ma sono tipi distinti e non possono essere mescolati in assegnazioni, confronti o concatenazioni senza una conversione esplicita. Questa pagina descrive il comportamento delle stringhe e gli helper comuni in `string.vs`; la sintassi dei letterali è trattata in [Letterali](literals.md).

## Tipi di testo

I letterali stringa ordinari hanno tipo `string`, mentre i letterali stringa wide hanno tipo `wstring`:

```VeroScript
string name = "VeroScript";
wstring title = L"Language reference";
```

Sia `string` sia `wstring` supportano `len`, il confronto di uguaglianza e la concatenazione con valori dello stesso tipo di testo. Gli operandi di una concatenazione devono appartenere allo stesso tipo di testo:

```VeroScript
string message = "Hello, " + name;
wstring heading = L"Vero" + L"Script";
```

Usa `to_wstring` o `to_string` per una conversione esplicita tra i due tipi di testo:

```VeroScript
wstring wide_name = to_wstring(name);
string narrow_name = to_string(wide_name);
```

Usa `to_string` anche quando converti valori numerici o booleani in testo. Questo mantiene esplicita la conversione anziché affidarsi a concatenazioni implicite tra tipi misti:

```VeroScript
string summary = "count=" + to_string(3);
```

## Libreria standard delle stringhe

Gli helper per le stringhe sono forniti da `string.vs`. Importa il modulo prima di utilizzarli:

```VeroScript
import "string.vs";
```

Le funzioni comuni includono:

| Funzione | Descrizione |
| --- | --- |
| `std::strings::substring(s, start, count)` | Estrae un numero specificato di caratteri a partire da `start`. |
| `std::strings::find(s, needle)` | Cerca una sottostringa e ne restituisce la posizione; restituisce un valore negativo se non trovata. |
| `std::strings::char_code(s, index)` | Restituisce il codice del carattere a un determinato indice. |
| `std::strings::contains(s, sub)` | Verifica se una sottostringa è presente. |
| `std::strings::starts_with(s, prefix)` | Verifica se una stringa inizia con un prefisso. |
| `std::strings::ends_with(s, suffix)` | Verifica se una stringa termina con un suffisso. |
| `std::strings::trim_left(s)` / `std::strings::trim_right(s)` | Rimuove gli spazi bianchi dal lato sinistro o destro. |
| `std::strings::trim(s)` | Rimuove gli spazi bianchi da entrambi i lati. |
| `std::strings::split(s, separator)` | Suddivide una stringa in un `array<string>`. |
| `std::strings::join(parts, separator)` | Unisce un array di stringhe utilizzando un separatore. |
| `std::strings::to_lower(s)` / `std::strings::to_upper(s)` | Converte il testo in minuscolo o in maiuscolo. |
| `std::strings::replace(s, from, to)` | Sostituisce le sottostringhe corrispondenti con il testo specificato. |
| `std::strings::last_find(s, needle)` | Restituisce l'offset in byte dell'ultima corrispondenza, oppure `-1` se assente. |
| `std::strings::repeat(s, count)` | Ripete `s`; un conteggio negativo è un errore di runtime. |
| `std::strings::remove_prefix(s, prefix)` / `std::strings::remove_suffix(s, suffix)` | Rimuove un prefisso o suffisso corrispondente, altrimenti restituisce `s`. |

Queste funzioni restituiscono nuovi valori e non modificano la stringa di input. Ad esempio:

```VeroScript
import "string.vs";

string raw = "  red,green,blue  ";
array<string> colors = std::strings::split(std::strings::trim(raw), ",");
string normalized = std::strings::join(colors, " | ");
print(normalized);
```

`trim_left`, `trim_right` e `trim` rimuovono i byte di spazio bianco ASCII da `0x09` a `0x0D` e lo spazio (`0x20`). Gli indici delle stringhe sono offset di byte UTF-8 a base zero, non indici di code point Unicode. `len`, `find` e `last_find` restituiscono `int64`; nessuna corrispondenza è `-1`. Gli offset/conteggi di slice, gli indici di `char_code` e i conteggi di `repeat` utilizzano `int64`. Vedi [Modulo string](../standard-library/string.md) per limiti e tipi di ritorno.

<a id="formatting"></a>

## Formattazione

VeroScript fornisce due dialetti di formattazione indipendenti. `format` utilizza campi tra parentesi graffe; `formatf` e `printf` utilizzano conversioni in stile `printf`. Non mescolare i due dialetti nella stessa stringa di formato.

### Formattazione con parentesi graffe

La firma pubblica in `string.vs` è:

```text
string format(string fmt, array<string> args);
```

Il codice di script passa normalmente gli argomenti scalari direttamente. Il compilatore converte `string`, booleani, valori in virgola mobile e interi con o senza segno in stringhe e li raccoglie nell'array degli argomenti:

```VeroScript
import "string.vs";

string message = format("name={}, score={}", "Ada", 97);
print(message);
```

Se esiste già un `array<string>`, può essere passato direttamente come secondo argomento:

```VeroScript
import "string.vs";

array<string> args = array<string>();
args.push("Ada");
args.push("97");
string message = format("name={}, score={}", args);
```

Le forme dei campi sono:

| Forma | Significato |
| --- | --- |
| `{}` | Usa il prossimo argomento automatico, partendo dall'indice `0`. |
| `{N}` | Usa un indice di argomento esplicito a base zero, come `{0}`. |
| `{:spec}` | Usa il prossimo argomento automatico con una specifica di formato. |
| `{N:spec}` | Usa un indice esplicito con una specifica di formato. |
| `{{` / `}}` | Emette una parentesi graffa letterale `{` / `}`. |

La specifica di formato ha la forma `[alignment][width][.precision][type]`:

| Parte | Valori accettati | Significato |
| --- | --- | --- |
| Allineamento | `<`, `>`, `^` | Allineamento a sinistra, a destra o centrato; l'allineamento a destra è predefinito. |
| Larghezza | Intero decimale da `0` a `1024` | Riempie con spazi un risultato più corto; non tronca mai il valore. |
| Precisione | `.decimal-integer`, da `0` a `1024` | Analizza un valore numerico finito ed emette l'output in virgola fissa con quel numero di cifre. |
| Tipo | `x`, `X` | Converte un intero decimale in esadecimale minuscolo o maiuscolo. |

La conversione `x`/`X` in `format` analizza un intero decimale a 32 bit con segno ed emette la relativa rappresentazione esadecimale a 32 bit. Usa `%x` o `%X` con `formatf` quando è richiesto l'intero intervallo a 64 bit senza segno.

Ad esempio:

```VeroScript
import "string.vs";

string right = format("{:>6}", "ok");   // "    ok"
string left = format("{:<6}", "ok");    // "ok    "
string center = format("{:^6}", "ok");  // "  ok  "
string fixed = format("{:.2}", "1.5");  // "1.50"
string hex = format("{:X}", "255");     // "FF"
string repeated = format("{0} / {0}", "same");
string braces = format("{{value}}", array<string>()); // "{value}"
```

L'indice automatico avanza solo quando viene utilizzato un campo automatico. Per evitare risultati inattesi, usa in modo coerente l'indicizzazione automatica o quella esplicita all'interno della stessa stringa di formato. Argomenti mancanti, parentesi graffe non bilanciate, specifiche non valide e valori non analizzabili per una specifica numerica producono errori di runtime. Gli argomenti extra non referenziati da alcun campo vengono ignorati.

### Formattazione `printf`

La firma pubblica di `formatf` è:

```text
string formatf(string fmt, array<string> args);
```

Il codice di script può passare direttamente anche argomenti scalari. `printf` utilizza la stessa grammatica ma scrive direttamente sullo standard output. Una conversione ha la seguente forma:

```text
%[flags][width][.precision][length]conversion
```

| Parte | Valori accettati o limiti |
| --- | --- |
| Flag | `-` allinea a sinistra, `+` mostra il segno positivo, lo spazio antepone uno spazio ai numeri positivi, `#` abilita i prefissi alternativi e `0` abilita il riempimento con zeri. |
| Larghezza | Intero decimale da `0` a `1024`; la larghezza dinamica `*` non è supportata. |
| Precisione | `.digits`, da `0` a `1024`; la precisione dinamica `.*` non è supportata. |
| Lunghezza | `h`, `hh`, `l`, `ll`, `j`, `z` e `t` sono accettati per compatibilità sorgente, ma non modificano la larghezza o l'ABI dei valori VeroScript. |
| Conversione | `d`, `i`, `u`, `o`, `x`, `X`, `f`, `F`, `e`, `E`, `g`, `G`, `c` e `s`. |

Le conversioni richiedono le seguenti forme di argomento:

| Conversione | Argomento e risultato |
| --- | --- |
| `%d`, `%i` | Intero con segno. |
| `%u` | Intero non negativo. |
| `%o` | Intero ottale. |
| `%x`, `%X` | Intero esadecimale minuscolo o maiuscolo. |
| `%f`, `%F` | Virgola mobile in notazione fissa; la precisione predefinita è `6`. |
| `%e`, `%E` | Notazione scientifica; le varianti maiuscole usano lettere maiuscole. |
| `%g`, `%G` | Rappresentazione predefinita in virgola mobile; le varianti maiuscole usano lettere maiuscole. |
| `%c` | Un intero da `0` a `255` oppure una stringa di un solo byte; la precisione non è valida. |
| `%s` | Una stringa; la precisione limita il numero di byte emessi. |
| `%%` | Emette un carattere `%` letterale senza consumare alcun argomento. |

`%c` e `%s` consentono solo il flag `-` e la larghezza; per le conversioni numeriche, la precisione ha la precedenza sul riempimento con zeri degli interi. Un `%` finale, argomenti mancanti, conversioni non supportate o valori non analizzabili per la conversione richiesta producono errori di runtime. Le conversioni in virgola mobile richiedono valori numerici finiti. Gli argomenti extra non consumati da alcuna conversione vengono ignorati.

```VeroScript
import "string.vs";

string text = formatf("d=%+06d x=%#08X f=%.2f s=%-5.3s c=%c", -42, 255, 3.14159, "abcdef", 65);
printf("%s%% done", text);
```

### Relazione con le funzioni di output

```VeroScript
import "string.vs";

print("name={}, score={}", "Ada", 97); // print's multi-argument form uses braces
printf("score=%03d", 7);                // printf always uses printf syntax
string value = format("score={}", 7);   // use format when a string is needed
```

Con un solo valore, `print` lo scrive direttamente; con una stringa di formato e argomenti aggiuntivi, utilizza la formattazione con parentesi graffe. `format` e `formatf` restituiscono stringhe, mentre `printf` scrive sullo standard output. `format`, `formatf` e `printf` non accettano argomenti per riferimento né espressioni `void` come argomenti di formattazione.

<!-- docs-navigation -->

---

[Documentazione utente](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../../en-US/language-basics/strings.md) · [de-DE](../../de-DE/language-basics/strings.md) · [es-ES](../../es-ES/language-basics/strings.md) · [fr-FR](../../fr-FR/language-basics/strings.md) · [it-IT](strings.md) · [ja-JP](../../ja-JP/language-basics/strings.md) · [ko-KR](../../ko-KR/language-basics/strings.md) · [pt-BR](../../pt-BR/language-basics/strings.md) · [ru-RU](../../ru-RU/language-basics/strings.md) · [zh-CN](../../zh-CN/language-basics/strings.md) · [zh-TW](../../zh-TW/language-basics/strings.md)
