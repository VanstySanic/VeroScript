# Algorithmen

Moduldatei: `algorithm.vs`

Importieren Sie das Modul und verwenden Sie die mit Namespace qualifizierte API:

```VeroScript
import "algorithm.vs";

array<int> values = {9, 2, 7, 2, 5};
std::algorithm::sort(values);
bool found = std::algorithm::binary_search(values, 7);
```

Das Modul bietet generische In-place-Operationen und kopiert Array-Elemente nur, wenn eine API explizit ein neues Array zurückgibt. Ordnungsoperationen erfordern Elementtypen, die `<` unterstützen; Gleichheitsoperationen erfordern `==`. `lower_bound` und `binary_search` setzen ein bereits sortiertes Array voraus. `find_index`, `min_index` und `max_index` geben `-1` zurück, wenn kein Ergebnis existiert.
Ordnungsoperationen erfordern eine strikte schwache Ordnung; Gleitkomma-`NaN` ist keine gültige Eingabe für geordnete Operationen. `binary_search` vergleicht Werte anhand von Äquivalenz unter `<`, sodass geordnete Operationen kein `==` benötigen.

## API

| Funktion | Verhalten |
| --- | --- |
| `std::algorithm::sort<T>(array<T> values)` | Sortiert das Array aufsteigend an Ort und Stelle. |
| `std::algorithm::reverse<T>(array<T> values)` | Kehrt die Reihenfolge des Arrays an Ort und Stelle um. |
| `std::algorithm::find_index<T>(array<T> values, T value)` | Gibt den ersten passenden Index oder `-1` zurück. |
| `std::algorithm::count<T>(array<T> values, T value)` | Zählt übereinstimmende Elemente. |
| `std::algorithm::lower_bound<T>(array<T> values, T value)` | Gibt die erste Position zurück, deren Wert nicht kleiner als `value` ist; die Eingabe muss sortiert sein. |
| `std::algorithm::binary_search<T>(array<T> values, T value)` | Prüft, ob ein sortiertes Array `value` enthält. |
| `std::algorithm::fill<T>(array<T> values, T value)` | Weist jedem Element an Ort und Stelle `value` zu. |
| `std::algorithm::copy<T>(array<T> values)` | Gibt ein neues Array mit denselben Elementen zurück. |
| `std::algorithm::contains<T>(array<T> values, T value)` | Prüft, ob ein Element gleich `value` ist. |
| `std::algorithm::equal<T>(array<T> left, array<T> right)` | Prüft auf gleiche Länge und paarweise Gleichheit. |
| `std::algorithm::is_sorted<T>(array<T> values)` | Prüft auf aufsteigende Sortierung. Leere Arrays gelten als sortiert. |
| `std::algorithm::min_index<T>(array<T> values)` | Gibt den Index des ersten Minimums zurück, oder `-1` bei einem leeren Array. |
| `std::algorithm::max_index<T>(array<T> values)` | Gibt den Index des ersten Maximums zurück, oder `-1` bei einem leeren Array. |
| `std::algorithm::rotate<T>(array<T> values, int64 middle)` | Rotiert an Ort und Stelle, sodass das Element bei `middle` an den Anfang rückt; `middle` darf `0` oder `len(values)` sein. |
| `std::algorithm::shuffle<T>(array<T> values, array<unsigned int> engine)` | Wendet eine In-place-Fisher–Yates-Mischung mit dem vom Aufrufer verwalteten Zufallszustand an. |

Arrays sind gemeinsam genutzte Containerwerte, daher aktualisieren In-place-Operationen das Array des Aufrufers, ohne dessen Elemente zu kopieren.

`find_index`, `count`, `lower_bound`, `min_index` und `max_index` geben `int64` zurück. `lower_bound` kann `len(values)` zurückgeben; der Sentinel-Wert für fehlende Ergebnisse bei `find_index`, `min_index` und `max_index` ist `-1`. Das Argument `middle` von `rotate` ist ebenfalls vom Typ `int64`.


- [Grundlagen der Standardbibliothek](foundation.md)

<!-- docs-navigation -->

---

[Benutzerdokumentation](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../../en-US/standard-library/algorithm.md) · [de-DE](algorithm.md) · [es-ES](../../es-ES/standard-library/algorithm.md) · [fr-FR](../../fr-FR/standard-library/algorithm.md) · [it-IT](../../it-IT/standard-library/algorithm.md) · [ja-JP](../../ja-JP/standard-library/algorithm.md) · [ko-KR](../../ko-KR/standard-library/algorithm.md) · [pt-BR](../../pt-BR/standard-library/algorithm.md) · [ru-RU](../../ru-RU/standard-library/algorithm.md) · [zh-CN](../../zh-CN/standard-library/algorithm.md) · [zh-TW](../../zh-TW/standard-library/algorithm.md)
