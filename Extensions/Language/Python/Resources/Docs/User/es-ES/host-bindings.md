# Enlaces del host en Python

Las instancias propietarias `Value` de objetos del host y sus comprobaciones de subtipo siguen siendo seguras después de que se cierre la `Session` de origen. La búsqueda de tipos utiliza referencias débiles a clases de Python. Los valores con protocolos de clonación/igualdad/hash retienen el grafo de callbacks necesario para usar esos protocolos, incluido como claves de mapas o conjuntos, hasta que se libera el último valor relacionado. Los valores sin estos protocolos no retienen clases no relacionadas ni el grafo de callbacks de la sesión.

Registra las funciones y clases del host antes de cargar código fuente que haga referencia a ellas. El adaptador de Python siempre suministra una firma explícita de VeroScript; las anotaciones de callbacks por sí solas no definen el tipo visible para el script.

## Funciones tipadas

```Python
from veroscript import HostParameter, Session, Value

with Session() as session:
	session.register_function(
		"py_add",
		lambda left, right: left + right,
		return_type="int",
		parameters=("int", "int"),
		documentation="Adds two integers.",
	)

	@session.host_function(
		"py_bump",
		parameters=(HostParameter("int", by_ref=True),),
	)
	def py_bump(value: Value) -> None:
		value.value += 1
```

Los parámetros escalares se convierten a valores ordinarios de Python. Un parámetro `ref` mutable se entrega como `Value`, y asignar su `.value` escribe de vuelta en el script. `HostParameter` también admite nombre y documentación opcionales; `const_ref` expone una referencia de solo lectura.

Los nombres de tipo declarados deben ser nombres válidos de VeroScript/Interop. Usa firmas recursivas de contenedores o funciones cuando sea necesario, por ejemplo `array<int>`, `map<string, int>` o `fn(int)->int` según el contrato de enlaces. Un callback del host debe devolver un valor compatible con su tipo de retorno declarado.

## Clases respaldadas por Python

```Python
class Counter:
	def __init__(self, initial: int) -> None:
		self.value = initial

	def add(self, delta: int) -> int:
		self.value += delta
		return self.value

with Session() as session:
	counter = session.register_class("Counter", Counter)
	counter.constructor(parameters=("int",))
	counter.method("Add", "add", return_type="int", parameters=("int",))
```

`register_class` crea una descripción de clase del host. `HostClass` expone `constructor(...)`, `method(...)`, `static_method(...)`, `property(...)` y `field(...)` para constructores, métodos de instancia/estáticos, descriptores `property` de Python y atributos ordinarios. Los miembros de clases del host usan actualmente firmas descritas explícitamente. Las firmas de funciones y miembros del host pueden usar escalares, objetos del host registrados, `enum<Name>` y escrituras de contenedores anidados como `array<int>` y `map<string,PythonObject>`; los valores no escalares en callbacks se representan mediante `Value`. Los miembros de clases del host aceptan actualmente parámetros por valor, mientras que las funciones libres admiten además parámetros escalares mutables `ref` y parámetros de solo lectura `const_ref`.

`field(...)` expone un atributo de instancia ordinario mediante un getter en vivo y un setter escribible por defecto. Pasa `writable=False` para acceso de solo lectura. `property(...)` está destinado a descriptores `property` de Python y sigue el contrato getter/setter del descriptor.

`register_struct(...)` describe un tipo con semántica de valor respaldado por Python. Registra un callback de clonación con `protocol(...)` siempre que VeroScript pueda copiar el valor; un valor usado como clave de mapa o conjunto también necesita callbacks de igualdad y hash. Usa `register_enum(...)` para una enumeración del host `IntEnum` o `IntFlag`; un `enum.Enum` simple se rechaza. Las plantillas genéricas de clases y estructuras del host se registran con `register_generic_class(...)` o `register_generic_struct(...)` y deben instanciarse explícitamente con `instantiate(...)` antes de cargar código fuente dependiente. Para una clase del host heredable, pasa `inheritable=True` a `register_class(...)` y proporciona una `subclass_factory` mediante `protocol(...)` cuando las subclases de script necesiten crear instancias administradas.

Los objetos del host utilizan conteo de referencias a través del contrato de valores de Interop. El objeto Python permanece enraizado mientras un valor nativo retenga su carga útil del host.

Cuando se usa un tipo base del host registrado en una firma, puede pasarse una instancia administrada de un subtipo compatible registrado a través de la misma frontera de objeto del host. El tiempo de ejecución utiliza la relación de subtipo registrada durante la validación de tipos; no infiere compatibilidad a partir de una clase Python no relacionada.

## Callbacks de serialización y mutación

La serialización externa se registra antes de cargar el código fuente:

```Python
session.register_serializer(
	"Counter",
	1,
	lambda type_name, version, fields: str(fields["value"]).encode(),
	lambda data, version: {"value": int(data)},
)
```

El serializador recibe el nombre de tipo calificado por módulo, la versión de mutación y el mapeo de campos. El deserializador devuelve nombres de campos mapeados a valores escalares de Python u objetos `Value` explícitos. `serialize_object` y `deserialize_object` realizan las operaciones correspondientes sobre una instancia.

`apply_class_defaults(instance)` aplica los valores predeterminados de clase registrados después de crear o cargar un objeto. `set_mutation_callback` observa escrituras de campos y mutaciones de contenedores. Una excepción en el callback se notifica después de que regrese la operación nativa; no revierte una mutación que ya ha ocurrido.

## Metadatos e interceptación de instancias

`register_annotation(...)` registra un vocabulario de anotaciones y sus argumentos permitidos. `register_type_alias(...)` registra un alias de tipo concreto o genérico. Estas declaraciones afectan al contrato del host y a los metadatos de reflexión; no infieren una firma de callback a partir de una anotación de tipo de Python.

Los nombres de anotaciones coinciden exactamente de forma predeterminada. Usa `register_annotation("@GuiWidget", case_sensitive=False)` para ignorar mayúsculas/minúsculas ASCII en las suscripciones de procesadores y en la reflexión de scripts, conservando la escritura del código fuente. Los nombres de argumentos y las claves de metadatos permanecen exactos. Las políticas de nombres que se solapen lanzan `Error` y dejan intacto el registro existente. Este registro no instala un procesador en tiempo de compilación.

`set_instance_call_interceptor(...)` recibe una llamada de instancia resuelta a través de un `InterceptContext`. Devuelve `InterceptResult.UNHANDLED` para usar la implementación normal, llama a `context.proceed()` como máximo una vez y devuelve `InterceptResult.HANDLED` para continuar con ese resultado, o devuelve `(InterceptResult.HANDLED, replacement)` para reemplazar el resultado. Devuelve `InterceptResult.FAILED` cuando la llamada deba fallar. El contexto solo es válido mientras se ejecuta el callback interceptor. El código de confianza del lado del host puede usar `call_method_bypassing_interceptor(...)` cuando deba omitirse la interceptación.

## Límites de enlaces y callbacks

La sesión retiene los callbacks registrados hasta que se cierra. Las excepciones de callbacks se traducen a `CallbackError` y no se propagan a través de la ABI nativa. Los callbacks de script pueden ejecutarse en hilos de trabajo; protege el estado compartido de Python. Un callback de trabajador no debe llamar a métodos de `Session` ni de invocables retenidos confinados al hilo creador. Los tipos genéricos del host deben instanciarse antes de cargar código fuente que los nombre, y las estructuras del host deben proporcionar los protocolos exigidos por su semántica de valor y de clave.

<!-- docs-navigation -->

---

[Documentación de usuario](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../en-US/host-bindings.md) · [de-DE](../de-DE/host-bindings.md) · [es-ES](host-bindings.md) · [fr-FR](../fr-FR/host-bindings.md) · [it-IT](../it-IT/host-bindings.md) · [ja-JP](../ja-JP/host-bindings.md) · [ko-KR](../ko-KR/host-bindings.md) · [pt-BR](../pt-BR/host-bindings.md) · [ru-RU](../ru-RU/host-bindings.md) · [zh-CN](../zh-CN/host-bindings.md) · [zh-TW](../zh-TW/host-bindings.md)
