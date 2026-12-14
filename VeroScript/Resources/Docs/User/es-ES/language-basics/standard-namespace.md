# El espacio de nombres estándar `std`

VeroScript proporciona un espacio de nombres `std` reservado por el lenguaje para contenedores integrados, tipos utilitarios de valor, tipos de reflexión y funciones públicas del entorno de ejecución. El código nuevo debe usar la escritura cualificada `std::`. Las utilidades de módulo usan espacios de nombres secundarios basados en responsabilidades; las formas planas obsoletas como `std::contains` y `std::read_file` no son alias.

## Reglas de resolución

Usa `std::name` o la forma cualificada desde la raíz `::std::name` (`std.name` es un error en tiempo de compilación). `std::` y `::std::` explícitos se resuelven directamente a la declaración del lenguaje estándar o de la biblioteca estándar y permanecen aislados de tipos o funciones del usuario con el mismo nombre corto: por ejemplo, declarar un `class pair<K, V>` o `class handle<T>` de usuario no secuestra `std::pair<K, V>`, `std::handle<T>` ni `std::shared<T>`. Cuando ninguna declaración de usuario oculta el nombre corto, `pair<K, V>` sin cualificar y `std::pair<K, V>` se refieren al mismo tipo estándar. Los alias no crean una segunda ABI de contenedores ni añaden despacho en tiempo de ejecución. Las funciones de formato son puntos de entrada públicos proporcionados por el compilador; otras funciones de biblioteca estándar en código fuente siguen las reglas ordinarias de importación.

```VeroScript
import "math.vs";

int main()
{
	std::array<int> values = {2, 3, 5};
	std::optional<int> selected = std::optional<int>(values[0]);

	std::print("selected={}, root={}", selected.get(), std::sqrt(81.0));
	return 0;
}
```

Los tipos fundamentales del lenguaje y las funciones directas del entorno de ejecución conservan sus escrituras canónicas sin cualificar: `array<int>` y `std::array<int>`, o `print(...)` y `std::print(...)`, se refieren a la misma capacidad del lenguaje. Las API propiedad de módulos son intencionadamente solo de espacio de nombres; utiliza nombres como `std::algorithm::sort` y `std::strings::contains` después de importar su módulo. Esto no es una capa de reenvío de compatibilidad para nombres antiguos de `std`; las escrituras planas eliminadas de `std` no se resuelven.

`std` está reservado. Un script no puede añadir declaraciones a `std` ni a ninguno de sus espacios de nombres secundarios. Los alias de espacio de nombres tampoco cambian la visibilidad de módulo: un alias a una función de biblioteca estándar en código fuente sigue requiriendo importar el módulo que la proporciona.

## Alias de tipo

La siguiente tabla enumera los alias de tipo públicos. El lado derecho es la identidad existente del tipo de lenguaje o reflexión.

| Escritura `std::` | Nombre canónico |
| --- | --- |
| `string`, `wstring` | `string`, `wstring` |
| `array`, `map`, `multimap` | Contenedores con el mismo nombre |
| `ordered_map`, `ordered_multimap` | Mapas ordenados con el mismo nombre |
| `set`, `multiset`, `ordered_multiset` | Conjuntos con el mismo nombre |
| `queue`, `priority_queue`, `stack`, `deque` | Contenedores de secuencia con el mismo nombre |
| `channel`, `task`, `concurrent::task_group`, `concurrent::mutex`, `concurrent::counting_semaphore` | Tipos de canal, tarea concurrente, mutex y semáforo |
| `pair` | `pair` |
| `optional`, `weak` | Tipos opcional y débil con el mismo nombre |
| `shared`, `handle` | `handle` |
| `delegate`, `multicast_delegate` | `delegate`, `multicast_delegate` |
| `type`, `field_info`, `method_info` | Tipos de información de reflexión |
| `module_info`, `function_info`, `global_info` | Tipos de información de módulo, función y variable global |
| `enum_member_info` | Tipo de información de miembro de enumeración |
| `Equatable<T>`, `Hashable<K>` | Conceptos estándar para comparabilidad `==` y elegibilidad como clave de contenedor |

Los alias solo cambian la escritura en el código fuente. Los argumentos genéricos siguen comprobándose con las reglas de tipo originales, por lo que `std::map<string, int>` sigue siendo un mapa de dos parámetros.

## Escrituras de conversión

Las conversiones integradas siguen siendo globales: usa `cast<T>`, `try_cast<T>`, `const_cast<T>` y la forma entre paréntesis `(T)expression` sin prefijo `std::`. Formas como `std::cast<T>` y `std::try_cast<T>` no son alias documentados. Consulta [Conversiones de tipo](../language-reference/type-conversions.md) para ver su comportamiento y reglas de fallo.

```VeroScript
const int published = 41;
double precise = cast<double>(published);
optional<int> narrowed = try_cast<int>(precise);
```

## Alias de función

### Funciones directas del entorno de ejecución

Estos nombres se refieren a funciones integradas o proporcionadas directamente por el entorno de ejecución:

| Categoría | Funciones |
| --- | --- |
| Salida y formato | `print`, `eprint`, `printf`, `format`, `formatf`, `assert`, `std::console::{write, error, flush, clear, is_interactive}` |
| Longitud y conversión | `len`, `to_string`, `to_wstring`, `to_int`, `to_unsigned`, `to_int64`, `to_uint64`, `to_double`, `to_float` |
| Numéricas | `abs`, `min`, `max` |
| Protocolo de clave de contenedor | `std::hash(k)`, `std::key_equal(a, b)` |
| Utilidades del entorno de ejecución | `range`, `exit` |

Las funciones de tiempo, consola, hilo y entorno utilizan nombres basados en responsabilidades: `std::chrono::now`, `std::chrono::steady_now`, `std::this_thread::sleep`, `std::environment::getenv` y `std::environment::setenv`. No se conservan alias planos correspondientes en `std`:

```VeroScript
int main()
{
	std::print("elapsed={}", std::chrono::now() > 0.0);
	string mode = std::environment::getenv("MODE");
	std::this_thread::sleep(1);
	return 0;
}
```

### Funciones de módulo

Los siguientes nombres son escrituras en el espacio de nombres estándar de funciones exportadas de la biblioteca estándar. Siguen las reglas ordinarias de `import`:

| Módulo | Funciones |
| --- | --- |
| `io.vs` | `std::io::{read_file, write_file, append_file, read_line, pause, read_token, read_string, read_int, read_double, read_bool}` |
| `io.vs` | `std::filesystem::{delete_file, exists, is_file, is_directory, remove_dir, list_dir, mkdir, cwd, chdir}` |
| `string.vs` | `std::strings::{substring, find, last_find, char_code, contains, starts_with, ends_with, trim_left, trim_right, trim, split, join, to_lower, to_upper, replace, repeat, remove_prefix, remove_suffix}` |
| `path.vs` | `std::filesystem::{basename, dirname, join_path, extension, change_extension}` |
| `concurrent.vs` | `std::concurrent::{channel_send, channel_recv, channel_close, send, recv, close, make_channel, try_send, send_for, try_recv, recv_for, is_closed, pending, capacity, spawn, spawn_task, join_task, cancel_task, cancel_requested, when_all, cancel_all, make_mutex, mutex_lock, mutex_try_lock, mutex_lock_for, mutex_unlock, make_semaphore, semaphore_acquire, semaphore_try_acquire, semaphore_acquire_for, semaphore_release, make_synchronized, synchronized_load, synchronized_store, synchronized_exchange, synchronized_fetch_add}` |
| `math.vs` | Nombres numéricos planos: `std::{sqrt, sin, cos, tan, floor, ceil, round, trunc, pow, exp, log, log2, asin, acos, atan2, isfinite, isnan, pi, e, clamp, clamp_int}` |
| `algorithm.vs` | `std::algorithm::{sort, reverse, find_index, count, lower_bound, binary_search, fill, copy, contains, equal, is_sorted, min_index, max_index, rotate, shuffle}` |
| `numeric.vs` | `std::numeric::{accumulate, sum, average}` |
| `random.vs` | `std::random::{make_engine, seed, next_uint, next_bounded_uint, next_int, next_double, next_double_range, next_bool}` |
| `traits.vs` | Consultas y transformaciones de tipos en tiempo de compilación bajo `std::traits::*` (consulta [Rasgos de tipo en tiempo de compilación](../standard-library/traits.md)); independiente de `std::i18n` |

Por ejemplo, `std::sqrt` está disponible en el ejemplo anterior porque importa `math.vs`. Escribir `std::sqrt` por sí solo no carga un módulo de la biblioteca estándar; `std::format` y `std::formatf` son puntos de entrada de formato proporcionados por el compilador y no requieren `string.vs` solo para resolverse.

## Llamadas uniformes de extensión

Una función libre visible puede invocarse con su primer argumento como receptor:

```VeroScript
int grow(Counter& self, int amount)
{
	/* ... */
}

counter.grow(2); // grow(counter, 2)
```

Los miembros reales de script, virtuales, del anfitrión e integrados siempre ganan. Solo cuando ningún miembro real coincide, el compilador intenta la llamada equivalente a la función libre. La inferencia genérica, la resolución de sobrecargas, las importaciones, la visibilidad de paquetes, los valores predeterminados, las conversiones y las reglas `T&`/`const T&` se comparten con las llamadas ordinarias. Un receptor por referencia se vincula implícitamente; si existen ambas formas, se prefiere una sobrecarga compatible con receptor por referencia frente a copiar el receptor. Esta transformación ocurre solo en tiempo de compilación.

`concurrent.vs` utiliza este mecanismo para los canales:

```VeroScript
import "concurrent.vs";

channel<int> messages = channel<int>();
messages.send(42);
int value = messages.recv();
messages.close();
```

## Límites

- Un script no puede declarar `namespace std` ni registrar un tipo o función de usuario bajo el árbol de nombres `std`.
- Los alias `std::` no son importaciones de módulos; los módulos siguen estando controlados por `import`, `export` y las reglas de visibilidad de paquetes.
- No dependas de nombres que comiencen por `__`. Las escrituras `std::` documentadas y las páginas de la biblioteca estándar constituyen la interfaz pública estable.

La tabla completa de alias la mantiene el registro de la biblioteca estándar del entorno de ejecución. Consulta [Espacios de nombres](namespaces.md) para ver las reglas ordinarias de espacios de nombres y la [Referencia de la biblioteca estándar](../standard-library/index.md) para ver las firmas de los módulos.

<!-- docs-navigation -->

---

[Documentación de usuario](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../../en-US/language-basics/standard-namespace.md) · [de-DE](../../de-DE/language-basics/standard-namespace.md) · [es-ES](standard-namespace.md) · [fr-FR](../../fr-FR/language-basics/standard-namespace.md) · [it-IT](../../it-IT/language-basics/standard-namespace.md) · [ja-JP](../../ja-JP/language-basics/standard-namespace.md) · [ko-KR](../../ko-KR/language-basics/standard-namespace.md) · [pt-BR](../../pt-BR/language-basics/standard-namespace.md) · [ru-RU](../../ru-RU/language-basics/standard-namespace.md) · [zh-CN](../../zh-CN/language-basics/standard-namespace.md) · [zh-TW](../../zh-TW/language-basics/standard-namespace.md)
