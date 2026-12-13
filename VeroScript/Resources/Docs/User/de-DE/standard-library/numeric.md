# Numerische Aggregation

Moduldatei: `numeric.vs`

```VeroScript
import "numeric.vs";

array<int> values = {2, 3, 5};
int with_initial = std::numeric::accumulate(values, 10);
int total = std::numeric::sum(values);
double mean = std::numeric::average(values);
```

`accumulate` akzeptiert einen expliziten Anfangswert und unterstützt daher auch leere Arrays. `sum` und `average` erfordern ein nicht-leeres Array und melden bei leerer Eingabe einen Assertion-Fehler. `average` konvertiert jedes Element nach `double`; verwenden Sie diese Funktionen mit numerischen Elementtypen.
`average` nutzt einen laufenden Mittelwert, um Überläufe durch Zwischensummen endlicher Werte zu vermeiden; Gleitkommarundung gilt weiterhin.


- [Grundlagen der Standardbibliothek](foundation.md)


## Exakte Ganzzahlen und rationale Zahlen

Importieren Sie `bigint.vs` für Ganzzahl-Helfer, `rational.vs` für beide Typen oder `core.vs`. Der native Core-Katalog stellt die Werttypen bereit. Werte sind unveränderlich und werden als Wert kopiert, einschließlich in Containern, Feldern, Funktionsargumenten und `std::attribute<T>`.

Die Ganzzahldivision schneidet Richtung Null ab; der Rest trägt das Vorzeichen des Dividenden. Der Rechtsshift ist arithmetisch; bitweise Operationen verwenden unendliches Zweierkomplement. Eine rationale Zahl ist stets gekürzt mit positivem Nenner; ihre kanonische Textform lautet `numerator/denominator` für Brüche oder nur der Zähler für ganze Zahlen (Null ist `0`). Es werden keine impliziten Konvertierungen aus Gleitkomma, `bool`, `enum` oder gewöhnlichen Ganzzahlen hinzugefügt.

Verwenden Sie exakte Ganzzahl-/Zeichenketten-Konstruktoren, `parse`, `try_parse` und explizite Konvertierungsmethoden. Ganzzahlquellen behalten alle 64 Bit bei. `from_double_exact` nutzt den gespeicherten Binärwert, sodass `0.1` nicht `1/10` entspricht. `to_double`/`to_float` runden direkt in das Zielformat mit Rundung zur nächsten geraden Zahl (Ties to Even); `_exact`-Varianten lehnen Genauigkeitsverlust ab. Gebrochene Werte können ohne explizites Runden nicht in Ganzzahlen konvertiert werden. Fehlgeschlagene `try_`-Parsing- oder Konvertierungsvorgänge lassen den Ausgabeparameter unverändert; Ressourcenlimits, Abbrüche und Allokationsfehler werden weiterhin weitergereicht.

`std::numeric::gcd`, `lcm`, `divmod` und `pow` bieten exakte Operationen. Ganzzahlpotenzen erfordern nicht-negative Exponenten; rationale Potenzen erlauben negative Exponenten. Anzahlen und Basen erfordern Ganzzahlargumente, die vor dem Verengen geprüft werden. `sum`/`accumulate` bleiben exakt; `average` konvertiert nach `double` und ist näherungsweise. Die Formatierung nutzt kanonischen numerischen Text und beachtet numerische Limits.

`round_with_mode` und `to_decimal_with_mode` akzeptieren `std::numeric::rounding_mode::{toward_zero, floor, ceil, away_from_zero, half_even, half_away_from_zero}`. `round` und `to_decimal` verwenden standardmäßig `half_even`. Die Dezimalausgabe hat exakt die angeforderte Anzahl an Nachkommastellen. Native Laufzeitoperationen sind erforderlich; der eigenständige AOT-Export lehnt diese Operationen derzeit ab.

```VeroScript
import "rational.vs";

std::bigint n = std::bigint("18446744073709551616");
auto qr = std::numeric::divmod(n, std::bigint(3));
assert(qr.first * std::bigint(3) + qr.second == n);
std::rational r = std::rational(1, 3) + std::rational(1, 6);
assert(r.to_string() == "1/2");
assert(r.to_decimal(4) == "0.5000");
```

Das vollständige ausführbare Beispiel finden Sie in [numerics.vs](../../../../Scripts/examples/numerics.vs).

<!-- docs-navigation -->

---

[Benutzerdokumentation](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../../en-US/standard-library/numeric.md) · [de-DE](numeric.md) · [es-ES](../../es-ES/standard-library/numeric.md) · [fr-FR](../../fr-FR/standard-library/numeric.md) · [it-IT](../../it-IT/standard-library/numeric.md) · [ja-JP](../../ja-JP/standard-library/numeric.md) · [ko-KR](../../ko-KR/standard-library/numeric.md) · [pt-BR](../../pt-BR/standard-library/numeric.md) · [ru-RU](../../ru-RU/standard-library/numeric.md) · [zh-CN](../../zh-CN/standard-library/numeric.md) · [zh-TW](../../zh-TW/standard-library/numeric.md)
