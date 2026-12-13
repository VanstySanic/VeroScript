# Deterministische Zufallsströme

Moduldatei: `random.vs`

```VeroScript
import "random.vs";

array<unsigned int> engine = std::random::make_engine(123u);
unsigned int bits = std::random::next_uint(engine);
double unit = std::random::next_double(engine); // [0, 1)
bool coin = std::random::next_bool(engine);
```

Jede Engine ist ein expliziter, unabhängiger Zustand. Das Modul besitzt keinen prozessglobalen Generator, sodass Tests reproduzierbar bleiben und getrennte Sitzungen nicht um einen gemeinsamen Zustand konkurrieren. `std::random::seed` setzt eine bestehende Engine zurück. Ein Seed von Null wird auf einen festen Zustand ungleich Null abgebildet, da der Nur-Null-Zustand des xorshift32-Algorithmus nicht fortschreiten kann.

Behandeln Sie das zurückgegebene einelementige `array<unsigned int>` als opaken Zustand und übergeben Sie dasselbe Array an nachfolgende Aufrufe. Diese Darstellung erhält das Verhalten der Standardbibliothek über die VM-, C++-AOT-, C#-AOT- und Python-AOT-Backends hinweg konsistent.
Ändern Sie das Array-Element nicht direkt: `std::random::next_uint` lehnt einen Nullzustand ab, der mit `std::random::seed` repariert werden kann. Dieser Generator ist nicht für Kryptografie geeignet.

## API

| Funktion | Verhalten |
| --- | --- |
| `std::random::make_engine(unsigned int seed)` | Erstellt einen unabhängigen Zufallszustand. Ein Seed von Null wird durch den dokumentierten Anfangszustand ungleich Null ersetzt. |
| `std::random::seed(array<unsigned int> engine, unsigned int seed)` | Setzt den übergebenen Zustand zurück und legt sein Element an, falls das Array leer ist. |
| `std::random::next_uint(array<unsigned int> engine)` | Schaltet den Zustand weiter und gibt einen vorzeichenlosen 32-Bit-Wert zurück. |
| `std::random::next_bounded_uint(array<unsigned int> engine, unsigned int upper_exclusive)` | Gibt einen unverzerrten vorzeichenlosen Wert in `[0, upper_exclusive)` zurück; die Obergrenze muss positiv sein. |
| `std::random::next_int(array<unsigned int> engine, int minimum, int maximum_exclusive)` | Gibt eine unverzerrte Ganzzahl in `[minimum, maximum_exclusive)` zurück; der Bereich darf nicht leer sein. |
| `std::random::next_double(array<unsigned int> engine)` | Gibt einen Wert in `[0, 1)` zurück. |
| `std::random::next_double_range(array<unsigned int> engine, double minimum, double maximum_exclusive)` | Gibt einen Wert in `[minimum, maximum_exclusive)` zurück; der Bereich darf nicht leer sein. |
| `std::random::next_bool(array<unsigned int> engine)` | Gibt einen pseudozufälligen Wahrheitswert zurück. |

Die begrenzte Ganzzahloperation verwendet Rejection Sampling statt einer direkten Restberechnung, sodass Grenzen außerhalb von Zweierpotenzen keinen Modulo-Bias einführen.
Sie zieht aus den `2^32-1` Ausgaben ungleich Null, die xorshift32 tatsächlich erzeugen kann. `std::random::next_double_range` erfordert endliche, streng steigende Endpunkte und zieht erneut, wenn die Gleitkommarundung die exklusive Obergrenze erreicht.

<!-- docs-navigation -->

---

[Benutzerdokumentation](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../../en-US/standard-library/random.md) · [de-DE](random.md) · [es-ES](../../es-ES/standard-library/random.md) · [fr-FR](../../fr-FR/standard-library/random.md) · [it-IT](../../it-IT/standard-library/random.md) · [ja-JP](../../ja-JP/standard-library/random.md) · [ko-KR](../../ko-KR/standard-library/random.md) · [pt-BR](../../pt-BR/standard-library/random.md) · [ru-RU](../../ru-RU/standard-library/random.md) · [zh-CN](../../zh-CN/standard-library/random.md) · [zh-TW](../../zh-TW/standard-library/random.md)
