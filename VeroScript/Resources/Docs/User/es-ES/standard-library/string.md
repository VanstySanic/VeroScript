# Módulo de cadenas

Archivo de módulo: `string.vs`

Impórtelo con:

```VeroScript
import "string.vs";
```

## Consultas y corte

| Función | Descripción |
| --- | --- |
| `std::strings::substring(string s, int64 start, int64 count)` | Devuelve hasta `count` bytes UTF-8 comenzando en el desplazamiento de bytes `start`. |
| `std::strings::find(string haystack, string needle)` | Devuelve el primer desplazamiento de bytes UTF-8 coincidente como `int64`, o `-1` si no se encuentra. |
| `std::strings::char_code(string s, int64 index)` | Devuelve el byte en `index` como `int` (`0`–`255`). |
| `std::strings::contains(string s, string sub)` | Comprueba si una subcadena está presente. |
| `std::strings::starts_with(string s, string prefix)` | Comprueba si una cadena comienza con un prefijo. |
| `std::strings::ends_with(string s, string suffix)` | Comprueba si una cadena termina con un sufijo. |

Los índices de cadena son desplazamientos de bytes UTF-8 basados en cero, no índices de puntos de código
Unicode. Un índice fuera de rango produce un error en tiempo de ejecución. `std::strings::find`, `std::strings::last_find`,
`std::strings::substring` y `std::strings::char_code` utilizan el mismo contrato de desplazamiento de bytes.

## División, unión y transformación

| Función | Descripción |
| --- | --- |
| `std::strings::split(string s, string separator)` | Divide una cadena en un `array<string>`. |
| `std::strings::join(array<string> parts, string separator)` | Une un arreglo de cadenas utilizando un separador. |
| `std::strings::trim_left(string s)` | Elimina espacios en blanco ASCII de la izquierda (tabulador, LF, tabulador vertical, salto de página, CR, espacio). |
| `std::strings::trim_right(string s)` | Elimina espacios en blanco de la derecha. |
| `std::strings::trim(string s)` | Elimina espacios en blanco de ambos lados. |
| `std::strings::to_lower(string s)` | Convierte el texto a minúsculas. |
| `std::strings::to_upper(string s)` | Convierte el texto a mayúsculas. |
| `std::strings::replace(string s, string from, string to)` | Reemplaza subcadenas coincidentes; devuelve la cadena original cuando `from` está vacía. |
| `std::strings::last_find(string haystack, string needle)` | Devuelve el desplazamiento de bytes de la última aparición, o `-1` si no existe. Una aguja vacía devuelve `len(haystack)`. |
| `std::strings::repeat(string value, int64 count)` | Repite una cadena `count` veces. Un recuento negativo es un error en tiempo de ejecución. |
| `std::strings::remove_prefix(string value, string prefix)` | Elimina `prefix` cuando está presente; de lo contrario devuelve la cadena original. |
| `std::strings::remove_suffix(string value, string suffix)` | Elimina `suffix` cuando está presente; de lo contrario devuelve la cadena original. |

`std::strings::to_lower` y `std::strings::to_upper` modifican únicamente las letras ASCII y preservan todos los demás bytes UTF-8; no realizan plegado de mayúsculas y minúsculas de Unicode.

## Formateo

Este módulo proporciona dos funciones de formateo: `format` utiliza campos entre llaves y `formatf` utiliza conversiones al estilo printf. Las dos gramáticas son independientes y no deben mezclarse.

Las firmas públicas son:

```text
string format(string fmt, array<string> args);
string formatf(string fmt, array<string> args);
```

El código de script puede pasar directamente `string`, booleanos, valores de punto flotante y enteros con signo o sin signo; el compilador convierte esos escalares a cadenas y los recopila en `array<string>`. También puede pasarse directamente un `array<string>` existente como segundo argumento.

```VeroScript
import "string.vs";

string text = format("value={}, name={}", 42, "VeroScript");
string hex = format("{:8X}", 255);
string legacy = formatf("value=%d", 42);
```

### Campos de `format`

| Forma | Significado |
| --- | --- |
| `{}` | Utiliza el siguiente argumento automático. |
| `{N}` | Utiliza un índice explícito basado en cero. |
| `{:spec}` / `{N:spec}` | Utiliza una especificación con la forma `[alignment][width][.precision][type]`. |
| `{{` / `}}` | Emite llaves literales. |

La alineación es `<`, `>` o `^`, con alineación a la derecha por defecto. El ancho y la precisión están limitados a valores de `0` a `1024` y utilizan relleno de espacios. Los únicos códigos de tipo son `x` y `X` para hexadecimal en minúsculas y mayúsculas. La precisión analiza un valor numérico finito y emite dígitos de punto fijo. No mezcle índices automáticos y explícitos; los argumentos faltantes, las llaves sin emparejar y las especificaciones no válidas producen errores en tiempo de ejecución.

<a id="integer-formatting"></a>

`format` `x`/`X` ahora gestiona enteros decimales completos de 64 bits: valores positivos hasta `UINT64_MAX` y valores negativos hasta `INT64_MIN`, con complemento a dos de 64 bits para negativos. Así, `-1` se convierte en 16 caracteres `f`. Las conversiones enteras de `printf` también utilizan análisis directo de 64 bits. El ancho y la precisión siguen acotados a 1024.

### Conversiones de `formatf`

La forma de conversión es `%[flags][width][.precision][length]conversion`. Las marcas admitidas son `-`, `+`, espacio, `#` y `0`; el ancho y la precisión están limitados a valores de `0` a `1024`, y `*` dinámico no es compatible. Los modificadores de longitud `h`, `hh`, `l`, `ll`, `j`, `z` y `t` se aceptan por compatibilidad de código fuente, pero no cambian el ancho de valor ni la ABI de VeroScript.

Las conversiones admitidas son:

| Conversión | Significado |
| --- | --- |
| `%d`, `%i` | Entero con signo. |
| `%u`, `%o`, `%x`, `%X` | Entero no negativo decimal, octal o hexadecimal en minúsculas/mayúsculas. |
| `%f`, `%F`, `%e`, `%E`, `%g`, `%G` | Punto flotante; la precisión predeterminada es `6`. |
| `%c` | Un entero de `0` a `255` o una cadena de un byte; la precisión no es válida. |
| `%s` | Cadena; la precisión limita los bytes emitidos. |
| `%%` | `%` literal sin consumir ningún argumento. |

`printf` utiliza la misma gramática de conversión que `formatf` y escribe directamente en la salida estándar. La forma multiargumento de `print` utiliza la gramática de llaves de `format`. Los argumentos adicionales no consumidos por una conversión se ignoran. Para conocer las reglas completas y los límites de error, consulte [Comportamiento de cadenas en el lenguaje](../language-basics/strings.md#formatting).
`std::strings::trim_left`, `std::strings::trim_right` y `std::strings::trim` eliminan los bytes ASCII `0x09` a `0x0D` y espacio (`0x20`) en los extremos correspondientes; los bytes interiores y no ASCII se preservan.

`len(s)`, `std::strings::find` y `std::strings::last_find` devuelven `int64`; una coincidencia ausente es `-1`. `std::strings::substring` utiliza un desplazamiento de bytes y un recuento `int64`: `start` puede ser igual a `len(s)`, `count` debe ser no negativo y un recuento superior a los bytes restantes se trunca al sufijo disponible. `std::strings::char_code` toma un índice de bytes `int64` y devuelve el valor del byte como `int` (`0`–`255`). `std::strings::repeat` toma un recuento `int64` y rechaza longitudes fuera del rango de `int64`; los límites de asignación siguen aplicándose.

- [Fundamentos de la biblioteca estándar](foundation.md)

<!-- docs-navigation -->

---

[Documentación de usuario](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../../en-US/standard-library/string.md) · [de-DE](../../de-DE/standard-library/string.md) · [es-ES](string.md) · [fr-FR](../../fr-FR/standard-library/string.md) · [it-IT](../../it-IT/standard-library/string.md) · [ja-JP](../../ja-JP/standard-library/string.md) · [ko-KR](../../ko-KR/standard-library/string.md) · [pt-BR](../../pt-BR/standard-library/string.md) · [ru-RU](../../ru-RU/standard-library/string.md) · [zh-CN](../../zh-CN/standard-library/string.md) · [zh-TW](../../zh-TW/standard-library/string.md)
