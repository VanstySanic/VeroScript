# Type traits a tempo di compilazione — `std::traits`

File del modulo: `traits.vs`

`std::traits` (e la forma qualificata dalla radice `::std::traits`) fornisce 21 query di tipo e trasformazioni di tipo a tempo di compilazione. Importa `traits.vs` direttamente oppure importa `core.vs` per accedere alle stesse dichiarazioni. La visibilità segue le normali regole dei moduli: un'importazione privata di `traits.vs` da parte di una dipendenza non viene riesportata ai chiamanti, e la qualificazione tramite namespace da sola non sostituisce un'importazione.

`std::traits` è completamente indipendente da `std::i18n`: entrambi i namespace possono essere importati e usati insieme senza influenzare lo stato o la risoluzione dei nomi l'uno dell'altro.

```VeroScript
import "traits.vs";

template<typename T>
int category(T x)
{
	if constexpr (std::traits::is_integral<T>())
	{
		return 1;
	}
	else
	{
		return 0;
	}
}

int main()
{
	int n = 3;
	using V = std::traits::remove_reference_t<decltype((n))>;
	assert(std::traits::is_same<V, int>());
	assert(category(n) == 1 && category(2.5) == 0);
	return 0;
}
```

## Query e trasformazioni (21 voci)

Tutte le query booleane sono chiamate a tempo di compilazione senza argomenti (`std::traits::query<...>()`) che restituiscono una costante `bool` senza eseguire costruttori, conversioni o callback. Le trasformazioni di tipo usano il suffisso `*_t<T>`. Non esistono variable template `_v`, classi wrapper `::value` né specializzazioni utente.

| Voce | Semantica |
| --- | --- |
| `is_same<A, B>()` | Confronta i tipi normalizzati dopo l'espansione degli alias, preservando riferimenti, qualificatori `const` a due livelli, identità degli enum e argomenti generici chiusi. |
| `is_reference<T>()` | `true` solo quando `T` stesso è un tipo riferimento. |
| `is_integral<T>()` | `true` per i tipi interi con e senza segno del Core (incluso `char`); esclude `bool`, enum e struct utente. |
| `is_floating_point<T>()` | `true` per `float` e `double`. |
| `is_arithmetic<T>()` | Unione di `is_integral<T>()` e `is_floating_point<T>()`. |
| `is_class<T>()` | `true` per le classi script e i tipi host registrati come classi (inclusi gli handle di classe nudi); esclude le interfacce. |
| `is_struct<T>()` | `true` per le struct script e i tipi host registrati come struct. |
| `is_enum<T>()` | `true` per gli enum script e host. |
| `is_interface<T>()` | `true` per le interfacce script e host. |
| `is_shared<T>()` | `true` per i wrapper standard `std::shared<U>` / `std::handle<U>` (`shared` e `handle` sono lo stesso tipo wrapper). Non corrisponde agli handle di classe nudi, a `weak<U>` né a tipi utente con lo stesso nome. Non esiste alcun alias `is_handle`. |
| `is_weak<T>()` | `true` per i wrapper standard `std::weak<U>`. |
| `is_const<T>()` | Per i tipi non riferimento, corrisponde al `const` dello slot; sempre `false` per i tipi riferimento. |
| `is_slot_const<T>()` | `true` quando lo slot di archiviazione diretto è `const` (attraversa un livello di riferimento; non ispeziona l'interno dei payload dei wrapper). |
| `is_object_const<T>()` | `true` quando un handle di classe o interfaccia punta a un oggetto `const` (attraversa un livello di riferimento; non ispeziona l'interno dei payload dei wrapper; `false` per i tipi che non sono classi o interfacce). |
| `remove_reference_t<T>` | Rimuove un livello di riferimento (`T&` → `T`). |
| `remove_const_t<T>` | Rimuove il `const` esterno dello slot di archiviazione sui tipi non riferimento (`const C const` → `const C`). Lascia invariati i riferimenti e il `const` interno dell'oggetto/payload. |
| `add_const_t<T>` | Aggiunge il `const` esterno dello slot di archiviazione sui tipi non riferimento (`C` → `C const`). Lascia invariati i riferimenti. |
| `remove_cvref_t<T>` | Rimuove un livello di riferimento e poi rimuove il `const` esterno dello slot di archiviazione (`const C const&` → `const C`). |
| `is_convertible<From, To>()` | Verifica la normale conversione implicita dell'argomento da `From` a `To`. `is_convertible<void, void>()` è `true`; `void` su un solo lato è `false`. |
| `is_constructible<T, Args...>()` | Verifica l'inizializzazione diretta tra parentesi tonde `T(args...)` (`Args...` può essere vuoto per testare `T()`). `void` non è costruibile. |
| `is_copy_constructible<T>()` | Verifica la copia per valore da uno slot sorgente `const` dello stesso tipo (copia di handle per le classi; `false` per `void`). |

Le query numeriche, di tipo di dichiarazione e sui wrapper ignorano il `const` di livello superiore, non rimuovono i riferimenti e non estraggono il payload dei wrapper.

## Matrice di qualificazione `const`

Per una classe `C`, gli handle nudi separano il `const` dell'oggetto (a sinistra di `C`) dal `const` dello slot (a destra di `C`):

| Tipo interrogato | `is_const` | `is_slot_const` | `is_object_const` |
| --- | --- | --- | --- |
| `C` | `false` | `false` | `false` |
| `const C` | `false` | `false` | `true` |
| `C const` | `true` | `true` | `false` |
| `const C const` | `true` | `true` | `true` |
| `C&` | `false` | `false` | `false` |
| `const C&` | `false` | `false` | `true` |
| `C const&` | `false` | `true` | `false` |
| `const C const&` | `false` | `true` | `true` |

Per i tipi wrapper come `const shared<C>`, il `const` esterno rende `const` solo lo slot del wrapper; `shared<const C>` richiede di interrogare direttamente il tipo del payload per osservare il `const` dell'oggetto interno. Per i tipi valore ordinari (scalari e struct), il prefisso `const T` e il suffisso `T const` sono equivalenti.

## Operandi riferimento con restrizioni e regole d'uso

- **Operandi riferimento**: solo dopo che la risoluzione dei nomi conferma una voce di `std::traits` la sua posizione di argomento di tipo può accettare tipi riferimento come `int&` o `decltype((x))`. I template generici, i contenitori (`array<T>`), i campi e gli alias ordinari restano soggetti alle normali restrizioni sui riferimenti.
- **Trait annidati**: un risultato di trasformazione che preserva i riferimenti (come `remove_const_t<const int&>`) può essere passato direttamente a una query `std::traits` esterna (ad esempio `std::traits::is_reference<std::traits::remove_const_t<const int&>>()` è `true`), ma non può essere usato dove i riferimenti sono vietati (come `array<std::traits::remove_const_t<const int&>>`).
- **Valutazione a tempo di compilazione**: le query funzionano in `if constexpr`, `concept`, `requires`, costanti `constexpr`, lambda template esplicite e fold expression. Interrogare `double` o `int&` ispeziona solo il tipo e non legge valori a runtime né allenta le regole sui valori `constexpr`.
- **Verifiche di capacità**: `is_convertible`, `is_constructible` e `is_copy_constructible` valutano l'accessibilità come chiamante privo di privilegi; candidati eliminati, privati, ambigui o che non soddisfano i vincoli restituiscono `false` senza eseguire alcun costruttore o conversione. Un costruttore `explicit` a singolo argomento soddisfa `is_constructible` ma restituisce `false` per `is_convertible`.

<!-- docs-navigation -->

---

[Documentazione utente](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/it-IT/index.md) · [en-US](../../en-US/standard-library/traits.md) · [de-DE](../../de-DE/standard-library/traits.md) · [es-ES](../../es-ES/standard-library/traits.md) · [fr-FR](../../fr-FR/standard-library/traits.md) · [it-IT](traits.md) · [ja-JP](../../ja-JP/standard-library/traits.md) · [ko-KR](../../ko-KR/standard-library/traits.md) · [pt-BR](../../pt-BR/standard-library/traits.md) · [ru-RU](../../ru-RU/standard-library/traits.md) · [zh-CN](../../zh-CN/standard-library/traits.md) · [zh-TW](../../zh-TW/standard-library/traits.md)
