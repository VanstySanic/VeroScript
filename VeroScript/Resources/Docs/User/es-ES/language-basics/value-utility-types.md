# Tipos utilitarios de valor

VeroScript proporciona un pequeño grupo de tipos genéricos suministrados por el compilador para valores que pueden estar ausentes, observaciones sin propiedad de objetos de clase, cargas útiles compartidas de estructuras y entradas de mapa. Están disponibles sin necesidad de importación. Las escrituras `std::` descritas en [El espacio de nombres `std`](standard-namespace.md) son alias de compatibilidad para los mismos tipos.

## `optional<T>`

`optional<T>` es un tipo de valor que almacena ningún valor o un valor de tipo `T`. Su estado es explícito; un opcional construido por defecto está vacío.

### Construcción y métodos

| Forma | Significado |
| --- | --- |
| `optional<T>()` | Construye un opcional vacío. |
| `optional<T>(value)` | Construye un opcional con valor que contiene `value`. |
| `has_value() const` | Devuelve si hay un valor presente. |
| `get() const` | Devuelve el valor almacenado. Llamarlo estando vacío falla mediante `assert`. |
| `value_or(fallback) const` | Devuelve el valor almacenado o `fallback` cuando está vacío. |
| `reset()` | Deja el opcional vacío. |

```VeroScript
optional<int> score = optional<int>();
print(score.has_value());
print(score.value_or(0));

score = optional<int>(95);
if (score.has_value())
{
	print(score.get());
}

score.reset();
```

Un opcional copia la semántica de valor de `T`. Para una carga útil de estructura, copiar un opcional con valor copia la estructura. Para una carga útil de clase, copia el identificador de clase y por lo tanto conserva la identidad compartida. `reset()` también libera el identificador de clase almacenado, si existe.

`try_cast<T>` devuelve `optional<T>` para una conversión que puede fallar. Comprueba `has_value()` antes de llamar a `get()`; consulta [Conversiones de tipo](../language-reference/type-conversions.md).

## `weak<T>`

`weak<T>` es una observación sin propiedad de un objeto de clase. `T` debe ser una clase de script, una interfaz o un tipo de clase de anfitrión compatible; los tipos primitivos y las estructuras no son destinos válidos. Un valor débil no mantiene vivo a su destino.

### Métodos de referencia débil

| Forma | Significado |
| --- | --- |
| `weak<T>()` | Construye una referencia débil vacía. |
| `weak<T>(target)` | Observa el identificador de clase en `target`. |
| `lock() const` | Devuelve un identificador fuerte `T` cuando el destino sigue vivo, o un identificador nulo en caso contrario. |
| `expired() const` | Devuelve si el destino ya no puede bloquearse. |
| `reset()` | Limpia esta referencia débil. |

```VeroScript
class Session
{
public:
	int id = 0;
};

Session owner = Session();
weak<Session> observer = weak<Session>(owner);

Session locked = observer.lock();
if (locked != nullptr)
{
	print(locked.id);
}
```

Copiar un valor débil crea otra observación débil del mismo destino. Reiniciar una copia no reinicia las demás. Una vez que desaparecen todos los identificadores de clase fuertes, `expired()` pasa a ser verdadero y `lock()` devuelve un identificador nulo. Comprueba siempre el resultado antes de acceder a miembros.

## `shared<T>` / `handle<T>`

`handle<T>` es una clase genérica proporcionada por el compilador con un parámetro de tipo y un campo público llamado `value`. Resulta útil cuando un valor de estructura debe colocarse detrás de una identidad de clase compartida. El constructor predeterminado crea el identificador y construye por defecto `value` para un tipo de valor; para una clase `T`, la carga útil sigue la semántica de identificador de clase y toma por defecto un identificador nulo. `handle<T>(value)` copia la carga útil en un nuevo objeto compartido.

`shared<T>` es la escritura recomendada de `handle<T>`; ambos nombres denotan exactamente el mismo tipo, incluso dentro de contenedores, funciones genéricas y `weak<T>`. `std::shared<T>` y `std::handle<T>` utilizan esa misma identidad. Un `shared<T>()` explícito construye un envoltorio no nulo; asignar `nullptr` limpia un identificador. Para una carga útil de estructura, la construcción copia el valor en el envoltorio, mientras que copiar un identificador compartido conserva la identidad. `weak<shared<T>>` observa el envoltorio; `lock()` devuelve un identificador fuerte a ese mismo objeto o `nullptr` tras expirar. Comprueba el resultado de `lock()` antes de acceder a `.value`. La escritura `shared` es un alias de tipo integrado reservado, no una palabra clave de sintaxis. Al igual que en las reglas genéricas flexibles existentes, un `handle<T>` declarado por el usuario con aridad coincidente suministra el tipo detrás de ambas escrituras.

Con un argumento de carga útil, `auto h = shared(value)` infiere `T`; una llamada sin argumentos requiere un tipo de destino explícito o argumentos de tipo.

La emisión de código fuente tiene límites según el backend: la emisión a C++ admite envoltorios compartidos y referencias débiles. La emisión a C# admite envoltorios compartidos, pero la construcción de carga útil de estructura o genérica abierta requiere un valor explícito, como `shared<Point>(Point())`, y `weak<T>` no está admitido actualmente. La emisión independiente de código fuente a Python no admite envoltorios compartidos ni referencias débiles; el enlace de ejecución de Python admite ambos a través del núcleo. Los ejemplos completos de tiempo de vida se ejecutan en los backends VM, Mixed y JIT.

### Construcción y compartición

```VeroScript
struct Point
{
	int x = 0;
	int y = 0;
};

void bump_x(handle<Point> point)
{
	point.value.x += 1;
}

shared<Point> first = shared<Point>(Point());
handle<Point> second = first;
first.value.x = 10;
bump_x(second);
print(first.value.x);
```

Asignar `first` a `second` copia el identificador de clase, de modo que ambas variables observan y mutan el mismo `value`. Asignar `nullptr` limpia el identificador. Para una estructura `T`, construir `handle<T>(source)` crea una nueva copia de la carga útil; los cambios posteriores en `source` no afectan a esa copia.

`handle<T>` es un envoltorio compartido, no un sustituto general de una clase. Convertir `h.value` desde una estructura a una interfaz empaqueta una copia de valor. Si una interfaz debe exponer identidad mutable compartida, usa una clase que implemente la interfaz.

El ejemplo ejecutable completo está en [examples/handle_struct.vs](../../../../Scripts/examples/handle_struct.vs).

## `pair<T, U>`

`pair<T, U>` es una estructura genérica suministrada por el compilador con dos campos públicos:

| Campo | Tipo |
| --- | --- |
| `first` | `T` |
| `second` | `U` |

Las API de mapas usan `pair` para representar una entrada clave/valor. `m.entries()` devuelve un arreglo de instantáneas de valor `pair<K, V>`:

```VeroScript
map<string, int> scores = map<string, int>();
scores["alice"] = 95;

for (pair<string, int> entry : scores.entries())
{
	print("{} -> {}", entry.first, entry.second);
}
```

Iterar sobre el propio mapa puede exponer una vista de entrada escribible. `pair<K, V>&` escribe directamente en el mapa, mientras que `pair<K, V>` es una copia:

```VeroScript
for (pair<string, int>& entry : scores)
{
	entry.second += 1;
}

for (auto& [key, value] : scores)
{
	value += 1;
}
```

No trates un `pair` devuelto por `entries()` como una referencia a la entrada original del mapa. Para las reglas completas de iteración por rango, consulta [Referencias](references.md) y [Contenedores](containers.md). El ejemplo ejecutable de mapas está en [examples/pair_map.vs](../../../../Scripts/examples/pair_map.vs).

## Nombres y compatibilidad

`optional`, `weak`, `shared` y los tipos de información de reflexión son nombres de tipo integrados estrictamente reservados; un script no puede redeclararlos. `readonly` también sigue reservado únicamente para emitir un diagnóstico de migración tras la eliminación de `readonly<T>`.

`pair<T, U>` y `handle<T>` son tipos genéricos integrados flexibles. El compilador proporciona `pair` con dos parámetros de tipo y `handle` con un parámetro de tipo solo cuando no existe una declaración de usuario con el mismo nombre y aridad genérica. Un `pair` o `handle` no genérico, o una declaración con otra aridad, puede coexistir con la forma genérica flexible correspondiente.

Los alias en el espacio de nombres estándar son `std::optional`, `std::weak`, `std::shared`, `std::handle` y `std::pair`. Estos alias no crean tipos distintos.

## Referencias relacionadas

- [Tipos de datos](data-types.md): tipos integrados, contenedores y envoltorios de solo lectura.
- [Genéricos](generics.md): tipos genéricos definidos por el usuario e integrados flexibles.
- [Conversiones de tipo](../language-reference/type-conversions.md): `cast`, `try_cast`, `const_cast` y resultados de conversión.
- [Contenedores](containers.md): operaciones de mapas e iteración por rango.

Para objetos de script, la destrucción inicia el fin del tiempo de vida de la referencia débil: `lock()` devuelve nulo y `expired()` devuelve verdadero durante o después de la destrucción. Dejar escapar `this` desde un destructor no revive el objeto; cualquier acceso posterior a campos o métodos se rechaza. Las referencias débiles a objetos del anfitrión conservan su contrato de tiempo de vida del anfitrión.

## Reglas de propiedad y `const`

- `shared<T>` y `handle<T>` requieren construcción explícita (`shared<T>(value)` / `handle<T>(...)`).
- `get()` devuelve una referencia real al valor de estructura envuelto, y `handle<T>` / `shared<T>` reenvían llamadas de método directamente a la estructura envuelta.
- El `const` exterior en un valor envoltorio (`const shared<C>`, `const optional<T>`, `const weak<T>`) bloquea la propia ranura del envoltorio (impidiendo reenlazar o llamar a `reset()`), mientras que el `const` interior (`shared<const C>`, `weak<const C>`) hace que la carga útil destino sea de solo lectura a través de ese envoltorio.
- `weak<C>` se amplía a `weak<const C>`, y `reset()` no está permitido en ranuras `const optional<T>` y `const weak<T>`.
- `readonly<T>` se ha eliminado; usa `const` de dos niveles (`const C`, `C const`, `const C const`, `shared<const C>`, `weak<const C>`).

<!-- docs-navigation -->

---

[Documentación de usuario](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../../en-US/language-basics/value-utility-types.md) · [de-DE](../../de-DE/language-basics/value-utility-types.md) · [es-ES](value-utility-types.md) · [fr-FR](../../fr-FR/language-basics/value-utility-types.md) · [it-IT](../../it-IT/language-basics/value-utility-types.md) · [ja-JP](../../ja-JP/language-basics/value-utility-types.md) · [ko-KR](../../ko-KR/language-basics/value-utility-types.md) · [pt-BR](../../pt-BR/language-basics/value-utility-types.md) · [ru-RU](../../ru-RU/language-basics/value-utility-types.md) · [zh-CN](../../zh-CN/language-basics/value-utility-types.md) · [zh-TW](../../zh-TW/language-basics/value-utility-types.md)
