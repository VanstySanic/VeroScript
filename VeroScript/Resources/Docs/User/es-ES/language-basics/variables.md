# Variables

Una variable es una declaración con nombre y tipo que almacena un valor en tiempo de ejecución. Las variables pueden declararse en ámbito de módulo, dentro de funciones o bloques, y como miembros de estructura o clase.

## Declaraciones

Una declaración de variable especifica un tipo, un nombre y un inicializador:

```VeroScript
int count = 0;
int limit = 10;
string name = "VeroScript";
```

Las variables a nivel de módulo, las variables `const`, las variables `auto` y las referencias requieren un inicializador explícito en la declaración. Las variables locales mutables tipadas explícitamente pueden omitir un inicializador (por ejemplo, `int count;`) siempre que cada ruta de flujo de control asigne un valor antes de la primera lectura; las variables locales de contenedores se construyen por defecto cuando se declaran sin inicializador. Los campos de estructura y clase pueden omitir un inicializador y entonces usan las reglas de valores predeterminados de campo de su tipo.

## Inicialización

VeroScript admite llamadas a constructores e inicialización con llaves:

```VeroScript
array<int> values = array<int>{1, 2, 3};
map<string, int> counts = map<string, int>();
```

Los tipos definidos por el usuario pueden inicializarse llamando a un constructor:

```VeroScript
struct Point
{
	int x;
	int y;
};

int main()
{
	Point point = Point();
	point.x = 10;
	point.y = 20;
}
```

## Asignación

Tras la declaración, una variable puede modificarse con una expresión de asignación:

```VeroScript
int value = 1;
value = 2;
value += 3;
```

Ambos lados de una asignación deben cumplir las reglas de conversión del lenguaje. La asignación no cambia el tipo estático de la variable.

## Variables locales y globales

Una variable declarada en una función o bloque es local. Una variable declarada en ámbito de módulo es global y pueden acceder a ella las funciones del mismo módulo:

```VeroScript
int global_count = 0;

void increment()
{
	global_count += 1;
}
```

El acceso a una variable global entre módulos está sujeto a las reglas de importación y exportación. El ámbito describe dónde es válido un nombre; la visibilidad también se ve afectada por los límites de módulo y los especificadores de acceso.

## Variables `auto`

`auto` infiere el tipo a partir del inicializador:

```VeroScript
auto answer = 42;
auto text = "hello";
```

Una variable `auto` debe inicializarse. Una vez inferido, sigue siendo una variable tipada estáticamente y no puede asignársele un tipo diferente más adelante.

## Asignación definitiva, `const` de dos niveles y `null`

- **Asignación definitiva**: las variables locales mutables tipadas explícitamente pueden declararse sin inicializador y asignarse antes de la primera lectura. El análisis completo del grafo de flujo de control (CFG) rechaza lecturas a lo largo de cualquier ruta donde la variable no esté asignada definitivamente —incluidas ramas, bucles que pueden ejecutarse cero veces, aristas de lanzamiento de operadores sobrecargados, orden de manejadores `catch` tipados, bloques `try`/`finally` anidados y cadenas `goto` hacia atrás—. La primera asignación completa a una estructura local diferida se trata como construcción, mientras que las asignaciones posteriores invocan operadores de asignación. Consulta [examples/definite_assignment.vs](../../../../Scripts/examples/definite_assignment.vs).
- **`const` de dos niveles (identificadores directos frente a tipos envoltorio)**:
  - Para **identificadores directos de clase o interfaz** (`class C`, `interface I`): `const C` hace inmutable el objeto destino mientras permite reenlazar la ranura del identificador; `C const` impide reenlazar la ranura del identificador mientras el objeto destino sigue siendo mutable; `const C const` hace inmutables ambos.
  - Para **tipos envoltorio de valor** (`shared<T>`, `handle<T>`, `weak<T>`, `optional<T>`): el `const` exterior califica la propia ranura del envoltorio, mientras que el `const` interior califica la carga útil. Por ejemplo, `const shared<C>` impide reenlazar la ranura del envoltorio (la carga útil `C` sigue siendo mutable), `shared<const C>` impide mutar el destino a través de ese envoltorio (la ranura del envoltorio aún puede reenlazarse), y `const shared<const C>` impide ambas cosas.
  - `readonly<T>` se ha eliminado en favor de `const` de dos niveles; el nombre permanece reservado únicamente para emitir un diagnóstico de migración.

```VeroScript
// Bare class handle:
const Node view = Node();   // target read-only; slot can be rebound
Node const fixed = Node();  // slot fixed; target mutable
const Node const locked = Node(); // both fixed and read-only

// Wrapper value type:
const shared<Node> fixed_wrapper = shared<Node>(Node()); // wrapper slot fixed; target mutable
shared<const Node> readonly_payload = shared<const Node>(Node()); // target read-only; slot rebindable
```

- **`null` reservado**: `null` es un literal de identificador nulo reservado equivalente a `nullptr` y ya no puede usarse como identificador.

<!-- docs-navigation -->

---

[Documentación de usuario](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../../en-US/language-basics/variables.md) · [de-DE](../../de-DE/language-basics/variables.md) · [es-ES](variables.md) · [fr-FR](../../fr-FR/language-basics/variables.md) · [it-IT](../../it-IT/language-basics/variables.md) · [ja-JP](../../ja-JP/language-basics/variables.md) · [ko-KR](../../ko-KR/language-basics/variables.md) · [pt-BR](../../pt-BR/language-basics/variables.md) · [ru-RU](../../ru-RU/language-basics/variables.md) · [zh-CN](../../zh-CN/language-basics/variables.md) · [zh-TW](../../zh-TW/language-basics/variables.md)
