# Mathematikmodul

Moduldatei: `math.vs`

Importieren mit:

```VeroScript
import "math.vs";
```

## Funktionen

| Funktion | Beschreibung |
| --- | --- |
| `std::sqrt(double x)` | Gibt die Quadratwurzel zurück. |
| `std::sin(double x)` | Gibt den Sinus zurück. Das Argument wird im Bogenmaß angegeben. |
| `std::cos(double x)` | Gibt den Kosinus zurück. Das Argument wird im Bogenmaß angegeben. |
| `std::tan(double x)` | Gibt den Tangens zurück. Das Argument wird im Bogenmaß angegeben. |
| `std::floor(double x)` | Rundet in Richtung negativ unendlich. |
| `std::ceil(double x)` | Rundet in Richtung positiv unendlich. |
| `std::round(double x)` | Rundet auf die nächste ganze Zahl; Werte genau in der Mitte werden von Null weg gerundet. |
| `std::trunc(double x)` | Entfernt den Nachkommateil durch Rundung Richtung Null. |
| `std::pow(double base, double exponent)` | Potenziert `base` mit `exponent`. |
| `std::exp(double x)` | Gibt die natürliche Exponentialfunktion von `x` zurück. |
| `std::log(double x)` | Gibt den natürlichen Logarithmus von `x` zurück. |
| `std::log2(double x)` | Gibt den binären Logarithmus (Basis 2) von `x` zurück. |
| `std::asin(double x)` / `std::acos(double x)` | Gibt den Arkussinus oder Arkuskosinus im Bogenmaß zurück. |
| `std::atan2(double y, double x)` | Gibt den Winkel von `(x, y)` im Bogenmaß zurück. |
| `std::isfinite(double x)` / `std::isnan(double x)` | Prüft, ob ein Wert endlich oder `NaN` ist. |
| `std::pi()` / `std::e()` | Gibt die mathematischen Konstanten π bzw. e zurück. |
| `std::clamp<T>(T x, T lo, T hi)` | Begrenzt einen Wert des numerischen Typs `T` auf `[lo, hi]`. |
| `std::clamp_int(int x, int lo, int hi)` | Begrenzt eine Ganzzahl auf `[lo, hi]`. |

`std::clamp<T>` unterstützt primitive numerische Typen außer `bool`; übereinstimmende Argumenttypen können `T` automatisch herleiten. Vertauschte oder `NaN`-Grenzen werden abgelehnt. Eine `NaN`-Eingabe bleibt erhalten. `std::clamp_int` ruft dieselbe Operation für `int` auf. Die vollständigen Konvertierungsregeln finden Sie in der [Grundlagenreferenz](foundation.md).

Absolutwert, Minimum und Maximum sind von der Laufzeit bereitgestellte globale integrierte Funktionen und keine Exporte aus `math.vs`.


- [Grundlagen der Standardbibliothek](foundation.md)

<a id="floating-results"></a>

Gleitkomma-Definitionsbereichsfehler oder Überläufe können `NaN` oder Unendlichkeiten erzeugen; prüfen Sie mit `std::isnan` / `std::isfinite`, wenn ein endliches Ergebnis erforderlich ist. Die Textdarstellung und Vorzeichenangabe von `NaN` hängen von der Zielplattform ab; verwenden Sie diesen Text nicht als portable Identität.

<!-- docs-navigation -->

---

[Benutzerdokumentation](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../../en-US/standard-library/math.md) · [de-DE](math.md) · [es-ES](../../es-ES/standard-library/math.md) · [fr-FR](../../fr-FR/standard-library/math.md) · [it-IT](../../it-IT/standard-library/math.md) · [ja-JP](../../ja-JP/standard-library/math.md) · [ko-KR](../../ko-KR/standard-library/math.md) · [pt-BR](../../pt-BR/standard-library/math.md) · [ru-RU](../../ru-RU/standard-library/math.md) · [zh-CN](../../zh-CN/standard-library/math.md) · [zh-TW](../../zh-TW/standard-library/math.md)
