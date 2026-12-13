# Literales

Un literal es un valor escrito directamente en el código fuente. VeroScript admite literales enteros, de punto flotante, de carácter, de cadena, de cadena sin procesar, de cadena ancha, booleanos y nulos (`null` / `nullptr`).

## Literales enteros

Un entero sin prefijo es decimal. `0x`/`0X` selecciona hexadecimal y `0b`/`0B` selecciona binario:

```VeroScript
int decimal = 42;
int hexadecimal = 0x2A;
int binary = 0b101010;
```

Los sufijos pueden hacer explícitos el rango o el signo:

```VeroScript
unsigned int unsigned_value = 100u;
long long_value = 100L;
int64 wide_value = 9223372036854775807i64;
uint64 unsigned_wide_value = 18446744073709551615u64;
```

Los sufijos enteros admitidos incluyen formas sin distinción de mayúsculas y minúsculas de `u`, `l`, `ul`, `lu`, `i64` y `u64`. `l`/`L` selecciona el `long` de 64 bits del lenguaje; `i64`/`u64` seleccionan directamente un literal de 64 bits con o sin signo. Los literales sin sufijo y con `u` utilizan la ruta de 32 bits. El literal debe ser representable por su tipo de destino.

Un guion bajo puede separar dos dígitos válidos para la base actual, incluidos los dígitos en la parte fraccionaria y el exponente de un literal de punto flotante: `1_000`, `0xFF_FF`, `0b1010_0101` y `1_2.5_0e1` son válidos. Un guion bajo no puede tocar un prefijo de base, punto decimal, marcador o signo de exponente, sufijo ni otro guion bajo. Un cero inicial no selecciona octal; `010` es diez en decimal.

## Literales de punto flotante

Un número con punto decimal o exponente se analiza como un literal de punto flotante:

```VeroScript
double pi_approximation = 3.14159;
double scientific = 1.25e2;
double half = .5;
float small = .5f;
double fifty = .5e2;
```

La parte entera puede omitirse cuando un punto decimal va seguido inmediatamente de un dígito decimal. Por lo tanto, `.5`, `.5f` y `.5e2` son literales de punto flotante válidos y significan `0.5` como `double`, `0.5` como `float` y `50.0` como `double`. Un `.` aislado sigue siendo puntuación de acceso a miembros, y los sufijos enteros como `i64` no se aplican a esta forma.

El exponente usa `e` o `E` y puede incluir `+` o `-`. Un sufijo `f` o `F` identifica un literal `float`; un literal sin sufijo es `double`.

Los literales decimales de punto flotante usan `.` independientemente de la configuración regional del anfitrión. Un literal `f`/`F` se redondea directamente a binary32; un literal sin sufijo se redondea a binary64. El desbordamiento y los valores fuera del rango binary64 aceptado son errores de compilación. Un valor representable como `double` pero demasiado pequeño para `float` puede redondearse a cero, por ejemplo `1e-100f`; esta regla de literales no implica que las API de análisis de texto en tiempo de ejecución acepten subdesbordamiento a cero.

## Literales de carácter

Un literal de carácter tiene tipo estático `char`, el tipo entero con signo de 8 bits del lenguaje:

```VeroScript
char letter = 'A';
char newline = '\n';
char byte_ff = '\xFF';
```

Un carácter directo debe ser un único byte ASCII. `\xNN` escribe exactamente un patrón de 8 bits, por lo que `\x80` hasta `\xFF` tienen valores `char` negativos. Se rechazan las formas vacías, de varios caracteres, no ASCII, con escape Unicode y anchas como `L'A'`.

## Cadenas y cadenas anchas

Las cadenas ordinarias usan comillas dobles. Una cadena ancha añade `L` antes de la comilla de apertura:

```VeroScript
string text = "VeroScript";
wstring wide_text = L"text";
```

Los literales de cadena admiten caracteres de escape, incluidos saltos de línea y comillas:

```VeroScript
string message = "first line\nsecond line";
string quoted = "say \"hello\"";
```

| Escape | `string` | `wstring` | `char` |
| --- | --- | --- | --- |
| `\\`, `\"`, `\'` | barra o comilla escapada | barra o comilla escapada | barra o comilla escapada |
| `\0`, `\a`, `\b`, `\f`, `\n`, `\r`, `\t`, `\v` | un byte | una unidad de código UTF-16 | un byte |
| `\xNN` | exactamente un byte sin procesar | `U+00NN` | exactamente un patrón de 8 bits |
| `\uNNNN`, `\UNNNNNNNN` | escalar Unicode codificado en UTF-8 | escalar Unicode codificado en UTF-16 | no admitido |

Los escapes desconocidos o incompletos son errores de compilación. Los escapes Unicode rechazan valores sustitutos y valores superiores a `U+10FFFF`. Un `string` es una secuencia de bytes con longitud: el texto fuente y las API de texto utilizan UTF-8, pero `\0` y `\xNN` pueden crear NUL incrustados o bytes arbitrarios, por lo que no se garantiza que un `string` en tiempo de ejecución sea UTF-8 válido. Un `wstring` es una secuencia de unidades de código UTF-16 con longitud. La conversión explícita UTF-8/UTF-16 informa de entradas no válidas en lugar de reemplazarlas silenciosamente.

Los literales de cadena ordinaria (`"..."`) y cadena ancha (`L"..."`) no pueden abarcar varias líneas fuente. Las cadenas sin procesar UTF-8 (`r"..."`) conservan las barras invertidas y los saltos de línea sin procesar secuencias de escape y pueden abarcar varias líneas fuente (cerrándose en la primera `"` siguiente, sin delimitadores personalizados ni forma ancha sin procesar); consulta [Sintaxis básica](basic-syntax.md). `string` y `wstring` son tipos distintos y no pueden mezclarse directamente; utiliza una conversión explícita cuando sea necesario.

Los inicializadores con llaves de arreglos, mapas, conjuntos y tipos explícitos pueden tener una coma final, por ejemplo `{1, 2,}` o `{'A': 1,}`. Los inicializadores vacíos siguen siendo `{}`. No se aceptan una coma inicial, una coma doble ni una coma final en argumentos de función.

## Booleanos y nulo

Los literales booleanos son `true` y `false`:

```VeroScript
bool enabled = true;
bool finished = false;
```

Tanto `null` como `nullptr` son palabras clave reservadas que representan el mismo identificador de objeto nulo o valor nulo en tiempo de ejecución. Cualquier código fuente antiguo que utilizara `null` como identificador debe renombrarlo. Se usan habitualmente con objetos de clase y valores anulables en tiempo de ejecución:

```VeroScript
class Node
{
public:
	int value;
};

int main()
{
	Node node = nullptr;
	if (node == nullptr)
	{
		print("empty");
	}
}
```

<!-- docs-navigation -->

---

[Documentación de usuario](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../../en-US/language-basics/literals.md) · [de-DE](../../de-DE/language-basics/literals.md) · [es-ES](literals.md) · [fr-FR](../../fr-FR/language-basics/literals.md) · [it-IT](../../it-IT/language-basics/literals.md) · [ja-JP](../../ja-JP/language-basics/literals.md) · [ko-KR](../../ko-KR/language-basics/literals.md) · [pt-BR](../../pt-BR/language-basics/literals.md) · [ru-RU](../../ru-RU/language-basics/literals.md) · [zh-CN](../../zh-CN/language-basics/literals.md) · [zh-TW](../../zh-TW/language-basics/literals.md)
