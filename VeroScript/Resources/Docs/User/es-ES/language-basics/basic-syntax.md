# Sintaxis básica

Esta página describe la estructura básica de un archivo fuente de VeroScript, incluyendo sentencias, bloques, identificadores y palabras clave.

## Archivos fuente

Los archivos fuente de VeroScript usan la extensión `.vs`. Un archivo fuente puede contener variables globales, funciones, estructuras, clases, interfaces, enumeraciones, espacios de nombres y declaraciones de módulos.

Un script de aplicación normalmente proporciona un punto de entrada `main`; un módulo de biblioteca puede exportar tipos y funciones sin definir una función de entrada. `main` puede devolver `int` o `void`; se recomienda `int` cuando el código de salida del proceso debe ser explícito.

```VeroScript
int global_value = 1;

int add(int left, int right)
{
	return left + right;
}

int main()
{
	print(add(global_value, 2));
	return 0;
}
```

## Estilo de código fuente recomendado

Los fragmentos de VeroScript en la documentación utilizan un carácter de tabulación por nivel de sangría, llaves de apertura en su propia línea, una sentencia ordinaria por línea y un punto y coma final tras las declaraciones `class`, `struct`, `interface` y `enum`. El lenguaje acepta algunas formas concisas sin el punto y coma final, pero el código documentado debe preferir la forma completa. Los archivos de ejemplo independientes siguen el estilo del formateador descrito en el README de ejemplos.

## Sentencias y punto y coma

Las sentencias ordinarias terminan con un punto y coma:

```VeroScript
int value = 1;
value = value + 1;
print(value);
```

Las declaraciones de función, las declaraciones de tipo y las sentencias de flujo de control utilizan llaves para las sentencias compuestas. Los espacios en blanco y los saltos de línea normalmente no cambian el significado de una sentencia.

```VeroScript
if (value > 0)
{
	print("positive");
}
```

## Identificadores

Los identificadores nombran variables, funciones, tipos, campos, espacios de nombres y miembros de módulo. Un identificador puede contener letras ASCII, dígitos y guiones bajos, pero no puede comenzar con un dígito:

```VeroScript
int item_count = 3;
string display_name = "VeroScript";
```

Los identificadores distinguen entre mayúsculas y minúsculas. `item_count`, `ItemCount` y `itemCount` son nombres diferentes.

## Palabras clave

Las palabras clave tienen significados definidos por el lenguaje y no pueden usarse como identificadores ordinarios. El conjunto de palabras clave incluye:

```text
void bool char short int long float double string wstring
int8 uint8 int16 uint16 int32 uint32 int64 uint64
unsigned auto channel array map multimap set multiset
queue priority_queue stack ordered_map ordered_multimap deque ordered_multiset
fn function
if else while do for switch case default return break continue fallthrough goto
try catch finally throw struct class interface enum
import export using typedef namespace friend
new delete this const constexpr static explicit
public protected private virtual override final
where operator template in
true false null nullptr
```

`null` y `nullptr` son literales reservados con idéntica semántica de identificador nulo. `concept`, `requires` y `mutable` son palabras clave contextuales: tienen un significado definido por el lenguaje en declaraciones de conceptos, restricciones de plantilla y declaraciones de campos respectivamente, mientras que siguen pudiendo utilizarse como identificadores ordinarios en otros lugares. La antigua palabra clave `ref` se eliminó en 0.7.1 en favor de `T&` y `&x`.

El conjunto de palabras clave forma parte de la gramática del lenguaje. Una nueva palabra clave puede hacer que un identificador anteriormente válido deje de estar disponible, por lo que el código de biblioteca debe evitar usar palabras clave como nombres públicos.

`do` está ahora reservada para `do ... while`; el código fuente antiguo que utilizaba `do` como identificador debe renombrarlo.

## Grupos de declaración del mismo tipo y cadenas sin procesar

Las declaraciones de nivel superior, de espacio de nombres y locales pueden introducir múltiples variables cuando comparten un único tipo inicial completo y los mismos calificadores `const` / `&` válidos en esa ubicación de declaración. Los inicializadores se evalúan y los nombres se vuelven visibles de izquierda a derecha:

```VeroScript
const int first = 1, second = first + 1;
for (int index = 0, end = 3; index < end; index++)
{
	print(index);
}
```

Cada elemento mantiene su propio inicializador y las comprobaciones ordinarias de declaración. Se admiten grupos de declaración `auto` del mismo tipo (por ejemplo `auto a = 1, b = a + 1;` o `auto x(1), y{2}, z = x + y;`) cuando cada elemento deduce el mismo tipo canónico; se rechazan los grupos `auto` heterogéneos (como `auto a = 1, b = 2.0;`), los inicializadores faltantes, los calificadores de referencia mixtos y la mezcla de enlaces estructurados en un grupo. Un sufijo de arreglo por nombre al final no sirve para declarar formas mixtas; en su lugar, coloca una extensión de arreglo compartida en el prefijo del tipo.

Las cadenas sin procesar UTF-8 usan la forma fija `r"..."`. Conservan las barras invertidas y los saltos de línea sin procesar secuencias de escape:

```VeroScript
string path = r"C:\tools\new";
string text = r"first line
second line";
```

La primera comilla `"` siguiente cierra el literal, por lo que el texto sin procesar no puede contener un carácter de comilla doble. No existen cadenas anchas sin procesar, delimitadores personalizados ni interpolación de cadenas.

## Formas de sintaxis equivalentes conservadas

VeroScript conserva intencionadamente un pequeño conjunto de escrituras fuente equivalentes que se asignan a semánticas y tipos de ejecución idénticos:

| Formas equivalentes | Notas |
| --- | --- |
| `typedef` y `using` | Ambas declaran alias de tipos ordinarios, genéricos y exportados sin crear un segundo tipo en tiempo de ejecución. |
| `function` y `fn` | Escrituras equivalentes de tipo de función; intercambiables entre valores, clausuras, delegados y sobrecargas. |
| `handle<T>` y `shared<T>` | Escrituras equivalentes de caja compartida estándar cuando están vinculadas al tipo envoltorio estándar. |
| `null` y `nullptr` | Literales equivalentes de identificador nulo. |
| `int main()` y `void main()` | Ambos son puntos de entrada válidos; `int main()` devuelve implícitamente `0` si la ejecución llega al final sin un `return` explícito. |
| `template<T>` y `<T>` tras el nombre | Encabezados equivalentes de parámetros de plantilla para funciones, métodos, clases, estructuras, interfaces y conceptos. |
| `where` | Se conserva para restricciones de conformidad de interfaz (`where T : IReader`), junto con las restricciones `requires (...)` finales y `concept`. |

## Límites de sintaxis deliberados

VeroScript rechaza una sentencia vacía independiente `;`; usa `{}` para un cuerpo intencionadamente vacío. No admite expresiones coma generales, argumentos con nombre como `f(value: 1)`, operadores de diseño de C++ como `sizeof` y `alignof`, enlaces estructurados anidados de varios niveles, `-> auto`, paquetes de parámetros `auto...`, `array<auto>`, ni parámetros abreviados `auto` en métodos virtuales, `main` o constructores. Utiliza tipos explícitos, enlaces estructurados de un solo nivel y API del lenguaje o de contenedores en esas posiciones.

## Límites de seguridad del analizador sintáctico

El analizador sintáctico acepta hasta 256 niveles de anidamiento de expresiones, niveles de expresiones unarias y niveles de expresiones `#if` del preprocesador. El anidamiento de sentencias está limitado a 32 niveles y una cadena de expresiones está limitada a 256 eslabones. Cuando se supera un límite, la compilación falla con un diagnóstico como `expression nested too deeply`, `statement nested too deeply`, `#if expression nested too deeply` o `expression chain is too long`. Estos límites protegen al compilador de entradas patológicas; simplifica o divide las expresiones profundamente generadas y los bloques de flujo de control cuando sea necesario.

<!-- docs-navigation -->

---

[Documentación de usuario](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../../en-US/language-basics/basic-syntax.md) · [de-DE](../../de-DE/language-basics/basic-syntax.md) · [es-ES](basic-syntax.md) · [fr-FR](../../fr-FR/language-basics/basic-syntax.md) · [it-IT](../../it-IT/language-basics/basic-syntax.md) · [ja-JP](../../ja-JP/language-basics/basic-syntax.md) · [ko-KR](../../ko-KR/language-basics/basic-syntax.md) · [pt-BR](../../pt-BR/language-basics/basic-syntax.md) · [ru-RU](../../ru-RU/language-basics/basic-syntax.md) · [zh-CN](../../zh-CN/language-basics/basic-syntax.md) · [zh-TW](../../zh-TW/language-basics/basic-syntax.md)
