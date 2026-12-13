# Tipi di dato

I tipi determinano come viene rappresentato un valore, quali operazioni gli possono essere applicate e quali conversioni sono consentite. I tipi di VeroScript si suddividono in tipi incorporati, contenitori e tipi definiti dall'utente.

## Tipi incorporati

| Categoria | Tipi |
| --- | --- |
| Nessun valore | `void` |
| Booleano | `bool` |
| Interi con segno | `char`, `short`, `int`, `long` |
| Interi senza segno | `unsigned char`, `unsigned short`, `unsigned int`, `unsigned long` |
| Interi a larghezza fissa | `int8`, `uint8`, `int16`, `uint16`, `int32`, `uint32`, `int64`, `uint64` |
| Virgola mobile | `float` (binary32), `double` (binary64) |
| Testo | `string`, `wstring` |

`void` può essere usato solo come tipo di ritorno di una funzione; non può essere usato per le variabili. Gli interi a larghezza fissa e `float`/`double` sono tipi distinti del linguaggio, non semplici alias documentali. Sono utili per interfacce e strutture dati che richiedono una larghezza esplicita o una precisa rappresentazione in virgola mobile.

Gli intervalli degli interi a larghezza fissa vanno da `-128` a `127` per `int8`, da `0` a `255` per `uint8`, da `-32768` a `32767` per `int16` e da `0` a `65535` per `uint16`; `int32`, `uint32`, `int64` e `uint64` utilizzano i corrispondenti intervalli con e senza segno a 32 e 64 bit. Un letterale al di fuori dell'intervallo di destinazione è un errore; non fare affidamento sul troncamento.

```VeroScript
int8 signed_byte = -128;
uint8 byte = 255u;
float single = 2.05f;
double precise = 2.05;
```

Un letterale in virgola mobile con suffisso `f`/`F` viene memorizzato come `float`; un letterale in virgola mobile senza suffisso viene memorizzato come `double`. Il loro comportamento di arrotondamento può quindi differire.

## Tipi contenitore

I tipi contenitore utilizzano argomenti di tipo per descrivere i tipi degli elementi o delle coppie chiave/valore:

```VeroScript
array<int> values = array<int>{1, 2, 3};
map<string, int> counts = map<string, int>();
set<string> names = set<string>();
queue<int> pending = queue<int>();
```

VeroScript fornisce queste categorie di contenitori:

- Contenitori sequenziali: `array`, `deque`.
- Contenitori associativi: `map`, `multimap`, `ordered_map`, `ordered_multimap`.
- Contenitori di insiemi: `set`, `multiset`, `ordered_multiset`.
- Adattatori: `queue`, `priority_queue`, `stack`.
- Contenitori concorrenti: `channel`.

Le operazioni sui contenitori, la semantica degli elementi e le regole di concorrenza sono trattate nei riferimenti dedicati ai contenitori e alla concorrenza.

## Array nativi

Gli array nativi a dimensione fissa collocano le proprie dimensioni dopo il tipo dell'elemento:

```VeroScript
int numbers[3] = {10, 20, 30};
int matrix[2][3] = {{1, 2, 3}, {4, 5, 6}};
```

`T[N]` include la propria lunghezza nel tipo, mentre `array<T>` è un contenitore array dinamico. Entrambi possono essere indicizzati, ma sono tipi diversi.

## Tipi definiti dall'utente

Gli utenti possono definire nuovi tipi con `struct`, `class`, `interface` ed `enum`:

```VeroScript
struct Point
{
	int x;
	int y;
};

enum class Color
{
	Red,
	Green,
	Blue
};
```

`struct` ha semantica per valore, mentre `class` ha identità condivisa. Vedi [Struct](structs.md) e [Classi](classes.md) per campi, metodi e semantica degli oggetti; vedi [Interfacce](interfaces.md) ed [Enum](enums.md) per quelle forme di tipo, mentre i generics sono trattati separatamente.

## `auto`

`auto` deduce il tipo di una variabile dal suo inizializzatore:

```VeroScript
auto count = 3;
auto values = array<int>{1, 2, 3};
```

Una dichiarazione `auto` deve avere un inizializzatore. L'inferenza avviene alla dichiarazione; successivamente la variabile mantiene un tipo statico definito.

## Qualificatori `const` a due livelli

`const` si applica direttamente ai tipi e agli slot di archiviazione (`readonly<T>` è stato rimosso nella versione 0.5.1). Per i tipi valore, `const S` e `S const` sono equivalenti. Per gli handle di classe e interfaccia, `const C` rende l'oggetto destinazione di sola lettura consentendo la riassegnazione dello slot, `C const` fissa lo slot consentendo la mutazione dell'oggetto e `const C const` fissa entrambi:

```VeroScript
const int count = 41;
const int& view = count;
print(view);
```

Vedi [Variabili](variables.md) e [Conversioni di tipo](../language-reference/type-conversions.md) per le regole di `const` a due livelli e l'escape dello slot esterno tramite `const_cast<T>`.

I nomi dei tipi incorporati `optional`, `weak`, `shared`, `type`, `field_info`, `method_info`, `module_info`, `function_info`, `global_info` ed `enum_member_info` sono riservati e non possono essere ridichiarati da uno script.

## Tipi di utilità forniti dal compilatore

VeroScript fornisce inoltre `optional<T>`, `weak<T>`, `pair<T, U>` e `shared<T>` / `handle<T>`. I loro costruttori, le regole di stato, il comportamento di proprietà e la semantica delle voci di mappa sono documentati in [Tipi di utilità per valori](value-utility-types.md).

`pair<T, U>` e `handle<T>` sono tipi generici incorporati "soft": una dichiarazione utente con lo stesso nome e la stessa arità generica ha la precedenza sulla forma fornita dal compilatore. Questo differisce dai nomi riservati in modo rigido elencati sopra.

## Conversioni di tipo

I tipi numerici compatibili possono essere convertiti secondo le regole del linguaggio. `string` e `wstring` non possono essere mescolati implicitamente; usa l'apposita funzione di conversione esplicita quando passi da un tipo di testo all'altro.

La validità di una conversione dipende dal tipo sorgente, dal tipo destinazione e dal contesto dell'espressione. I binding dell'host e le interfacce generiche dovrebbero usare tipi espliciti anziché fare affidamento su conversioni implicite ove possibile.

<!-- docs-navigation -->

---

[Documentazione utente](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../../en-US/language-basics/data-types.md) · [de-DE](../../de-DE/language-basics/data-types.md) · [es-ES](../../es-ES/language-basics/data-types.md) · [fr-FR](../../fr-FR/language-basics/data-types.md) · [it-IT](data-types.md) · [ja-JP](../../ja-JP/language-basics/data-types.md) · [ko-KR](../../ko-KR/language-basics/data-types.md) · [pt-BR](../../pt-BR/language-basics/data-types.md) · [ru-RU](../../ru-RU/language-basics/data-types.md) · [zh-CN](../../zh-CN/language-basics/data-types.md) · [zh-TW](../../zh-TW/language-basics/data-types.md)
