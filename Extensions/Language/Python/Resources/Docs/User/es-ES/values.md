# Valores y contenedores en Python

`Value` es la frontera en Python para un valor de VeroScript explícitamente tipado. Úsalo cuando una API de script requiera un ancho numérico fijo, un tipo de contenedor, un argumento por referencia mutable, un identificador de objeto o un valor que no deba inferirse a partir del tipo de Python en tiempo de ejecución.

Cada `Value` posee su identificador nativo. Las operaciones de sesión y los invocables retenidos también dependen del ciclo de vida de la sesión. Los valores propietarios de objetos del host y sus protocolos siguen siendo utilizables después de que se cierre la sesión de origen; consulta [enlaces del host](host-bindings.md).

## Escalares

```Python
from veroscript import Value

count = Value(4, "int32")
count.value = 5
assert count.value == 5

wide = Value(2.5, "double")
text = Value("hello", "string")
```

Las propiedades `kind`, `type_name` y `value` exponen la representación actual del valor. Usa `clone()` para obtener otro identificador propietario de `Value`. Sigue la semántica de clonación del tiempo de ejecución y no promete una copia profunda. Los tipos numéricos como `int8`, `uint16`, `int64`, `float` y `double` permanecen distintos en la frontera de Interop.

`Value(None)` crea un valor `null` de VeroScript, y asignar `None` a un valor cuyo tipo declarado no sea anulable lanza `TypeError`. Un valor nulo no es lo mismo que un identificador inválido o vacío.

## Contenedores tipados

Las fábricas de contenedores requieren tipos de elementos o de clave/valor. Esto hace que los contenedores vacíos no sean ambiguos y evita la inferencia de tipos en el lado de Python:

```Python
numbers = Value.array("int", [1, 2, 3])
lookup = Value.map("string", "int", {"one": 1})
ordered = Value.map("string", "int", {"first": 1}, ordered=True)
unique = Value.set("int", [1, 1, 2])
pending = Value.queue("string", ["a"])
urgent = Value.priority_queue("int", [3, 1, 2])
history = Value.stack("int", [1, 2])
window = Value.deque("double", [1.0, 2.0])
channel = Value.channel("int")
```

Las fábricas admitidas son `array`, `map`, `set`, `queue`, `priority_queue`, `stack`, `deque` y `channel`. `len`, la iteración, la indexación, `get`, `contains`, `keys`, `values` e `items` exponen un comportamiento de contenedor Python de solo lectura. Las fábricas ordinarias `map` y `set` utilizan semántica de clave única y elemento único; usa el tiempo de ejecución de VeroScript o un enlace del host cuando se necesite un multimapa o un multiconjunto. `to_python()` convierte un valor en datos ordinarios de Python cuando el tipo admite esa conversión.

La iteración sobre mapas y conjuntos devuelve instantáneas propietarias. Los escalares se convierten en valores ordinarios de Python; otros elementos tienen identificadores propietarios independientes de `Value`. El orden de un mapa o conjunto ordinario no está especificado; un mapa ordenado preserva el orden de primera inserción. La superficie de valores actual de Python no proporciona intencionalmente mutación directa sobre elementos de contenedores; muta mediante una función de VeroScript o un callback del host.

Los canales usan `send(value)`, `try_send(value)`, `send_for(value, timeout_ms)`, `receive()`, `try_receive()`, `receive_for(timeout_ms)` y `close_channel()`. `try_send` y `send_for` devuelven `bool`; los métodos de recepción no bloqueantes y temporizados devuelven un valor o `None`. `count` informa del recuento actual de elementos pendientes, `channel_capacity` informa de la capacidad configurada y `channel_closed` indica si el canal está cerrado. Una recepción bloqueante libera el GIL. El tipo de elemento debe ser compatible con el contrato de canales del tiempo de ejecución.

## Referencias mutables

Declara un parámetro del host con `HostParameter`:

```Python
from veroscript import HostParameter, Session, Value

with Session() as session:
	session.register_function(
		"bump",
		lambda value: setattr(value, "value", value.value + 1),
		parameters=(HostParameter("int", by_ref=True),),
	)
	session.load_source("int main() { int x = 4; bump(x); print(x); return 0; }", "ref.vs")
	value = Value(4, "int32")
	session.call("bump", value)
	assert value.value == 5
```

`by_ref=True` marca una referencia mutable del script; `const_ref=True` marca una referencia de solo lectura. Un parámetro no puede establecer ambos indicadores. La escritura de vuelta por referencia sigue el contrato del tiempo de ejecución del núcleo y no se produce tras una llamada fallida ni tras un `exit` explícito.

## Objetos e invocables

`Session.construct` devuelve un `Value` que contiene un objeto de script o del host. `get_field`, `set_field` y `call_method` operan sobre ese valor. Un valor de función de script puede retenerse mientras su sesión propietaria permanezca abierta:

```Python
from veroscript import Session

with Session() as session:
	session.load_source("""
int add(int left, int right) { return left + right; }
function(int, int)->int make_callback() { return add; }
void main() {}
""", "callback.vs")
	function_value = session.call("make_callback")
	with session.retain_callable(function_value) as callback:
		result = callback(20, 22)
		assert result == 42
```

Los invocables retenidos exponen `closed` e `is_valid` para que un host pueda distinguir un contenedor cerrado explícitamente de un invocable cuyo destino de script ya no es válido. Están confinados al hilo creador de forma predeterminada. `weak_this=True` evita retener al receptor cuando el invocable es un método, pero el llamador debe gestionar entonces un receptor expirado según el resultado del tiempo de ejecución.

## Ciclo de vida y errores

Las instancias de `Value` poseen sus identificadores nativos de valor, que se liberan cuando se destruyen los objetos de Python. El gestor de contexto está disponible para sesiones e invocables retenidos; un `Value` no tiene un método público `close()` independiente. Un valor devuelto por una operación de sesión es propiedad del llamador. `TypeMismatchError` indica que el valor de Python o el tipo declarado no coincide con el contrato de valores de VeroScript.

Los valores propietarios de objetos del host en Python retienen sus callbacks de clonación/igualdad/hash mientras permanecen vivos, incluso si los callbacks forman un ciclo de referencias o si se cierra la sesión de origen. La limpieza automática de la sesión en su hilo creador conserva estos protocolos activos. Usa un gestor de contexto de sesión para una limpieza determinista; cierra la sesión en su hilo creador antes de entregar el valor final a otro hilo.

`count`, `channel_capacity` y `channel_closed` son propiedades de solo lectura, sin paréntesis. El siguiente ejemplo completo tiene éxito sin salida.

```Python
from veroscript import Value

channel = Value.channel("int", 1)
assert channel.channel_capacity == 1 and not channel.channel_closed
assert channel.try_send(42)
assert channel.count == 1
assert channel.receive() == 42
channel.close_channel()
assert channel.channel_closed
```

## Numéricos exactos

`RuntimeCapabilities.NUMERICS` identifica el soporte de `bigint`/`rational` de Core. Estos valores siguen siendo instancias opacas de `Value` con `kind == "host_object"`; `NumericKind(value.numeric_kind)` verifica `BIGINT`, `RATIONAL` o `NONE`. Se pasan a scripts y callbacks del host como `Value`, sin conversión automática a enteros ni flotantes de Python.

`session.numerics.bigint(text)`, `rational(text)` y `parse(text, NumericKind.BIGINT)` analizan texto explícito. `to_text(value)` devuelve texto canónico. `convert(value, type_name, exact_float=False)` devuelve un `Value` que conserva el tipo entero fijo, `float` o `double` solicitado; el desbordamiento y una conversión inexacta con `exact_float=True` lanzan un error.

```Python
from veroscript import Backend, NumericKind, Session

with Session(backend=Backend.VM) as session:
	numerics = session.numerics
	integer = numerics.bigint("18446744073709551615")
	assert integer.numeric_kind == NumericKind.BIGINT
	assert numerics.convert(integer, "uint64").value == 18446744073709551615
	assert numerics.to_text(numerics.rational("6/18")) == "1/3"
```

`Session.set_numeric_limits` acepta los argumentos con nombre `max_value_bits`, `max_input_bytes`, `max_output_bytes`, `max_scratch_bytes` y `max_work_units`. Cero selecciona los valores predeterminados finitos de Core. Estos presupuestos de operación no limitan la memoria total del proceso. Las operaciones numéricas de sesión requieren una sesión inactiva en su hilo creador. Dentro de un callback del host usa `current_numerics()` para el contexto activo prestado; sus métodos fallan fuera de un callback activo. Las operaciones numéricas nativas liberan el GIL. La salida de Python AOT independiente no admite `bigint`/`rational`.

## Propiedad de valores dependientes del módulo

Consulta [SDK de Interop — Propiedad de valores dependientes del módulo](../../../../../../../VeroScriptInterop/Resources/Docs/User/es-ES/index.md#value-domain-confinement).

<!-- docs-navigation -->

---

[Documentación de usuario](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../en-US/values.md) · [de-DE](../de-DE/values.md) · [es-ES](values.md) · [fr-FR](../fr-FR/values.md) · [it-IT](../it-IT/values.md) · [ja-JP](../ja-JP/values.md) · [ko-KR](../ko-KR/values.md) · [pt-BR](../pt-BR/values.md) · [ru-RU](../ru-RU/values.md) · [zh-CN](../zh-CN/values.md) · [zh-TW](../zh-TW/values.md)
