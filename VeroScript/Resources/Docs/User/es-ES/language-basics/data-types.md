# Tipos de datos

Los tipos determinan cómo se representa un valor, qué operaciones se le pueden aplicar y qué conversiones están permitidas. Los tipos de VeroScript se agrupan en tipos integrados, contenedores y tipos definidos por el usuario.

## Tipos integrados

| Categoría | Tipos |
| --- | --- |
| Sin valor | `void` |
| Booleano | `bool` |
| Enteros con signo | `char`, `short`, `int`, `long` |
| Enteros sin signo | `unsigned char`, `unsigned short`, `unsigned int`, `unsigned long` |
| Enteros de ancho fijo | `int8`, `uint8`, `int16`, `uint16`, `int32`, `uint32`, `int64`, `uint64` |
| Punto flotante | `float` (binary32), `double` (binary64) |
| Texto | `string`, `wstring` |

`void` solo puede usarse como tipo de retorno de una función; no puede usarse para variables. Los enteros de ancho fijo y `float`/`double` son tipos distintos del lenguaje, no meros alias de documentación. Son útiles para interfaces y estructuras de datos que requieren un ancho explícito o una precisión determinada de punto flotante.

Los rangos de enteros de ancho fijo son de `-128` a `127` para `int8`, de `0` a `255` para `uint8`, de `-32768` a `32767` para `int16` y de `0` a `65535` para `uint16`; `int32`, `uint32`, `int64` y `uint64` usan los rangos correspondientes de 32 y 64 bits con signo y sin signo. Un literal fuera de su rango de destino es un error; no confíes en el truncamiento.

```VeroScript
int8 signed_byte = -128;
uint8 byte = 255u;
float single = 2.05f;
double precise = 2.05;
```

Un literal de punto flotante con sufijo `f`/`F` se almacena como `float`; un literal de punto flotante sin sufijo se almacena como `double`. Por lo tanto, su comportamiento de redondeo puede diferir.

## Tipos contenedor

Los tipos contenedor usan argumentos de tipo para describir sus tipos de elementos o de clave/valor:

```VeroScript
array<int> values = array<int>{1, 2, 3};
map<string, int> counts = map<string, int>();
set<string> names = set<string>();
queue<int> pending = queue<int>();
```

VeroScript ofrece estas categorías de contenedores:

- Contenedores de secuencia: `array`, `deque`.
- Contenedores asociativos: `map`, `multimap`, `ordered_map`, `ordered_multimap`.
- Contenedores de conjunto: `set`, `multiset`, `ordered_multiset`.
- Adaptadores: `queue`, `priority_queue`, `stack`.
- Contenedores concurrentes: `channel`.

Las operaciones de contenedores, la semántica de elementos y las reglas de concurrencia pertenecen a las referencias de contenedores y concurrencia.

## Arreglos nativos

Los arreglos nativos de tamaño fijo colocan sus dimensiones después del tipo de elemento:

```VeroScript
int numbers[3] = {10, 20, 30};
int matrix[2][3] = {{1, 2, 3}, {4, 5, 6}};
```

`T[N]` incluye su longitud en el tipo, mientras que `array<T>` es un contenedor de arreglo dinámico. Ambos pueden indexarse, pero son tipos distintos.

## Tipos definidos por el usuario

Los usuarios pueden definir nuevos tipos con `struct`, `class`, `interface` y `enum`:

```VeroScript
struct Point
{
	int x;
	int y;
};

enum class Color
{
	Red,
	Green,
	Blue
};
```

`struct` tiene semántica de valor, mientras que `class` tiene identidad compartida. Consulta [Estructuras](structs.md) y [Clases](classes.md) para campos, métodos y semántica de objetos; consulta [Interfaces](interfaces.md) y [Enumeraciones](enums.md) para esas formas de tipo, mientras que los genéricos se tratan por separado.

## `auto`

`auto` infiere el tipo de una variable a partir de su inicializador:

```VeroScript
auto count = 3;
auto values = array<int>{1, 2, 3};
```

Una declaración `auto` debe tener un inicializador. La inferencia ocurre en la declaración; posteriormente la variable conserva un tipo estático definido.

## Calificadores `const` de dos niveles

`const` se aplica directamente a tipos y ranuras de almacenamiento (`readonly<T>` se eliminó en 0.5.1). Para tipos de valor, `const S` y `S const` son equivalentes. Para identificadores de clase e interfaz, `const C` hace que el objeto destino sea de solo lectura mientras permite reenlazar la ranura, `C const` fija la ranura mientras permite mutar el objeto, y `const C const` fija ambos:

```VeroScript
const int count = 41;
const int& view = count;
print(view);
```

Consulta [Variables](variables.md) y [Conversiones de tipo](../language-reference/type-conversions.md) para ver las reglas de `const` de dos niveles y el escape de ranura exterior `const_cast<T>`.

Los nombres de tipos integrados `optional`, `weak`, `shared`, `type`, `field_info`, `method_info`, `module_info`, `function_info`, `global_info` y `enum_member_info` están reservados y un script no puede redeclararlos.

## Tipos utilitarios proporcionados por el compilador

VeroScript también proporciona `optional<T>`, `weak<T>`, `pair<T, U>` y `shared<T>` / `handle<T>`. Sus constructores, reglas de estado, comportamiento de propiedad y semántica de entradas de mapa se documentan en [Tipos utilitarios de valor](value-utility-types.md).

`pair<T, U>` y `handle<T>` son tipos genéricos integrados flexibles: una declaración del usuario con el mismo nombre y aridad genérica tiene prioridad sobre la forma proporcionada por el compilador. Esto difiere de los nombres estrictamente reservados listados anteriormente.

## Conversiones de tipo

Los tipos numéricos compatibles pueden convertirse según las reglas del lenguaje. `string` y `wstring` no pueden mezclarse implícitamente; utiliza la función de conversión explícita adecuada al pasar entre tipos de texto.

Que una conversión esté permitida depende del tipo origen, del tipo destino y del contexto de la expresión. Los enlaces del anfitrión y las interfaces genéricas deben usar tipos explícitos en lugar de depender de conversiones implícitas siempre que sea posible.

<!-- docs-navigation -->

---

[Documentación de usuario](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../../en-US/language-basics/data-types.md) · [de-DE](../../de-DE/language-basics/data-types.md) · [es-ES](data-types.md) · [fr-FR](../../fr-FR/language-basics/data-types.md) · [it-IT](../../it-IT/language-basics/data-types.md) · [ja-JP](../../ja-JP/language-basics/data-types.md) · [ko-KR](../../ko-KR/language-basics/data-types.md) · [pt-BR](../../pt-BR/language-basics/data-types.md) · [ru-RU](../../ru-RU/language-basics/data-types.md) · [zh-CN](../../zh-CN/language-basics/data-types.md) · [zh-TW](../../zh-TW/language-basics/data-types.md)
