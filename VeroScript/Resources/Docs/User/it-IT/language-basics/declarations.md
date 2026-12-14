# Alias di tipo e dichiarazioni speciali

VeroScript supporta gli alias di tipo e utilizza `= default` o `= delete` per rendere esplicito lo stato di costruttori, distruttori, metodi, operatori e funzioni libere.

## Alias di tipo

Usa `using` per assegnare un altro nome a un tipo esistente:

```VeroScript
using Ints = array<int>;
using Scores = map<string, int>;

Ints values = Ints{1, 2, 3};
Scores scores = Scores();
```

Anche `typedef` è supportato per gli alias di tipo:

```VeroScript
typedef array<string> Names;
Names names = Names();
```

Un alias di tipo non crea un nuovo tipo a runtime. Un alias può essere dichiarato a scope di modulo o in un blocco locale; un alias locale è visibile solo nel proprio scope.

## Esportare alias

Usa `export using` o `export typedef` a scope di modulo, anche all'interno di un namespace. `export using` utilizza la forma `Alias = Type`, mentre `export typedef` utilizza la forma `Type Alias`. Un alias ordinario rimane privato al proprio modulo; un alias locale rimane locale. I moduli che importano possono usare un alias esportato con la relativa qualificazione di namespace. `export import` inoltra gli alias esportati senza esporre quelli privati. `using namespace` influisce sulla ricerca dei nomi solo nel modulo o nello scope contenitore; `export using namespace` viene rifiutato.

Salva questo codice come `aliases.vs`:

```VeroScript
namespace Measures
{
	export using Count = int;
	export typedef string Label;
	using InternalCount = int;
}
```

```VeroScript
import "aliases.vs";

int main()
{
	Measures::Count count = 42;
	Measures::Label label = "total";
	print(count);
	return 0;
}
```

Salva il consumatore come `main.vs` ed esegui `veroscript main.vs`; stampa `42`. In alternativa è possibile importare una facciata contenente `export import "aliases.vs";`. Per distribuire una libreria binaria, esegui `veroscript --emit-package aliases.vslib aliases.vs`, quindi modifica l'importazione nel consumatore in `"aliases.vslib"`.

## Dichiarazioni predefinite (`= default`)

Un costruttore o un distruttore può utilizzare `= default` per richiedere un'implementazione generata dal compilatore:

```VeroScript
struct Token
{
	int value = 7;

	Token() = default;
	~Token() = default;
};
```

La costruzione predefinita combina i valori predefiniti dei campi con le normali regole di default del tipo. Scrivere `= default` rende esplicita l'intenzione di usare l'implementazione generata e mantiene visibile la dichiarazione nell'interfaccia del tipo.

## Dichiarazioni eliminate (`= delete`)

Usa `= delete` per mantenere una firma vietando esplicitamente quella forma di chiamata:

```VeroScript
struct Token
{
	Token() = default;
	Token(string text) = delete;

	int read() const
	{
		return 7;
	}
	int read(string mode) const = delete;
};
```

Chiamare un costruttore, metodo, operatore o funzione eliminato produce una diagnostica di compilazione. Le dichiarazioni eliminate sono utili per rifiutare chiamate implicite indesiderate o overload errati; non creano alcuna funzione vuota a runtime.

`= default` e `= delete` fanno parte della dichiarazione e non possono essere combinati con un corpo di funzione. Le funzioni virtuali e gli slot di interfaccia devono comunque soddisfare le regole di ereditarietà e implementazione.

## Alias di tipo generici (0.5.1)

A partire dalla versione 0.5.1, `typedef` utilizza la grafia in stile C `typedef Type Alias;` (la vecchia sintassi `typedef Alias = Type;` segnala una diagnostica di migrazione). Sia `using` sia `typedef` supportano alias di tipo generici a livello di modulo e di namespace (`template<typename T> using Boxed = shared<T>;` oppure `template<typename T> typedef array<T> List;`), inclusi argomenti di tipo predefiniti, deduzione degli argomenti, controllo della ricorsione ed esportazione in `.vslib`.

## Specificatori di tipo di espressione (`decltype`)

`decltype(expr)` può essere usato ovunque sia atteso un nome di tipo, incluse dichiarazioni di variabili, tipi di ritorno in coda e alias di tipo non riferimento. Il suo operando non viene valutato (non viene eseguito alcun effetto collaterale), e racchiudere tra parentesi un'espressione lvalue (`decltype((x))`) produce un tipo riferimento (`T&` o `const T&`). Gli alias di tipo ordinari continuano a vietare i tipi riferimento grezzi; usa `std::traits::remove_reference_t<decltype((x))>` quando occorre rimuovere un riferimento.

<!-- docs-navigation -->

---

[Documentazione utente](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../../en-US/language-basics/declarations.md) · [de-DE](../../de-DE/language-basics/declarations.md) · [es-ES](../../es-ES/language-basics/declarations.md) · [fr-FR](../../fr-FR/language-basics/declarations.md) · [it-IT](declarations.md) · [ja-JP](../../ja-JP/language-basics/declarations.md) · [ko-KR](../../ko-KR/language-basics/declarations.md) · [pt-BR](../../pt-BR/language-basics/declarations.md) · [ru-RU](../../ru-RU/language-basics/declarations.md) · [zh-CN](../../zh-CN/language-basics/declarations.md) · [zh-TW](../../zh-TW/language-basics/declarations.md)
