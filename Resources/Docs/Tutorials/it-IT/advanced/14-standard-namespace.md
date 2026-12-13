# 14: Usare il namespace standard `std`

Questo tutorial effettua il refactoring di un piccolo script che usa dichiarazioni non qualificate verso la grafia pubblica raccomandata `std`. `std::` è un alias a livello sorgente per i nomi standard; non crea un secondo tipo contenitore né altera il comportamento a runtime.

## Passaggio 1: preparare uno script di punteggi

Creare `scores.vs`:

```VeroScript
import "math.vs";
import "string.vs";

int main()
{
	array<int> scores = {81, 92, 88};
	optional<int> selected = optional<int>(scores[1]);
	double root = std::sqrt(81.0);

	print(format("selected={}, root={}", selected.get(), root));
	return 0;
}
```

Verificarlo ed eseguirlo prima così:

```powershell
veroscript --check scores.vs
veroscript scores.vs
```

La prima versione qualifica già la funzione matematica appartenente al modulo. Le funzioni della libreria standard appartenenti ai moduli sono disponibili solo tramite il proprio namespace `std` pubblico; solo la ristretta superficie core integrata resta globale.

## Passaggio 2: migrare a `std::`

Cambiare solo la qualificazione dei nomi, non l'algoritmo:

```VeroScript
import "math.vs";
import "string.vs";

int main()
{
	std::array<int> scores = {81, 92, 88};
	std::optional<int> selected = std::optional<int>(scores[1]);
	double root = std::sqrt(81.0);

	std::print(std::format("selected={}, root={}", selected.get(), root));
	std::print(std::strings::contains("scores", "core"));
	return 0;
}
```

Eseguire nuovamente gli stessi comandi di verifica ed esecuzione. `std::array<int>` e `array<int>` indicano lo stesso tipo del linguaggio, e `std::print` e `print` indicano la stessa funzione runtime. `std::` viene risolto durante la compilazione e non aggiunge alcun dispatch a runtime.

I punti di ingresso di matematica, I/O, filesystem, stringhe, percorsi, concorrenza, tempo, thread, ambiente e input tipizzato esistono solo nel namespace. Le rispettive forme non qualificate della libreria standard, così come nomi piatti di compatibilità come `std::now`, non sono forniti. Il codice utente può comunque definire una funzione non correlata con lo stesso nome non qualificato.

## Passaggio 3: comprendere i confini di importazione

Un alias del namespace standard non è un'importazione di modulo. Le funzioni sorgente della libreria standard richiedono comunque il modulo che le fornisce:

- `math.vs` fornisce `sqrt`, `sin`, `cos`, `tan`, `floor`, `ceil`, `round`, `trunc`, `pow`, `exp`, `log`, `log2`, `asin`, `acos`, `atan2`, `isfinite`, `isnan`, `pi`, `e`, `clamp` e `clamp_int`.
- `string.vs` fornisce query sulle stringhe tramite `std::strings`, inclusi `last_find`, `repeat`, `remove_prefix` e `remove_suffix`.
- `io.vs` fornisce operazioni su stream tramite `std::io` e operazioni sul filesystem tramite `std::filesystem`.
- `path.vs` aggiunge operazioni sui percorsi a `std::filesystem`; `concurrent.vs` usa `std::concurrent`.

Le funzioni runtime della console non richiedono un'importazione di modulo. Usare `std::console::write` e `std::console::error` per output senza ritorno a capo, `std::console::flush()` per pubblicare l'output in sospeso e `std::console::is_interactive()` per rilevare un terminale interattivo.

Ad esempio, rimuovere `import "math.vs";` non fa sì che `std::sqrt` carichi automaticamente il modulo math. Importare prima il modulo, poi usare il nome qualificato così che la dipendenza resti esplicita.

## Passaggio 4: migrare contenitori e tipi di valore

Il namespace standard copre anche mappe, insiemi, code, canali, task e tipi informativi di riflessione:

```VeroScript
int main()
{
	std::map<string, int> totals = {"math": 2, "io": 1};

	std::print("math={}, io={}", totals["math"], totals["io"]);
	return 0;
}
```

Usare in modo coerente la grafia raggruppata `std`. I moduli della libreria standard esportano simboli di implementazione riservati e il livello namespace mappa i nomi pubblici su tali simboli senza dispatch a runtime.

## Passaggio 5: mantenere esplicite protezione dei valori e conversioni

L'esempio corrente combina anche binding `const` con le funzioni integrate di conversione globali. `std::` non precede ogni funzione integrata: mantenere non qualificati `cast<T>`, `try_cast<T>` e `const_cast<T>`.

```VeroScript
const int published_score = selected.get();
double exact_score = cast<double>(scores[1]);
std::optional<int> narrowed = try_cast<int>(exact_score);

const std::array<int> explicitly_unlocked = {13};
// Use this deliberate const escape only when the underlying storage is known writable.
const_cast<std::array<int>>(explicitly_unlocked).push(published_score);
```

`cast<T>` richiede la conversione, mentre `try_cast<T>` restituisce un `optional<T>` che il chiamante può ispezionare. `const_cast<T>` non converte un valore né esegue un controllo di tipo a runtime; rimuove soltanto l'accesso `const` a tempo di compilazione e richiede quindi un uso intenzionale e controllato. Le regole complete si trovano in [Conversioni di tipo](../../../../../VeroScript/Resources/Docs/User/it-IT/language-reference/type-conversions.md).

## Nomi qualificati dalla radice

Un `::` iniziale avvia la ricerca nell'ambito globale/radice, bypassando il namespace corrente, gli alias locali e il fallback `using namespace`:

```VeroScript
int GlobalValue = 3;

namespace Feature
{
	int GlobalValue = 9;

	int read_root_value()
	{
		return ::GlobalValue;
	}
}
```

Usare `::Name` quando il riferimento alla dichiarazione radice è intenzionale.


## Esercizi

1. Non sostituire l'esempio con `std::unordered_map`; consultare la tabella completa degli alias e spiegare quale contenitore supportato è invece appropriato.
2. Aggiungere un `std::set<int>` e usarlo per rimuovere i punteggi duplicati.
3. Importare `string.vs` e chiamare `std::strings::contains` o `std::strings::starts_with`.

Vedere la tabella completa del [namespace standard `std`](../../../../../VeroScript/Resources/Docs/User/it-IT/language-basics/standard-namespace.md). L'esempio eseguibile è [`examples/standard_namespace.vs`](../../../../../VeroScript/Resources/Scripts/examples/standard_namespace.vs).

<!-- docs-navigation -->

---

[Tutorial](../index.md)

Lingua: [en-US](../../en-US/advanced/14-standard-namespace.md) · [de-DE](../../de-DE/advanced/14-standard-namespace.md) · [es-ES](../../es-ES/advanced/14-standard-namespace.md) · [fr-FR](../../fr-FR/advanced/14-standard-namespace.md) · [it-IT](14-standard-namespace.md) · [ja-JP](../../ja-JP/advanced/14-standard-namespace.md) · [ko-KR](../../ko-KR/advanced/14-standard-namespace.md) · [pt-BR](../../pt-BR/advanced/14-standard-namespace.md) · [ru-RU](../../ru-RU/advanced/14-standard-namespace.md) · [zh-CN](../../zh-CN/advanced/14-standard-namespace.md) · [zh-TW](../../zh-TW/advanced/14-standard-namespace.md)
