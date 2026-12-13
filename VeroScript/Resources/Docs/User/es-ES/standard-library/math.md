# Módulo matemático

Archivo de módulo: `math.vs`

Impórtelo con:

```VeroScript
import "math.vs";
```

## Funciones

| Función | Descripción |
| --- | --- |
| `std::sqrt(double x)` | Devuelve la raíz cuadrada. |
| `std::sin(double x)` | Devuelve el seno. El argumento está en radianes. |
| `std::cos(double x)` | Devuelve el coseno. El argumento está en radianes. |
| `std::tan(double x)` | Devuelve la tangente. El argumento está en radianes. |
| `std::floor(double x)` | Redondea hacia menos infinito. |
| `std::ceil(double x)` | Redondea hacia más infinito. |
| `std::round(double x)` | Redondea al entero más cercano; los casos intermedios se redondean alejándose de cero. |
| `std::trunc(double x)` | Elimina la parte fraccionaria redondeando hacia cero. |
| `std::pow(double base, double exponent)` | Eleva `base` a `exponent`. |
| `std::exp(double x)` | Devuelve la exponencial natural de `x`. |
| `std::log(double x)` | Devuelve el logaritmo natural de `x`. |
| `std::log2(double x)` | Devuelve el logaritmo en base 2 de `x`. |
| `std::asin(double x)` / `std::acos(double x)` | Devuelve el arcoseno o arcocoseno en radianes. |
| `std::atan2(double y, double x)` | Devuelve el ángulo de `(x, y)` en radianes. |
| `std::isfinite(double x)` / `std::isnan(double x)` | Comprueba si un valor es finito o NaN. |
| `std::pi()` / `std::e()` | Devuelve las constantes matemáticas π o e. |
| `std::clamp<T>(T x, T lo, T hi)` | Acota un valor de tipo numérico `T` a `[lo, hi]`. |
| `std::clamp_int(int x, int lo, int hi)` | Acota un entero a `[lo, hi]`. |

`std::clamp<T>` admite tipos numéricos primitivos no booleanos; tipos de argumentos coincidentes pueden inferir `T`. Se rechazan límites invertidos o NaN. Una entrada NaN se preserva. `std::clamp_int` llama a la misma operación para `int`. Las reglas completas de conversión están en [la referencia de fundamentos](foundation.md).

El valor absoluto, el mínimo y el máximo son funciones integradas globales proporcionadas por el tiempo de ejecución en lugar de exportaciones de `math.vs`.


- [Fundamentos de la biblioteca estándar](foundation.md)

<a id="floating-results"></a>

Los errores de dominio o desbordamientos de punto flotante pueden producir NaN o infinitos; compruebe `std::isnan` / `std::isfinite` cuando se requiera un resultado finito. La grafía textual y la presentación del signo de NaN dependen de la plataforma de destino; no utilice ese texto como una identidad portable.

<!-- docs-navigation -->

---

[Documentación de usuario](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../../en-US/standard-library/math.md) · [de-DE](../../de-DE/standard-library/math.md) · [es-ES](math.md) · [fr-FR](../../fr-FR/standard-library/math.md) · [it-IT](../../it-IT/standard-library/math.md) · [ja-JP](../../ja-JP/standard-library/math.md) · [ko-KR](../../ko-KR/standard-library/math.md) · [pt-BR](../../pt-BR/standard-library/math.md) · [ru-RU](../../ru-RU/standard-library/math.md) · [zh-CN](../../zh-CN/standard-library/math.md) · [zh-TW](../../zh-TW/standard-library/math.md)
