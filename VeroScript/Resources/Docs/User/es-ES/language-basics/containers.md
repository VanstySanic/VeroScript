# Contenedores

Los tipos contenedor de VeroScript usan argumentos genéricos para describir sus tipos de elementos o de clave/valor. Excepto los arreglos nativos de tamaño fijo, los contenedores suelen representarse mediante identificadores compartidos; asignar un contenedor a otra variable puede hacer que ambas variables apunten al mismo objeto contenedor.

## Reglas comunes

Los tipos contenedor utilizan corchetes angulares para los argumentos de tipo, admiten tanto la inicialización por lista de copia (`= {...}`) como la inicialización directa con llaves (`array<int> values{1, 2, 3};`, evaluada estrictamente de izquierda a derecha), y `len` devuelve su recuento de elementos o entradas:

```VeroScript
array<int> values{1, 2, 3};
map<string, int> counts = map<string, int>();
auto item = pair(1, "x");

print(len(values));
print(len(counts));
print(item.first);
```

El tipo integrado `pair<A, B>` admite construcción de dos valores y CTAD (`pair(1, "x")` / `pair{1, "x"}`), y se desempaqueta de forma limpia mediante enlaces estructurados locales (`auto [k, v] = item;`). Los elementos insertados deben coincidir con el tipo de elemento declarado; los tipos incorrectos de índice o clave de mapa (como indexar `map<int, int>` con `string` o `int64`) se rechazan en tiempo de compilación. Los tipos de valor como las estructuras se copian al insertarse; las clases y otros tipos de identificador conservan su semántica de identificador.

La mayoría de los contenedores admiten iteración por rango. Una variable de bucle por valor recibe una copia del elemento; una variable de bucle `T&` puede modificar el elemento en el contenedor. Los mapas también admiten iteración por valor, por clave y por entrada clave/valor.

## `map` y `ordered_map`

`map<K, V>` asocia claves con valores y usa indexación para acceder a un valor:

```VeroScript
map<string, int> scores = map<string, int>();
scores["alice"] = 95;
scores["bob"] = 88;

print(scores["alice"]);
print(scores.has("bob"));
```

Las operaciones habituales incluyen:

| Operación | Descripción |
| --- | --- |
| `m[key]` | Lee o escribe el valor de una clave |
| `key in m` | Comprueba si existe una clave (operador de pertenencia; también funciona en conjuntos) |
| `m.has(key)` | Comprueba si existe una clave |
| `m.remove(key)` | Elimina una clave y devuelve si se eliminó |
| `m.keys()` | Devuelve las claves como `array<K>` |
| `m.values()` | Devuelve los valores como `array<V>` |
| `m.entries()` | Devuelve las entradas clave/valor como un arreglo |
| `m.clear()` | Vacía el mapa |
| `len(m)` | Devuelve el número de claves |

`map` no está ordenado; el orden devuelto por `keys()` no está especificado. `ordered_map` conserva el orden de primera inserción de las claves distintas. Actualizar una clave existente no cambia su posición.

Una clase de script puede usarse como clave en un mapa o como miembro de un conjunto, incluidas las variantes ordenadas y múltiples. Los contenedores mantienen estos objetos con referencias fuertes y comparan su identidad. Dos instancias distintas permanecen separadas incluso cuando sus campos coinciden. Una referencia de script nula no tiene identidad de clave.

## Elegibilidad de claves, conceptos estándar y claves de estructura de script

Los siete contenedores asociativos (`map`, `ordered_map`, `multimap`, `ordered_multimap`, `set`, `multiset`, `ordered_multiset`) comparten una única comprobación unificada de elegibilidad de claves. Los alias de tipo declarados con `using` o `typedef` (por ejemplo `using Index = int;`) se resuelven de forma transparente tanto en declaraciones directas (`map<Index, int>`, `set<Index>`) como en instanciaciones genéricas.

### Categorías de claves admitidas

| Tipo de clave | Regla de igualdad y almacenamiento |
| --- | --- |
| Escalares integrados y cadenas | `char`, `int`, `unsigned int`, `int64`, `uint64`, `string`, `wstring` (y sus alias) se comparan por valor. |
| Enumeraciones | Las enumeraciones con ámbito y las enumeraciones de anfitrión elegibles preservan la identidad de tipo de enumeración y se comparan por valor. |
| Clases de script, clases de anfitrión, `shared<T>` / `handle<T>` | Se mantienen con referencia fuerte y se comparan por **identidad de instancia o envoltorio**, ignorando los campos y cualquier `operator==` o `hash()` definido por el usuario. Los identificadores nulos o inválidos se rechazan. |
| Estructuras de anfitrión | Se almacenan por copia cuando el anfitrión registra callbacks de clonación, igualdad y hash para el tipo. |
| Estructuras de script | Se almacenan como **instantáneas de valor independientes** y se comparan por valor cuando la estructura cumple el contrato de clave por valor v1 siguiente. |
| Tipos rechazados | `bool`, `float`, `double`, `variant`, interfaces, `weak<T>` y contenedores dinámicos no pueden ser claves. |

### `std::Equatable<T>`, `std::Hashable<K>`, `std::hash` y `std::key_equal`

El espacio de nombres `std` proporciona dos conceptos independientes de un solo parámetro y dos funciones de protocolo de clave:

- `std::Equatable<T>`: se satisface cuando se cumple `requires(const T a, const T b) { { a == b } -> bool; }`.
- `std::Hashable<K>`: se satisface cuando `K` tiene un protocolo completo de clave de contenedor. Una clase con `operator==` eliminado sigue satisfaciendo `std::Hashable<K>` (por identidad) mientras falla `std::Equatable<K>`; una estructura que solo tiene `operator==` satisface `std::Equatable<T>` pero no `std::Hashable<T>`.
- `std::hash(k) -> uint64` y `std::key_equal(a, b) -> bool`: invocan el protocolo de clave exacto utilizado por los contenedores asociativos (con préstamo automático de solo lectura; también se admiten `std::hash<K>(k)` / `std::key_equal<K>(a, b)` explícitos).

### Claves de valor de estructura de script (contrato v1)

Para usar un `struct K` de script como clave de mapa o elemento de conjunto:

1. **Métodos requeridos**: `K` debe declarar un `bool operator==(const K& other) const` público, no eliminado y no plantilla (que puede ser `= default`) y un `uint64 hash() const`. La igualdad implícita miembro a miembro por sí sola no es suficiente.
2. **Campos de valor copiables**: `K` debe ser copiable miembro a miembro (constructor de copia implícito o `= default`; se permiten constructores normales personalizados y no se exige un constructor predeterminado). Los campos de instancia y los campos base pueden ser enteros, `char`, `bool`, `string`, enumeraciones o estructuras de script copiables anidadas. Los campos de referencia, campos `mutable`, campos de punto flotante (`float`/`double`), identificadores de clase, envoltorios, contenedores y constructores de copia o destructores definidos por el usuario se rechazan para claves de estructura en v1.
3. **Obligación de consistencia del hash**: `operator==` debe ser reflexivo, simétrico y transitivo, y `std::key_equal(a, b)` debe implicar `std::hash(a) == std::hash(b)`. Ambos métodos deben ser estables y carecer de efectos secundarios observables. No se garantiza que los valores hash sean estables entre procesos, arquitecturas o versiones.
4. **Instantánea, mutación y reentrancia**: insertar una clave de estructura almacena una instantánea independiente; mutar la variable del llamador o una copia devuelta por `keys()` / `entries()` no altera las claves almacenadas. La iteración directa de entradas de mapa (`pair<K, V>&`) prohíbe mutar `.first`. Reentrar en el mismo contenedor mientras se ejecuta el `hash()` o `operator==` de su clave se rechaza, y las excepciones dejan intacto el estado del contenedor.

```VeroScript
struct Key
{
	int id = 0;

	Key(int n)
	{
		id = n;
	}

	bool operator==(const Key& other) const = default;

	uint64 hash() const
	{
		return cast<uint64>(id & 1); // intentional hash collision for 1 and 3
	}
};

template<std::Hashable K>
bool containsKey(std::map<K, int> m, K k)
{
	return k in m;
}

int main()
{
	Key a = Key(1);
	Key b = Key(1);
	Key c = Key(3);
	print(std::hash(a) == std::hash(c)); // true (collision)
	print(std::key_equal(a, c));         // false

	std::map<Key, int> m = std::map<Key, int>();
	m[a] = 10;
	m[c] = 30;
	m[b] = 11;
	a.id = 9;
	print(len(m));              // 2
	print(m[b]);                // 11
	print(m[c]);                // 30
	print(containsKey(m, a));   // false
	return 0;
}
```

## `multimap` y `ordered_multimap`

`multimap<K, V>` permite que una clave tenga múltiples valores. Usa `add` para añadir un valor; la indexación devuelve el `array<V>` asociado a la clave:

```VeroScript
multimap<string, int> grouped = multimap<string, int>();
grouped.add("alpha", 1).add("alpha", 2);

print(grouped["alpha"][0]);
print(len(grouped["alpha"]));
```

`remove(key)` elimina todos los valores almacenados bajo esa clave. `ordered_multimap` conserva además el orden de primera inserción de las claves distintas.

## `set` y `multiset`

`set<T>` almacena elementos únicos. Añadir un elemento existente no crea un segundo elemento:

```VeroScript
set<string> names = set<string>();
names.add("alice");
names.add("alice");
print(names.has("alice"));
```

`remove(value)` elimina un elemento y `clear()` vacía el conjunto. `multiset<T>` permite valores repetidos y proporciona `count(value)`:

```VeroScript
multiset<int> numbers = {2, 1, 2, 3, 2};
print(numbers.count(2));
numbers.remove(2);
```

En un `multiset`, `remove(value)` elimina una aparición. `ordered_multiset` conserva el orden de primera inserción de los valores distintos.

## Colas, pilas, colas de prioridad y colas dobles

| Tipo | Semántica | Operaciones habituales |
| --- | --- | --- |
| `queue<T>` | Primero en entrar, primero en salir (FIFO) | `push`, `pop`, `front` |
| `stack<T>` | Último en entrar, primero en salir (LIFO) | `push`, `pop`, `top` |
| `priority_queue<T>` | Extrae por prioridad; la implementación actual devuelve primero el máximo | `push`, `pop`, `top` |
| `deque<T>` | Inserción y eliminación en ambos extremos, además de indexación entera | `push_front`, `push_back`, `pop_front`, `pop_back` |

Por ejemplo, `queue<T>` añade al final y extrae del frente, mientras que `stack<T>` añade y extrae en la cima. Usa `len` para obtener el número actual de elementos.

## Iteración sobre mapas

Un mapa puede iterarse por valor o por entrada clave/valor:

```VeroScript
map<string, int> scores = map<string, int>();
scores["alice"] = 95;

for (int value : scores)
{
	print(value);
}

for (pair<string, int>& entry : scores)
{
	entry.second += 1;
}
```

También puedes iterar sobre `scores.keys()` y acceder a cada valor con `scores[key]`. El orden de un mapa no ordenado no debe utilizarse como lógica del programa.

### Instantáneas y vistas de entrada

`m.entries()` devuelve un `array<pair<K, V>>` de instantáneas de valor. Un `pair<K, V>&` obtenido al iterar `m` directamente es una vista escribible de la entrada del mapa. No uses una referencia a un elemento de `m.entries()` como si fuera una referencia dentro del mapa; modifica el mapa mediante iteración directa de entradas o con `m[key]`.

## `channel`

`channel<T>` es un identificador compartido usado para comunicar tareas concurrentes. La biblioteca estándar `concurrent.vs` proporciona las funciones `channel_send`, `channel_recv` y `channel_close`:

```VeroScript
import "concurrent.vs";

channel<int> values = channel<int>();
std::concurrent::channel_send(values, 42);
int result = std::concurrent::channel_recv(values);
std::concurrent::channel_close(values);
```

Los canales normalmente se utilizan junto con `spawn`, `join` y funciones de tarea. El comportamiento bloqueante, los tipos transferibles y el tiempo de vida de las tareas pertenecen a la referencia del entorno de concurrencia en lugar de la referencia general de contenedores.

Las longitudes y recuentos de elementos de los contenedores, incluido `multiset.count(value)`, devuelven un `int64` no negativo. Los índices de `deque` usan `int64`, mientras que las claves de mapa conservan su tipo de clave declarado. Consulta [Funciones integradas](../standard-library/builtins.md) para ver las reglas de conversión de longitud y rango, y [Concurrencia](../standard-library/concurrent.md) para ver recuentos y capacidades de canales.

<!-- docs-navigation -->

---

[Documentación de usuario](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../../en-US/language-basics/containers.md) · [de-DE](../../de-DE/language-basics/containers.md) · [es-ES](containers.md) · [fr-FR](../../fr-FR/language-basics/containers.md) · [it-IT](../../it-IT/language-basics/containers.md) · [ja-JP](../../ja-JP/language-basics/containers.md) · [ko-KR](../../ko-KR/language-basics/containers.md) · [pt-BR](../../pt-BR/language-basics/containers.md) · [ru-RU](../../ru-RU/language-basics/containers.md) · [zh-CN](../../zh-CN/language-basics/containers.md) · [zh-TW](../../zh-TW/language-basics/containers.md)
