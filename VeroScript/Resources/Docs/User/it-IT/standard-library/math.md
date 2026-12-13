# Modulo matematica

File del modulo: `math.vs`

Importarlo con:

```VeroScript
import "math.vs";
```

## Funzioni

| Funzione | Descrizione |
| --- | --- |
| `std::sqrt(double x)` | Restituisce la radice quadrata. |
| `std::sin(double x)` | Restituisce il seno. L'argomento è espresso in radianti. |
| `std::cos(double x)` | Restituisce il coseno. L'argomento è espresso in radianti. |
| `std::tan(double x)` | Restituisce la tangente. L'argomento è espresso in radianti. |
| `std::floor(double x)` | Arrotonda verso meno infinito. |
| `std::ceil(double x)` | Arrotonda verso più infinito. |
| `std::round(double x)` | Arrotonda all'intero più vicino; i casi esattamente a metà vengono arrotondati lontano da zero. |
| `std::trunc(double x)` | Rimuove la parte frazionaria arrotondando verso zero. |
| `std::pow(double base, double exponent)` | Eleva `base` a `exponent`. |
| `std::exp(double x)` | Restituisce l'esponenziale naturale di `x`. |
| `std::log(double x)` | Restituisce il logaritmo naturale di `x`. |
| `std::log2(double x)` | Restituisce il logaritmo in base 2 di `x`. |
| `std::asin(double x)` / `std::acos(double x)` | Restituisce l'arcoseno o l'arcocoseno in radianti. |
| `std::atan2(double y, double x)` | Restituisce l'angolo di `(x, y)` in radianti. |
| `std::isfinite(double x)` / `std::isnan(double x)` | Verifica se un valore è finito o NaN. |
| `std::pi()` / `std::e()` | Restituisce le costanti matematiche π o e. |
| `std::clamp<T>(T x, T lo, T hi)` | Limita un valore di tipo numerico `T` all'intervallo `[lo, hi]`. |
| `std::clamp_int(int x, int lo, int hi)` | Limita un intero all'intervallo `[lo, hi]`. |

`std::clamp<T>` supporta i tipi numerici primitivi non booleani; argomenti dello stesso tipo permettono di dedurre `T`. I limiti invertiti o NaN vengono rifiutati. Un input NaN viene preservato. `std::clamp_int` esegue la stessa operazione per `int`. Le regole complete di conversione si trovano nel [riferimento dei fondamenti](foundation.md).

Valore assoluto, minimo e massimo sono funzioni integrate globali fornite dal runtime anziché esportazioni di `math.vs`.


- [Fondamenti della libreria standard](foundation.md)

<a id="floating-results"></a>

Gli errori di dominio o l'overflow in virgola mobile possono produrre NaN o infiniti; controllare `std::isnan` / `std::isfinite` quando è richiesto un risultato finito. La rappresentazione testuale e la visualizzazione del segno di NaN dipendono dalla piattaforma di destinazione; non usare tale testo come identità portabile.

<!-- docs-navigation -->

---

[Documentazione utente](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../../en-US/standard-library/math.md) · [de-DE](../../de-DE/standard-library/math.md) · [es-ES](../../es-ES/standard-library/math.md) · [fr-FR](../../fr-FR/standard-library/math.md) · [it-IT](math.md) · [ja-JP](../../ja-JP/standard-library/math.md) · [ko-KR](../../ko-KR/standard-library/math.md) · [pt-BR](../../pt-BR/standard-library/math.md) · [ru-RU](../../ru-RU/standard-library/math.md) · [zh-CN](../../zh-CN/standard-library/math.md) · [zh-TW](../../zh-TW/standard-library/math.md)
