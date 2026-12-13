# Aggregazione numerica

File del modulo: `numeric.vs`

```VeroScript
import "numeric.vs";

array<int> values = {2, 3, 5};
int with_initial = std::numeric::accumulate(values, 10);
int total = std::numeric::sum(values);
double mean = std::numeric::average(values);
```

`accumulate` accetta un valore iniziale esplicito e supporta quindi anche gli array vuoti. `sum` e `average` richiedono un array non vuoto e segnalano un fallimento di asserzione per un input vuoto. `average` converte ciascun elemento in `double`; usare queste funzioni con tipi di elementi numerici.
`average` utilizza una media progressiva per evitare l'overflow da somme intermedie di valori finiti; si applica comunque l'arrotondamento in virgola mobile.


- [Fondamenti della libreria standard](foundation.md)


## Interi esatti e numeri razionali

Importare `bigint.vs` per gli helper sugli interi, `rational.vs` per entrambi i tipi oppure `core.vs`. Il catalogo nativo Core fornisce i tipi valore. I valori sono immutabili e vengono copiati per valore, anche in contenitori, campi, argomenti di funzione e `std::attribute<T>`.

La divisione intera tronca verso zero; il resto ha il segno del dividendo. Lo scorrimento a destra è aritmetico; le operazioni bit a bit utilizzano il complemento a due infinito. Un numero razionale è sempre ridotto con denominatore positivo; la sua rappresentazione testuale canonica è `numerator/denominator` per le frazioni, oppure solo il numeratore per gli interi (lo zero è `0`). Non viene aggiunta alcuna conversione implicita da virgola mobile, `bool`, `enum` o interi ordinari.

Usare costruttori esatti da intero/stringa, `parse`, `try_parse` e metodi di conversione espliciti. Le sorgenti intere conservano tutti i 64 bit. `from_double_exact` utilizza il valore binario memorizzato, quindi `0.1` non equivale a `1/10`. `to_double`/`to_float` arrotondano direttamente al formato di destinazione con arrotondamento al pari (ties to even); le varianti `_exact` rifiutano qualsiasi perdita di precisione. I valori frazionari non possono essere convertiti in interi senza un arrotondamento esplicito. Un parsing o una conversione `try_` fallita preserva la variabile di output; i limiti delle risorse, l'annullamento e gli errori di allocazione continuano comunque a propagarsi.

`std::numeric::gcd`, `lcm`, `divmod` e `pow` forniscono operazioni esatte. Le potenze intere richiedono esponenti non negativi; le potenze razionali consentono esponenti negativi. Conteggi e basi richiedono argomenti interi controllati prima del restringimento. `sum`/`accumulate` rimangono esatti; `average` converte in `double` ed è approssimato. La formattazione utilizza il testo numerico canonico e rispetta i limiti numerici.

`round_with_mode` e `to_decimal_with_mode` accettano `std::numeric::rounding_mode::{toward_zero, floor, ceil, away_from_zero, half_even, half_away_from_zero}`. `round` e `to_decimal` usano `half_even` come impostazione predefinita. L'output decimale contiene esattamente il numero richiesto di cifre frazionarie. Sono richieste le operazioni native del runtime; l'esportazione AOT autonoma attualmente rifiuta queste operazioni.

```VeroScript
import "rational.vs";

std::bigint n = std::bigint("18446744073709551616");
auto qr = std::numeric::divmod(n, std::bigint(3));
assert(qr.first * std::bigint(3) + qr.second == n);
std::rational r = std::rational(1, 3) + std::rational(1, 6);
assert(r.to_string() == "1/2");
assert(r.to_decimal(4) == "0.5000");
```

Vedere l'esempio eseguibile completo in [numerics.vs](../../../../Scripts/examples/numerics.vs).

<!-- docs-navigation -->

---

[Documentazione utente](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../../en-US/standard-library/numeric.md) · [de-DE](../../de-DE/standard-library/numeric.md) · [es-ES](../../es-ES/standard-library/numeric.md) · [fr-FR](../../fr-FR/standard-library/numeric.md) · [it-IT](numeric.md) · [ja-JP](../../ja-JP/standard-library/numeric.md) · [ko-KR](../../ko-KR/standard-library/numeric.md) · [pt-BR](../../pt-BR/standard-library/numeric.md) · [ru-RU](../../ru-RU/standard-library/numeric.md) · [zh-CN](../../zh-CN/standard-library/numeric.md) · [zh-TW](../../zh-TW/standard-library/numeric.md)
