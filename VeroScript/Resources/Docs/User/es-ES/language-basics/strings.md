# Cadenas

VeroScript proporciona dos tipos de texto: `string` y `wstring`. Ambos representan valores de texto, pero son tipos distintos y no pueden mezclarse en asignaciones, comparaciones ni concatenaciones sin una conversión explícita. Esta página describe el comportamiento de las cadenas y las funciones auxiliares comunes de `string.vs`; la sintaxis de literales se cubre en [Literales](literals.md).

## Tipos de texto

Los literales de cadena ordinarios tienen tipo `string`, mientras que los literales de cadena ancha tienen tipo `wstring`:

```VeroScript
string name = "VeroScript";
wstring title = L"Language reference";
```

Tanto `string` como `wstring` admiten `len`, comparación de igualdad y concatenación con valores del mismo tipo de texto. Los operandos de una concatenación deben pertenecer al mismo tipo de texto:

```VeroScript
string message = "Hello, " + name;
wstring heading = L"Vero" + L"Script";
```

Usa `to_wstring` o `to_string` para una conversión explícita entre los dos tipos de texto:

```VeroScript
wstring wide_name = to_wstring(name);
string narrow_name = to_string(wide_name);
```

Usa `to_string` también al convertir valores numéricos o booleanos a texto. Esto mantiene la conversión explícita en lugar de depender de una concatenación implícita de tipos mixtos:

```VeroScript
string summary = "count=" + to_string(3);
```

## Biblioteca estándar de cadenas

Las funciones auxiliares de cadenas las proporciona `string.vs`. Importa el módulo antes de usarlas:

```VeroScript
import "string.vs";
```

Las funciones habituales incluyen:

| Función | Descripción |
| --- | --- |
| `std::strings::substring(s, start, count)` | Extrae un número especificado de caracteres a partir de `start`. |
| `std::strings::find(s, needle)` | Busca una subcadena y devuelve su posición; devuelve un valor negativo si no se encuentra. |
| `std::strings::char_code(s, index)` | Devuelve el código de carácter en un índice. |
| `std::strings::contains(s, sub)` | Comprueba si una subcadena está presente. |
| `std::strings::starts_with(s, prefix)` | Comprueba si una cadena comienza con un prefijo. |
| `std::strings::ends_with(s, suffix)` | Comprueba si una cadena termina con un sufijo. |
| `std::strings::trim_left(s)` / `std::strings::trim_right(s)` | Elimina espacios en blanco del lado izquierdo o derecho. |
| `std::strings::trim(s)` | Elimina espacios en blanco de ambos lados. |
| `std::strings::split(s, separator)` | Divide una cadena en un `array<string>`. |
| `std::strings::join(parts, separator)` | Une un arreglo de cadenas usando un separador. |
| `std::strings::to_lower(s)` / `std::strings::to_upper(s)` | Convierte texto a minúsculas o mayúsculas. |
| `std::strings::replace(s, from, to)` | Reemplaza las subcadenas coincidentes por el texto especificado. |
| `std::strings::last_find(s, needle)` | Devuelve el desplazamiento final de byte coincidente, o `-1` si no aparece. |
| `std::strings::repeat(s, count)` | Repite `s`; un recuento negativo produce un error en tiempo de ejecución. |
| `std::strings::remove_prefix(s, prefix)` / `std::strings::remove_suffix(s, suffix)` | Elimina un prefijo o sufijo coincidente; en caso contrario devuelve `s`. |

Estas funciones devuelven nuevos valores y no modifican la cadena de entrada. Por ejemplo:

```VeroScript
import "string.vs";

string raw = "  red,green,blue  ";
array<string> colors = std::strings::split(std::strings::trim(raw), ",");
string normalized = std::strings::join(colors, " | ");
print(normalized);
```

`trim_left`, `trim_right` y `trim` eliminan los bytes de espacio en blanco ASCII desde `0x09` hasta `0x0D` y el espacio (`0x20`). Los índices de cadena son desplazamientos de bytes UTF-8 basados en cero, no índices de puntos de código Unicode. `len`, `find` y `last_find` devuelven `int64`; la ausencia de coincidencia es `-1`. Los desplazamientos/recuentos de porciones, los índices de `char_code` y los recuentos de `repeat` usan `int64`. Consulta el [Módulo de cadenas](../standard-library/string.md) para ver los límites y tipos de retorno.

<a id="formatting"></a>

## Formato

VeroScript proporciona dos dialectos de formato independientes. `format` utiliza campos con llaves; `formatf` y `printf` utilizan conversiones al estilo de `printf`. No mezcles ambos dialectos en una misma cadena de formato.

### Formato con llaves

La firma pública en `string.vs` es:

```text
string format(string fmt, array<string> args);
```

El código de script normalmente pasa argumentos escalares directamente. El compilador convierte `string`, booleanos, valores de punto flotante y enteros con o sin signo a cadenas y los reúne en el arreglo de argumentos:

```VeroScript
import "string.vs";

string message = format("name={}, score={}", "Ada", 97);
print(message);
```

Si ya existe un `array<string>`, puede pasarse directamente como segundo argumento:

```VeroScript
import "string.vs";

array<string> args = array<string>();
args.push("Ada");
args.push("97");
string message = format("name={}, score={}", args);
```

Las formas de campo son:

| Forma | Significado |
| --- | --- |
| `{}` | Usa el siguiente argumento automático, comenzando en el índice `0`. |
| `{N}` | Usa un índice de argumento explícito basado en cero, como `{0}`. |
| `{:spec}` | Usa el siguiente argumento automático con una especificación de formato. |
| `{N:spec}` | Usa un índice explícito con una especificación de formato. |
| `{{` / `}}` | Emite un `{` / `}` literal. |

La especificación de formato tiene la forma `[alignment][width][.precision][type]`:

| Parte | Valores aceptados | Significado |
| --- | --- | --- |
| Alineación | `<`, `>`, `^` | Alineación izquierda, derecha o centrada; la alineación derecha es la predeterminada. |
| Ancho | Entero decimal de `0` a `1024` | Rellena un resultado corto con espacios; nunca trunca el valor. |
| Precisión | `.decimal-integer`, de `0` a `1024` | Analiza un valor numérico finito y emite una salida de punto fijo con esa cantidad de dígitos. |
| Tipo | `x`, `X` | Convierte un entero decimal a hexadecimal en minúsculas o mayúsculas. |

La conversión `x`/`X` en `format` analiza un entero decimal con signo de 32 bits y luego emite su representación hexadecimal de 32 bits. Usa `%x` o `%X` con `formatf` cuando se requiera el rango completo sin signo de 64 bits.

Por ejemplo:

```VeroScript
import "string.vs";

string right = format("{:>6}", "ok");   // "    ok"
string left = format("{:<6}", "ok");    // "ok    "
string center = format("{:^6}", "ok");  // "  ok  "
string fixed = format("{:.2}", "1.5");  // "1.50"
string hex = format("{:X}", "255");     // "FF"
string repeated = format("{0} / {0}", "same");
string braces = format("{{value}}", array<string>()); // "{value}"
```

El índice automático avanza únicamente cuando se usa un campo automático. Para evitar resultados sorprendentes, usa indexación automática o explícita de manera coherente dentro de una misma cadena de formato. Los argumentos faltantes, llaves sin emparejar, especificaciones no válidas y valores que no pueden analizarse para una especificación numérica producen errores en tiempo de ejecución. Los argumentos adicionales no referenciados por ningún campo se ignoran.

### Formato `printf`

La firma pública de `formatf` es:

```text
string formatf(string fmt, array<string> args);
```

El código de script también puede pasar argumentos escalares directamente. `printf` utiliza la misma gramática pero escribe directamente en la salida estándar. Una conversión tiene la siguiente forma:

```text
%[flags][width][.precision][length]conversion
```

| Parte | Valores o límites aceptados |
| --- | --- |
| Indicadores | `-` alinea a la izquierda, `+` muestra signo positivo, el espacio antepone un espacio a los números positivos, `#` habilita prefijos alternativos y `0` habilita relleno con ceros. |
| Ancho | Entero decimal de `0` a `1024`; el ancho dinámico `*` no está admitido. |
| Precisión | `.digits`, de `0` a `1024`; la precisión dinámica `.*` no está admitida. |
| Longitud | `h`, `hh`, `l`, `ll`, `j`, `z` y `t` se aceptan por compatibilidad de código fuente, pero no cambian el ancho de valor ni la ABI de VeroScript. |
| Conversión | `d`, `i`, `u`, `o`, `x`, `X`, `f`, `F`, `e`, `E`, `g`, `G`, `c` y `s`. |

Las conversiones requieren estas formas de argumento:

| Conversión | Argumento y resultado |
| --- | --- |
| `%d`, `%i` | Entero con signo. |
| `%u` | Entero no negativo. |
| `%o` | Entero octal. |
| `%x`, `%X` | Entero hexadecimal en minúsculas o mayúsculas. |
| `%f`, `%F` | Punto flotante en notación fija; la precisión predeterminada es `6`. |
| `%e`, `%E` | Notación científica; las variantes en mayúscula usan letras mayúsculas. |
| `%g`, `%G` | Representación predeterminada de punto flotante; las variantes en mayúscula usan letras mayúsculas. |
| `%c` | Un entero de `0` a `255` o una cadena de un byte; la precisión no es válida. |
| `%s` | Una cadena; la precisión limita el número de bytes emitidos. |
| `%%` | Emite un `%` literal sin consumir un argumento. |

`%c` y `%s` solo permiten el indicador `-` y el ancho; en conversiones numéricas, la precisión tiene prioridad sobre el relleno con ceros en enteros. Un `%` final, argumentos faltantes, conversiones no admitidas o valores que no puedan analizarse para la conversión solicitada producen errores en tiempo de ejecución. Las conversiones de punto flotante requieren valores numéricos finitos. Los argumentos adicionales que no consume ninguna conversión se ignoran.

```VeroScript
import "string.vs";

string text = formatf("d=%+06d x=%#08X f=%.2f s=%-5.3s c=%c", -42, 255, 3.14159, "abcdef", 65);
printf("%s%% done", text);
```

### Relación con las funciones de salida

```VeroScript
import "string.vs";

print("name={}, score={}", "Ada", 97); // print's multi-argument form uses braces
printf("score=%03d", 7);                // printf always uses printf syntax
string value = format("score={}", 7);   // use format when a string is needed
```

Con un solo valor, `print` lo escribe directamente; con una cadena de formato y argumentos adicionales, usa formato con llaves. `format` y `formatf` devuelven cadenas, mientras que `printf` escribe en la salida estándar. `format`, `formatf` y `printf` no aceptan argumentos por referencia ni expresiones `void` como argumentos de formato.

<!-- docs-navigation -->

---

[Documentación de usuario](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../../en-US/language-basics/strings.md) · [de-DE](../../de-DE/language-basics/strings.md) · [es-ES](strings.md) · [fr-FR](../../fr-FR/language-basics/strings.md) · [it-IT](../../it-IT/language-basics/strings.md) · [ja-JP](../../ja-JP/language-basics/strings.md) · [ko-KR](../../ko-KR/language-basics/strings.md) · [pt-BR](../../pt-BR/language-basics/strings.md) · [ru-RU](../../ru-RU/language-basics/strings.md) · [zh-CN](../../zh-CN/language-basics/strings.md) · [zh-TW](../../zh-TW/language-basics/strings.md)
