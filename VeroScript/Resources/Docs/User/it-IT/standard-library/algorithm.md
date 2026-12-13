# Algoritmi

File del modulo: `algorithm.vs`

Importare il modulo e utilizzare la sua API qualificata con namespace:

```VeroScript
import "algorithm.vs";

array<int> values = {9, 2, 7, 2, 5};
std::algorithm::sort(values);
bool found = std::algorithm::binary_search(values, 7);
```

Il modulo fornisce operazioni generiche sul posto (in-place) e non copia gli elementi dell'array a meno che un'API non restituisca esplicitamente un nuovo array. Le operazioni di ordinamento richiedono tipi di elementi che supportino `<`; le operazioni di uguaglianza richiedono `==`. `lower_bound` e `binary_search` richiedono un array già ordinato. `find_index`, `min_index` e `max_index` restituiscono `-1` quando non esiste alcun risultato.
L'ordinamento richiede un ordinamento debole stretto (strict weak order); il valore NaN in virgola mobile non è un input valido per le operazioni ordinate. `binary_search` confronta i valori equivalenti rispetto a `<`, quindi le operazioni ordinate non richiedono `==`.

## API

| Funzione | Comportamento |
| --- | --- |
| `std::algorithm::sort<T>(array<T> values)` | Ordina l'array sul posto in ordine crescente. |
| `std::algorithm::reverse<T>(array<T> values)` | Inverte l'array sul posto. |
| `std::algorithm::find_index<T>(array<T> values, T value)` | Restituisce il primo indice corrispondente, oppure `-1`. |
| `std::algorithm::count<T>(array<T> values, T value)` | Conta gli elementi corrispondenti. |
| `std::algorithm::lower_bound<T>(array<T> values, T value)` | Restituisce la prima posizione il cui valore non è minore di `value`; l'input deve essere ordinato. |
| `std::algorithm::binary_search<T>(array<T> values, T value)` | Verifica se un array ordinato contiene `value`. |
| `std::algorithm::fill<T>(array<T> values, T value)` | Assegna `value` a ogni elemento sul posto. |
| `std::algorithm::copy<T>(array<T> values)` | Restituisce un nuovo array con gli stessi elementi. |
| `std::algorithm::contains<T>(array<T> values, T value)` | Verifica se almeno un elemento è uguale a `value`. |
| `std::algorithm::equal<T>(array<T> left, array<T> right)` | Verifica la stessa lunghezza e l'uguaglianza elemento per elemento. |
| `std::algorithm::is_sorted<T>(array<T> values)` | Verifica l'ordine crescente. Gli array vuoti sono considerati ordinati. |
| `std::algorithm::min_index<T>(array<T> values)` | Restituisce l'indice del primo minimo, oppure `-1` per un array vuoto. |
| `std::algorithm::max_index<T>(array<T> values)` | Restituisce l'indice del primo massimo, oppure `-1` per un array vuoto. |
| `std::algorithm::rotate<T>(array<T> values, int64 middle)` | Ruota sul posto in modo che l'elemento in `middle` diventi il primo; `middle` può essere `0` o `len(values)`. |
| `std::algorithm::shuffle<T>(array<T> values, array<unsigned int> engine)` | Applica una mescolatura di Fisher–Yates sul posto utilizzando lo stato casuale di proprietà del chiamante. |

Gli array sono valori contenitore condivisi, quindi le operazioni sul posto aggiornano l'array del chiamante senza copiarne gli elementi.

`find_index`, `count`, `lower_bound`, `min_index` e `max_index` restituiscono `int64`. `lower_bound` può restituire `len(values)`; il valore sentinella per risultato mancante di `find_index`, `min_index` e `max_index` è `-1`. Anche l'argomento `middle` di `rotate` è `int64`.


- [Fondamenti della libreria standard](foundation.md)

<!-- docs-navigation -->

---

[Documentazione utente](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../../en-US/standard-library/algorithm.md) · [de-DE](../../de-DE/standard-library/algorithm.md) · [es-ES](../../es-ES/standard-library/algorithm.md) · [fr-FR](../../fr-FR/standard-library/algorithm.md) · [it-IT](algorithm.md) · [ja-JP](../../ja-JP/standard-library/algorithm.md) · [ko-KR](../../ko-KR/standard-library/algorithm.md) · [pt-BR](../../pt-BR/standard-library/algorithm.md) · [ru-RU](../../ru-RU/standard-library/algorithm.md) · [zh-CN](../../zh-CN/standard-library/algorithm.md) · [zh-TW](../../zh-TW/standard-library/algorithm.md)
