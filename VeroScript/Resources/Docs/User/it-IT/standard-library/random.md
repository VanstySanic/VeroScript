# Flussi casuali deterministici

File del modulo: `random.vs`

```VeroScript
import "random.vs";

array<unsigned int> engine = std::random::make_engine(123u);
unsigned int bits = std::random::next_uint(engine);
double unit = std::random::next_double(engine); // [0, 1)
bool coin = std::random::next_bool(engine);
```

Ogni motore rappresenta uno stato indipendente esplicito. Il modulo non dispone di alcun generatore globale di processo, in modo che i test rimangano riproducibili e sessioni separate non si contendano uno stato condiviso. `std::random::seed` reimposta un motore esistente. Un seme pari a zero viene mappato a uno stato fisso diverso da zero perché lo stato interamente nullo dell'algoritmo xorshift32 non può avanzare.

Trattare l'`array<unsigned int>` di un solo elemento restituito come stato opaco e passare lo stesso array alle chiamate successive. Questa rappresentazione preserva il comportamento della libreria standard nei backend VM, C++ AOT, C# AOT e Python AOT.
Non modificare direttamente l'elemento dell'array: `std::random::next_uint` rifiuta uno stato pari a zero, che può essere ripristinato con `std::random::seed`. Questo generatore non è adatto a scopi crittografici.

## API

| Funzione | Comportamento |
| --- | --- |
| `std::random::make_engine(unsigned int seed)` | Crea uno stato casuale indipendente. Un seme pari a zero viene sostituito con lo stato iniziale non nullo documentato. |
| `std::random::seed(array<unsigned int> engine, unsigned int seed)` | Reimposta lo stato fornito, creando l'elemento se l'array è vuoto. |
| `std::random::next_uint(array<unsigned int> engine)` | Fa avanzare lo stato e restituisce un valore senza segno a 32 bit. |
| `std::random::next_bounded_uint(array<unsigned int> engine, unsigned int upper_exclusive)` | Restituisce un valore senza segno privo di distorsione in `[0, upper_exclusive)`; il limite deve essere positivo. |
| `std::random::next_int(array<unsigned int> engine, int minimum, int maximum_exclusive)` | Restituisce un intero privo di distorsione in `[minimum, maximum_exclusive)`; l'intervallo non deve essere vuoto. |
| `std::random::next_double(array<unsigned int> engine)` | Restituisce un valore in `[0, 1)`. |
| `std::random::next_double_range(array<unsigned int> engine, double minimum, double maximum_exclusive)` | Restituisce un valore in `[minimum, maximum_exclusive)`; l'intervallo non deve essere vuoto. |
| `std::random::next_bool(array<unsigned int> engine)` | Restituisce un booleano pseudo-casuale. |

L'operazione intera limitata utilizza il campionamento con scarto (rejection sampling) anziché un resto diretto,
così che i limiti che non sono potenze di due non introducano distorsione da modulo.
Campiona dai `2^32-1` output non nulli che xorshift32 può effettivamente produrre. `std::random::next_double_range` richiede estremi finiti e strettamente crescenti e ricampiona quando l'arrotondamento in virgola mobile raggiunge il limite superiore esclusivo.

<!-- docs-navigation -->

---

[Documentazione utente](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../../en-US/standard-library/random.md) · [de-DE](../../de-DE/standard-library/random.md) · [es-ES](../../es-ES/standard-library/random.md) · [fr-FR](../../fr-FR/standard-library/random.md) · [it-IT](random.md) · [ja-JP](../../ja-JP/standard-library/random.md) · [ko-KR](../../ko-KR/standard-library/random.md) · [pt-BR](../../pt-BR/standard-library/random.md) · [ru-RU](../../ru-RU/standard-library/random.md) · [zh-CN](../../zh-CN/standard-library/random.md) · [zh-TW](../../zh-TW/standard-library/random.md)
