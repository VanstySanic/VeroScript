# Agregación numérica

Archivo de módulo: `numeric.vs`

```VeroScript
import "numeric.vs";

array<int> values = {2, 3, 5};
int with_initial = std::numeric::accumulate(values, 10);
int total = std::numeric::sum(values);
double mean = std::numeric::average(values);
```

`accumulate` acepta un valor inicial explícito y por tanto también admite arreglos vacíos. `sum` y `average` requieren un arreglo no vacío e informan un fallo de aserción para una entrada vacía. `average` convierte cada elemento a `double`; utilice estas funciones con tipos de elementos numéricos.
`average` utiliza una media progresiva para evitar desbordamientos por sumas intermedias de valores finitos; el redondeo de punto flotante sigue aplicándose.


- [Fundamentos de la biblioteca estándar](foundation.md)


## Enteros exactos y números racionales

Importe `bigint.vs` para los auxiliares enteros, `rational.vs` para ambos tipos o `core.vs`. El catálogo nativo de Core suministra los tipos por valor. Los valores son inmutables y se copian por valor, incluso en contenedores, campos, argumentos de función y `std::attribute<T>`.

La división entera trunca hacia cero; el resto tiene el signo del dividendo. El desplazamiento a la derecha es aritmético; las operaciones bit a bit utilizan complemento a dos infinito. Un racional siempre se reduce con un denominador positivo; su texto canónico es `numerator/denominator` para fracciones, o solo el numerador para enteros (el cero es `0`). No se añade ninguna conversión implícita desde punto flotante, `bool`, enumeraciones ni enteros ordinarios.

Utilice constructores exactos de entero/cadena, `parse`, `try_parse` y métodos de conversión explícitos. Las fuentes enteras conservan los 64 bits completos. `from_double_exact` utiliza el valor binario almacenado, por lo que `0.1` no es `1/10`. `to_double`/`to_float` redondean directamente al formato de destino con empate al par; las variantes `_exact` rechazan la pérdida de precisión. Los valores fraccionarios no pueden convertirse a enteros sin redondeo explícito. Un análisis o conversión `try_` fallido preserva la salida; los límites de recursos, la cancelación y los fallos de asignación siguen propagándose.

`std::numeric::gcd`, `lcm`, `divmod` y `pow` proporcionan operaciones exactas. Las potencias enteras requieren exponentes no negativos; las potencias racionales permiten exponentes negativos. Los recuentos y las bases requieren argumentos enteros comprobados antes de acotarlos. `sum`/`accumulate` siguen siendo exactos; `average` convierte a `double` y es aproximado. El formateo utiliza texto numérico canónico y respeta los límites numéricos.

`round_with_mode` y `to_decimal_with_mode` aceptan `std::numeric::rounding_mode::{toward_zero, floor, ceil, away_from_zero, half_even, half_away_from_zero}`. `round` y `to_decimal` usan `half_even` por defecto. La salida decimal tiene exactamente el número solicitado de dígitos fraccionarios. Se requieren operaciones nativas en tiempo de ejecución; la exportación AOT independiente rechaza actualmente estas operaciones.

```VeroScript
import "rational.vs";

std::bigint n = std::bigint("18446744073709551616");
auto qr = std::numeric::divmod(n, std::bigint(3));
assert(qr.first * std::bigint(3) + qr.second == n);
std::rational r = std::rational(1, 3) + std::rational(1, 6);
assert(r.to_string() == "1/2");
assert(r.to_decimal(4) == "0.5000");
```

Consulte el ejemplo ejecutable completo en [numerics.vs](../../../../Scripts/examples/numerics.vs).

<!-- docs-navigation -->

---

[Documentación de usuario](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../../en-US/standard-library/numeric.md) · [de-DE](../../de-DE/standard-library/numeric.md) · [es-ES](numeric.md) · [fr-FR](../../fr-FR/standard-library/numeric.md) · [it-IT](../../it-IT/standard-library/numeric.md) · [ja-JP](../../ja-JP/standard-library/numeric.md) · [ko-KR](../../ko-KR/standard-library/numeric.md) · [pt-BR](../../pt-BR/standard-library/numeric.md) · [ru-RU](../../ru-RU/standard-library/numeric.md) · [zh-CN](../../zh-CN/standard-library/numeric.md) · [zh-TW](../../zh-TW/standard-library/numeric.md)
