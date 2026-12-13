# Letterali

Un letterale è un valore scritto direttamente nel codice sorgente. VeroScript supporta letterali interi, in virgola mobile, carattere, stringa, stringa raw, stringa wide, booleani e nulli (`null` / `nullptr`).

## Letterali interi

Un intero senza prefisso è decimale. `0x`/`0X` seleziona l'esadecimale e `0b`/`0B` seleziona il binario:

```VeroScript
int decimal = 42;
int hexadecimal = 0x2A;
int binary = 0b101010;
```

I suffissi consentono di rendere espliciti l'intervallo o la presenza del segno:

```VeroScript
unsigned int unsigned_value = 100u;
long long_value = 100L;
int64 wide_value = 9223372036854775807i64;
uint64 unsigned_wide_value = 18446744073709551615u64;
```

I suffissi interi supportati includono le forme insensibili a maiuscole/minuscole di `u`, `l`, `ul`, `lu`, `i64` e `u64`. `l`/`L` seleziona il tipo `long` a 64 bit del linguaggio; `i64`/`u64` selezionano direttamente un letterale a 64 bit con segno o senza segno. I letterali senza suffisso e con `u` utilizzano il percorso a 32 bit. Il letterale deve essere rappresentabile dal suo tipo di destinazione.

Un underscore può separare due cifre valide per la base corrente, incluse le cifre nella parte frazionaria e nell'esponente di un letterale in virgola mobile: `1_000`, `0xFF_FF`, `0b1010_0101` e `1_2.5_0e1` sono validi. Un underscore non può essere adiacente a un prefisso di base, un punto decimale, un marcatore/segno di esponente, un suffisso o un altro underscore. Uno zero iniziale non seleziona l'ottale; `010` è il dieci decimale.

## Letterali in virgola mobile

Un numero con un punto decimale o un esponente viene analizzato come letterale in virgola mobile:

```VeroScript
double pi_approximation = 3.14159;
double scientific = 1.25e2;
double half = .5;
float small = .5f;
double fifty = .5e2;
```

La parte intera può essere omessa quando un punto decimale è immediatamente seguito da una cifra decimale. `.5`, `.5f` e `.5e2` sono quindi letterali in virgola mobile validi e rappresentano `0.5` come `double`, `0.5` come `float` e `50.0` come `double`. Un `.` isolato rimane la punteggiatura per l'accesso ai membri, e i suffissi interi come `i64` non si applicano a questa forma.

L'esponente usa `e` o `E` e può includere `+` o `-`. Un suffisso `f` o `F` identifica un letterale `float`; un letterale senza suffisso è un `double`.

I letterali decimali in virgola mobile usano `.` indipendentemente dalle impostazioni locali dell'host. Un letterale `f`/`F` viene arrotondato direttamente a binary32; un letterale senza suffisso viene arrotondato a binary64. L'overflow e i valori al di fuori dell'intervallo binary64 accettato sono errori di compilazione. Un valore rappresentabile come `double` ma troppo piccolo per `float` può arrotondarsi a zero, ad esempio `1e-100f`; questa regola sui letterali non implica che le API di parsing del testo a runtime accettino l'underflow a zero.

## Letterali carattere

Un letterale carattere ha tipo statico `char`, il tipo intero a 8 bit con segno del linguaggio:

```VeroScript
char letter = 'A';
char newline = '\n';
char byte_ff = '\xFF';
```

Un carattere diretto deve essere un singolo byte ASCII. `\xNN` scrive esattamente un pattern a 8 bit, quindi i valori da `\x80` a `\xFF` hanno valori `char` negativi. Le forme vuote, multi-carattere, non-ASCII, con escape Unicode e wide come `L'A'` vengono rifiutate.

## Stringhe e stringhe wide

Le stringhe ordinarie usano virgolette doppie. Una stringa wide aggiunge `L` prima delle virgolette di apertura:

```VeroScript
string text = "VeroScript";
wstring wide_text = L"text";
```

I letterali stringa supportano sequenze di escape, tra cui a capo e virgolette:

```VeroScript
string message = "first line\nsecond line";
string quoted = "say \"hello\"";
```

| Escape | `string` | `wstring` | `char` |
| --- | --- | --- | --- |
| `\\`, `\"`, `\'` | barra rovesciata o virgoletta con escape | barra rovesciata o virgoletta con escape | barra rovesciata o virgoletta con escape |
| `\0`, `\a`, `\b`, `\f`, `\n`, `\r`, `\t`, `\v` | un byte | un'unità di codice UTF-16 | un byte |
| `\xNN` | esattamente un byte grezzo | `U+00NN` | esattamente un pattern a 8 bit |
| `\uNNNN`, `\UNNNNNNNN` | scalare Unicode codificato in UTF-8 | scalare Unicode codificato in UTF-16 | non supportato |

Gli escape sconosciuti o incompleti sono errori di compilazione. Gli escape Unicode rifiutano i valori surrogati e i valori superiori a `U+10FFFF`. Una `string` è una sequenza di byte con lunghezza nota: il testo sorgente e le API testuali usano UTF-8, ma `\0` e `\xNN` possono introdurre NUL incorporati o byte arbitrari, quindi una `string` a runtime non è garantita come UTF-8 valida. Una `wstring` è una sequenza di unità di codice UTF-16 con lunghezza nota. La conversione esplicita UTF-8/UTF-16 segnala gli input non validi anziché sostituirli silenziosamente.

I letterali stringa ordinari (`"..."`) e stringa wide (`L"..."`) non possono estendersi su più righe sorgente. Le stringhe UTF-8 raw (`r"..."`) preservano le barre rovesciate e le interruzioni di riga senza elaborazione degli escape e possono estendersi su più righe sorgente (chiudendosi al primo `"` successivo senza delimitatori personalizzati né forma wide raw); vedi [Sintassi di base](basic-syntax.md). `string` e `wstring` sono tipi diversi e non possono essere mescolati direttamente; usa una conversione esplicita quando necessario.

Gli inizializzatori tra parentesi graffe per array, mappe, set e tipi espliciti possono avere una virgola finale, ad esempio `{1, 2,}` o `{'A': 1,}`. Gli inizializzatori vuoti restano `{}`. Una virgola iniziale, una virgola doppia o una virgola finale negli argomenti di funzione non è accettata.

## Booleani e null

I letterali booleani sono `true` e `false`:

```VeroScript
bool enabled = true;
bool finished = false;
```

Sia `null` sia `nullptr` sono parole chiave riservate che rappresentano lo stesso handle di oggetto nullo o valore di runtime nullo. Qualsiasi sorgente precedente che usava `null` come identificatore deve rinominarlo. Sono usati comunemente con oggetti classe e valori di runtime nullable:

```VeroScript
class Node
{
public:
	int value;
};

int main()
{
	Node node = nullptr;
	if (node == nullptr)
	{
		print("empty");
	}
}
```

<!-- docs-navigation -->

---

[Documentazione utente](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../../en-US/language-basics/literals.md) · [de-DE](../../de-DE/language-basics/literals.md) · [es-ES](../../es-ES/language-basics/literals.md) · [fr-FR](../../fr-FR/language-basics/literals.md) · [it-IT](literals.md) · [ja-JP](../../ja-JP/language-basics/literals.md) · [ko-KR](../../ko-KR/language-basics/literals.md) · [pt-BR](../../pt-BR/language-basics/literals.md) · [ru-RU](../../ru-RU/language-basics/literals.md) · [zh-CN](../../zh-CN/language-basics/literals.md) · [zh-TW](../../zh-TW/language-basics/literals.md)
