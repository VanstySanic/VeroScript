# Operatori

Gli operatori calcolano, confrontano, combinano o modificano i valori delle espressioni. VeroScript supporta operatori aritmetici, di confronto, logici, bit a bit, di assegnazione, di indicizzazione, di accesso ai membri e condizionali.

## Categorie di operatori

| Categoria | Operatori |
| --- | --- |
| Aritmetici | `+`, `-`, `*`, `/`, `%` |
| Confronto | `==`, `!=`, `<`, `>`, `<=`, `>=`, `in` |
| Logici | `!`, `&&`, `||` |
| Bit a bit | `&`, `|`, `^`, `<<`, `>>` |
| Assegnazione | `=`, `+=`, `-=`, `*=`, `/=`, `%=`, `&=`, `|=`, `^=`, `<<=`, `>>=` |
| Incremento/decremento | `++`, `--` |
| Condizionale | `condition ? when_true : when_false` |
| Accesso | `.`, `::`, `[]`, `()` |

## Precedenza e associatività

I livelli seguenti sono ordinati dalla precedenza più bassa alla più alta:

| Livello | Operatori | Associatività |
| --- | --- | --- |
| Assegnazione | `=`, `+=`, `-=`, `*=`, `/=`, `%=`, `&=`, `|=`, `^=`, `<<=`, `>>=` | destra |
| Condizionale | `?:` | destra |
| OR logico | `||` | sinistra |
| AND logico | `&&` | sinistra |
| OR bit a bit | `|` | sinistra |
| XOR bit a bit | `^` | sinistra |
| AND bit a bit | `&` | sinistra |
| Confronto | `==`, `!=`, `<`, `>`, `<=`, `>=`, `in` | sinistra |
| Shift | `<<`, `>>` | sinistra |
| Additivi | `+`, `-` | sinistra |
| Moltiplicativi | `*`, `/`, `%` | sinistra |
| Prefissi | `!`, `~`, `+`/`-` unari, `++`/`--` prefissi, `new`, `delete`, cast e `&` (marcatore esplicito di argomento per riferimento) | destra |
| Postfissi/accesso | chiamate `()`, indicizzazione `[]`, `.`, `::`, `++`/`--` postfissi | sinistra |

`&&` e `||` valutano per primo il proprio operando sinistro e applicano il cortocircuito. `?:` valuta per prima la condizione e poi esattamente un ramo. Al di fuori di queste garanzie, non fare affidamento sull'ordine relativo di valutazione degli operandi o degli argomenti di funzione quando gli effetti collaterali contano; suddividi tali operazioni in istruzioni separate. L'overloading degli operatori non modifica mai la precedenza né l'associatività. VeroScript non dispone di un operatore virgola generico; le espressioni separate da virgola sono supportate solo nelle clausole di inizializzazione e iterazione di un `for` classico.

Gli operatori hanno precedenza e associatività definite dal linguaggio. Usa le parentesi per rendere esplicito l'ordine di calcolo:

```VeroScript
int result = (a + b) * c;
bool valid = (value >= minimum) && (value <= maximum);
```

## Operatori aritmetici

`+`, `-`, `*`, `/` e `%` eseguono operazioni numeriche. `+` può anche concatenare valori dello stesso tipo di testo:

```VeroScript
int total = 10 + 2;
int remainder = total % 3;
string message = "value: " + to_string(total);
```

`string` e `wstring` non possono essere concatenati direttamente tra loro.

## Operatori di confronto e logici

Gli operatori di confronto producono risultati booleani. L'operatore di appartenenza `in` verifica se un valore è presente in un set (`set`, `multiset`, `ordered_multiset`) o se una chiave esiste in una mappa (`map`, `multimap`, `ordered_map`, `ordered_multimap`). Gli array ordinari (`array<T>` e array a dimensione fissa) vengono rifiutati da `in`. Gli operatori logici combinano espressioni booleane:

```VeroScript
bool in_range = value >= 0 && value <= 100;
bool invalid = value < 0 || value > 100;
bool enabled = !disabled;
bool has_key = "timeout" in settings;
```

Poiché gli operatori di uguaglianza (`==`, `!=`) e relazionali (`<`, `>`, `<=`, `>=`) condividono lo stesso livello di precedenza associativo a sinistra, usa esplicitamente le parentesi nei confronti misti: `1 < 2 == true` viene valutato come `(1 < 2) == true` (`true`, e gli editor emettono un suggerimento di raggruppamento), mentre `true == 1 < 2` viene analizzato come `(true == 1) < 2` ed è un errore di tipo in fase di compilazione; scrivi invece `true == (1 < 2)`.

## Operatori di assegnazione

`=` esegue l'assegnazione ordinaria. L'assegnazione composta combina un'operazione con l'assegnazione:

```VeroScript
value = 10;
value += 2;
value *= 3;
```

Entrambi i lati di un'assegnazione devono soddisfare le regole di conversione del linguaggio. L'assegnazione non cambia il tipo statico della variabile a sinistra. Le assegnazioni composte (`+=`, `-=`, ecc.) e `++`/`--` prefissi/postfissi convertono e riscrivono il valore aggiornato nel tipo dichiarato dello slot di destinazione (ad esempio, gli slot `int8` o `uint16` conservano la propria larghezza scalare e la presenza del segno dichiarate invece di allargare lo slot).

## Operatori di accesso

L'operatore di indicizzazione `[]` accede a un elemento di array o contenitore. `.` e `::` sono rigorosamente separati in base all'entità sulla sinistra:

- Usa `.` per espressioni di valore e di istanza: campi di istanza, metodi di istanza e membri statici acceduti attraverso un'istanza (`obj.static_member`).
- Usa `::` per entità di scope e di tipo: namespace (`std::print`, `Math::add`), membri statici su un tipo (`Counter::total`), tipi annidati, valori enum (`Color::Red`), `Super::member` e chiamate esplicite ai metodi degli antenati (`obj.Base::value()`).

```VeroScript
int first = values[0];
point.x = 10;
Color color = Color::Red;
```

Usare `.` su un namespace, tipo, enum o `Super` (come `std.print`, `Color.Red`, `Counter.total` o `Super.value()`), oppure usare `::` su una normale espressione di istanza (come `point::x`), è un errore a tempo di compilazione. Un `::` iniziale avvia la ricerca dallo scope globale/radice (ad esempio `::std::print` o `::Math::add`) e non esegue il fallback sul namespace corrente, sugli alias locali o sulle direttive `using namespace`.

## Overloading degli operatori

I tipi definiti dall'utente possono dichiarare metodi operatore affinché il tipo partecipi a operazioni selezionate. Un overload deve soddisfare le regole del compilatore su parametri e tipi di ritorno; non eseguire l'overloading di un operatore con un significato sorprendente per il tipo.

Un operatore membro usa l'oggetto corrente come operando sinistro implicito. Una funzione operatore non membro può dichiarare esplicitamente i propri operandi:

```VeroScript
class Vec
{
public:
	int x;

	Vec(int value)
	{
		x = value;
	}

	Vec operator+(Vec other)
	{
		return Vec(x + other.x);
	}

	void operator+=(Vec other)
	{
		x = x + other.x;
	}

	bool operator==(Vec other)
	{
		return x == other.x;
	}

	int operator[](int index)
	{
		return x + index;
	}
};

Vec operator+(int value, Vec vector)
{
	return Vec(value + vector.x);
}

Vec sum = Vec(3) + Vec(4);
Vec shifted = 1 + Vec(2);
int item = sum[0];
```

Gli overload di operatori possono coprire operazioni binarie e unarie, assegnazione composta, indicizzazione e sintassi di chiamata di funzione. Un tipo può anche dichiarare un operatore di conversione come `bool operator bool()` in modo che un oggetto possa essere convertito esplicitamente in un valore booleano:

```VeroScript
class Token
{
public:
	int value = 42;
	bool operator bool()
	{
		return value != 0;
	}
};

int main()
{
	Token token = Token();
	bool available = token;
	print(available);
	return 0;
}
```

Gli operatori booleani incorporati `&&` e `||` restano sempre a cortocircuito; gli overload definiti dall'utente non li sostituiscono. Un candidato operatore definito dall'utente viene preso in considerazione solo quando almeno un operando appartiene a un tipo utente o host sovraccaricabile, quindi un operatore che richiederebbe la conversione di due operandi primitivi non viene selezionato.

Alcune forme di confronto possono ottenere un comportamento speculare da un operatore base dichiarato, come usare `operator<` per supportare la direzione inversa. Preferisci dichiarare operatori che esprimano direttamente la semantica del tipo e mantieni gli operatori sovraccaricati coerenti con il loro significato familiare.

## Riferimenti negli overload degli operatori

Sia gli operandi degli operatori sia le chiamate ordinarie legano automaticamente i parametri per riferimento: `a + b` e `a[i]` non usano il marcatore di argomento di chiamata `&x` (che si applica solo alle chiamate di funzioni, metodi e costruttori, non alle espressioni di operatori). `T&` accetta archiviazione scrivibile dello stesso tipo canonico (dopo la normalizzazione degli alias); rifiuta oggetti `const`, temporanei e conversioni numeriche. `const T&` accetta archiviazione di sola lettura e temporanei convertiti.

Quando gli overload candidati hanno esattamente lo stesso tipo di operando in una singola posizione di parametro/operando, un candidato per valore viene preferito rispetto a un candidato per riferimento (e tra soli `T&` e `const T&`, un lvalue mutabile preferisce `T&` mentre un lvalue di sola lettura preferisce `const T&`). Quando più operandi favoriscono ciascuno un candidato diverso (ad esempio, un candidato è migliore sull'operando sinistro e un altro sull'operando destro), nessun candidato domina e il compilatore rifiuta l'espressione come genuinamente ambigua.

Un operatore che restituisce `T&` può essere usato come destinazione di un'assegnazione o come alias locale. Un risultato `const T&` è di sola lettura. La constness del ricevitore e le restrizioni di accesso ai membri si applicano anche agli operatori sovraccaricati. Continuano ad applicarsi i controlli sul ciclo di vita dei ritorni per riferimento; `return this` si riferisce all'handle dell'oggetto corrente.

L'incremento/decremento prefisso non usa parametri membro espliciti; il postfisso usa un tag `int` per valore. Un overload libero prefisso accetta l'operando, mentre un overload libero postfisso accetta l'operando più il tag. Un overload esplicito determina il proprio valore di ritorno: un'assegnazione composta `void` non può essere usata come valore oggetto, e un risultato non `void` non viene assegnato automaticamente alla destinazione.

`operator()` accetta argomenti predefiniti e i parametri variadici tipizzati del linguaggio. Gli altri operatori non possono usare né gli uni né gli altri. Il membro `operator=` accetta un parametro; un `operator=` libero viene rifiutato. L'inizializzazione alla dichiarazione mantiene il proprio comportamento di inizializzazione esistente.

Solo `operator()` e `operator[]` possono essere dichiarati `static`. Gli operatori ereditati usano gli argomenti generici del loro tipo dichiarante. Campi statici e variabili globali di namespace possono legarsi a parametri per riferimento; un campo di una struct temporanea non può legarsi a un riferimento mutabile.

Queste regole estendono il modello esistente degli operatori di VeroScript. `operator[]`/`operator()` liberi, confronti speculari e assegnazione composta sintetizzata restano estensioni del linguaggio. Gli handle di classe e i valori struct mantengono la semantica di VeroScript; non si tratta di supporto completo a puntatori, rvalue-reference o semantica move del C++.

Gli esempi in questa sezione si rivolgono ai backend di esecuzione VM, Mixed e JIT. Gli esportatori sorgente AOT hanno limiti di capacità separati: le nuove combinazioni di operatori con riferimenti, gli overload di assegnazione, i tag postfissi e i valori predefiniti/variadici chiamabili non sono ancora esportati e vengono rifiutati esplicitamente.

```VeroScript
class Cell
{
public:
	int value = 0;
	int& operator[](int index)
	{
		return value;
	}
	const int& operator[](int index) const { return value; }
	void operator()(int& target, const int& delta = 1) const { target += delta; }
	Cell& operator=(const int& next)
	{
		value = next;
		return this;
	}
	Cell& operator++()
	{
		value++;
		return this;
	}
	Cell operator++(int tag)
	{
		Cell old = Cell();
		old.value = value;
		value++;
		return old;
	}
};

void main()
{
	Cell cell = Cell();
	cell[0] = 3;
	cell[0] += 2;
	int number = 4;
	cell(number);             // number == 5
	cell(number, 2);          // number == 7
	print((cell++).value);    // 5
	print((++cell).value);    // 7
	(cell = 9)[0] = 10;
	const Cell view = cell;
	print(view[0]);           // 10
}
```

<!-- docs-navigation -->

---

[Documentazione utente](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../../en-US/language-basics/operators.md) · [de-DE](../../de-DE/language-basics/operators.md) · [es-ES](../../es-ES/language-basics/operators.md) · [fr-FR](../../fr-FR/language-basics/operators.md) · [it-IT](operators.md) · [ja-JP](../../ja-JP/language-basics/operators.md) · [ko-KR](../../ko-KR/language-basics/operators.md) · [pt-BR](../../pt-BR/language-basics/operators.md) · [ru-RU](../../ru-RU/language-basics/operators.md) · [zh-CN](../../zh-CN/language-basics/operators.md) · [zh-TW](../../zh-TW/language-basics/operators.md)
