# Reflexión

VeroScript proporciona reflexión en tiempo de ejecución para consultar módulos, tipos, herencia, variables globales, funciones libres, campos, métodos, miembros de enumeración y metadatos de declaración. Las operaciones tipadas también pueden acceder a campos de instancia públicos de script y llamar a métodos públicos declarados en clases o interfaces de script. La reflexión no omite el control de acceso normal.

## Objetos de reflexión

El lenguaje proporciona estos tipos de información públicos:

- `type<T>` describe el propio tipo `T`.
- `field_info<T>` describe un campo de `T`.
- `method_info<T>` describe un método de `T`.
- `enum_member_info<T>` describe un enumerador del tipo de enumeración `T`.
- `module_info` describe la vista del módulo actual.
- `function_info` describe una función libre visible.
- `global_info` describe una variable global de nivel superior visible.

Estos tipos los proporciona el compilador y no requieren importación. Las consultas utilizan un nombre de propietario cualificado y un índice basado en cero. Un índice no válido se informa como un error en tiempo de ejecución.

## Información de tipo

Los miembros públicos de `type<T>` son:

| Miembro | Propósito |
| --- | --- |
| `name` | Nombre corto del tipo. |
| `qualified_name` | Nombre cualificado del tipo, adecuado para construir `field_info<T>` y `method_info<T>`. |
| `kind()` | Devuelve la categoría del tipo. |
| `is_abstract()` | Informa si el tipo es abstracto. |
| `base_count()` / `base_name(i)` | Consulta el número y los nombres de los tipos base directos. |
| `field_count()` | Devuelve el número de campos reflejables. |
| `method_count()` | Devuelve el número de métodos reflejables. |
| `metadata_count()`, `metadata_key(i)`, `metadata_value(i)` | Consulta los metadatos de la declaración del tipo. |
| `has_metadata(key)`, `metadata(key)` | Busca metadatos sin enumerarlos manualmente. |
| `has_annotation(name)` | Comprueba un nombre de anotación; se aceptan tanto `name` como `@name`. |
| `enum_member_count()`, `enum_member_name(i)`, `enum_member_value(i)` | Consulta los miembros de enumeración. |
| `enum_underlying_type()` | Devuelve el tipo subyacente de la enumeración. |
| `is_scoped_enum()` | Informa si la enumeración tiene ámbito (`enum class`). |

Las consultas específicas de enumeración solo tienen sentido para tipos de enumeración. Comprueba `kind()` antes de usarlas.

## Información de campo

Construye una consulta de campo con `field_info<T>(owner, index)`:

```VeroScript
type<Record> info = type<Record>();
field_info<Record> field = field_info<Record>(info.qualified_name, 0);

print(field.name());
print(field.declared_type());
print(field.runtime_type());
print(field.is_static());
print(field.is_mutable());
```

La información de campo proporciona:

| Miembro | Propósito |
| --- | --- |
| `name()` | Nombre del campo. |
| `declared_type()` | Tipo del campo tal como se declaró en el código fuente. |
| `runtime_type()` | Tipo registrado por el entorno de ejecución. |
| `is_static()` | Informa si el campo es estático. |
| `is_mutable()` | Informa si el campo utiliza el modificador contextual `mutable`. |
| `is_declared_on_type()` | Informa si el campo se declara directamente en el tipo consultado. |
| `metadata_count()`, `metadata_key(i)`, `metadata_value(i)` | Consulta los metadatos de la declaración del campo. |
| `has_metadata(key)`, `metadata(key)`, `has_annotation(name)` | Busca metadatos y anotaciones del campo por nombre. |

## Información de método

Construye una consulta de método con `method_info<T>(owner, index)`:

```VeroScript
method_info<Record> method = method_info<Record>(info.qualified_name, 0);

print(method.name());
print(method.return_type());
print(method.parameter_count());
print(method.parameter_type(0));
print(method.parameter_is_ref(0));
print(method.parameter_is_const(0));
```

La información de método proporciona:

| Miembro | Propósito |
| --- | --- |
| `name()` | Nombre del método. |
| `return_type()` | Tipo de retorno. |
| `parameter_count()` | Número de parámetros. |
| `parameter_type(i)` | Tipo base del parámetro `i`. |
| `parameter_name(i)` | Nombre del parámetro `i`. |
| `parameter_is_ref(i)` | Informa si el parámetro `i` es una referencia. |
| `parameter_is_const(i)` | Informa si el parámetro `i` es constante o una referencia de solo lectura. |
| `is_static()` | Informa si el método es estático. |
| `is_virtual()` | Informa si el método es virtual. |
| `is_abstract()` | Informa si el método es abstracto. |
| `is_const()` | Informa si el método miembro es constante. |
| `is_deleted()` | Informa si el método está eliminado con `= delete`. |
| `is_constructor()` / `is_destructor()` | Informa si el método es un constructor o un destructor. |
| `metadata_count()`, `metadata_key(i)`, `metadata_value(i)` | Consulta los metadatos de la declaración del método. |
| `has_metadata(key)`, `metadata(key)`, `has_annotation(name)` | Busca metadatos y anotaciones del método por nombre. |

`parameter_type(i)` devuelve el tipo destino tras eliminar el `&` final (por ejemplo, `C&`, `C const&`, `const C&` y `const C const&` informan `parameter_is_ref(i)` como `true`, `parameter_type(i)` como `C`, `C`, `const C`, `const C`, y `parameter_is_const(i)` como `false`, `true`, `false`, `true`). Ten en cuenta que `parameter_is_const(i)` informa la constancia de la ranura; inspecciona también `parameter_type(i)` para determinar si un destino de clase es de solo lectura.

## Reflexión ejecutable

`set<V>` no puede escribir un campo declarado `const`, ni siquiera a través de un receptor escribible. Para un receptor `const`, solo se puede escribir un campo `mutable`. `get<V>` puede seguir leyendo estos campos.

Después de seleccionar los descriptores de `Counter::value`, `Counter::add` y `Counter::twice` y crear una instancia llamada `counter`, utiliza un tipo de valor o retorno explícito:

```VeroScript
field.set<int>(counter, 10);
int before = field.get<int>(counter);
int after = add.invoke<int>(counter, 5);
int doubled = twice.invoke_static<int>(21);
```

`get<V>` lee un campo de instancia público; `set<V>` lo escribe y actualiza el objeto de estructura o clase original. `invoke<R>` llama a un método de instancia público, incluidos métodos declarados en interfaces, e `invoke_static<R>` llama a un método estático público. Un método de interfaz abstracto se resuelve a la implementación concreta del receptor; los métodos públicos de interfaz con cuerpo también son ejecutables. `R` puede ser `void`. `V` o `R` deben coincidir exactamente con el tipo en tiempo de ejecución del miembro seleccionado. Los argumentos del método son posicionales, se evalúan una vez y se comprueban contra la firma fija del descriptor antes de la invocación. Usa `parameter_count()` y `parameter_type(i)` para distinguir sobrecargas. Los descriptores inválidos, falsificados, obsoletos, ajenos o inaccesibles fallan en tiempo de ejecución. Los miembros privados o protegidos, miembros del anfitrión, campos estáticos, constructores, destructores y métodos eliminados siguen siendo consultables pero no pueden ejecutarse mediante estas API. Los backends AOT de C++, Python y C# actualmente rechazan la reflexión ejecutable en tiempo de compilación. Los paquetes de bytecode de compilaciones de desarrollo anteriores no son compatibles. Recompílalos desde el código fuente con el compilador actual. Consulta el [ejemplo ejecutable completo](../../../../Scripts/examples/reflection_executable.vs).

`invoke` e `invoke_static` admiten parámetros por referencia y retornos por referencia. Pasa argumentos por referencia explícitamente como `&value`; sus tipos deben coincidir exactamente, y las referencias escribibles no pueden vincular almacenamiento de solo lectura. Usa `invoke<int&>(receiver, ...)` o `invoke<const int&>(receiver, ...)` para retornos por referencia, y los mismos argumentos de tipo con `invoke_static`. Las referencias devueltas conservan el alias y la constancia; las lecturas de valor ordinarias las desreferencian. El almacenamiento usa las mismas celdas de referencia gestionadas que las llamadas ordinarias, sin copiar argumentos para simular escritura de vuelta. Todos los argumentos se validan antes de entrar en el método. Los cambios realizados antes de que un método lance una excepción siguen la semántica de llamada ordinaria.

Para pasar una referencia devuelta como otro argumento por referencia, primero vincúlala a una referencia local y después pasa `&alias`.

Los argumentos de objeto también se validan utilizando sus tipos estáticos en el punto de llamada: se aceptan las conversiones ascendentes válidas y los identificadores nulos, mientras que las conversiones descendentes implícitas se rechazan antes de entrar en el cuerpo del método. Usa un `cast<T>` explícito antes de pasar un valor convertido hacia abajo. `set<V>` comprueba la asignabilidad del tipo origen a `V` en tiempo de compilación. Las expresiones `void` no pueden ser argumentos.

`set<V>` aplica la conversión de asignación comprobada ordinaria a su valor, por lo que un valor `int` puede escribirse en un campo `int64` con `set<int64>`. El desbordamiento numérico se rechaza antes de modificar el campo; `V` debe seguir coincidiendo exactamente con el tipo de campo declarado.

Los argumentos de estructura y arreglo fijo pasados por valor se copian en cada evaluación de argumento, antes de que argumentos posteriores puedan modificar el origen. Usar un retorno por referencia para inicializar una variable por valor, pasar un argumento por valor o producir un retorno por valor también copia el valor. Los identificadores de clase e interfaz conservan su semántica ordinaria. Recompila los paquetes de bytecode antiguos desde el código fuente para obtener estas correcciones del compilador.

## Información de módulo, funciones libres, variables globales y miembros de enumeración

`module_info()` expone las declaraciones visibles desde el módulo de entrada. Usa `function_count()`, `global_count()` y `type_count()` como límites, y después construye `function_info(i)` o `global_info(i)`. `type_name(i)` devuelve cada nombre de tipo de script visible. Las declaraciones privadas importadas no se exponen; las declaraciones privadas del módulo de entrada y las declaraciones importadas exportadas permanecen visibles según las reglas normales de importación/exportación.

`function_info` informa el nombre, el nombre de enlace estable, la ruta del módulo, la firma de retorno y parámetros, las banderas de referencia/`const`, las banderas de eliminado/exportado y los metadatos de declaración. `global_info` informa el nombre, el nombre de enlace, la ruta del módulo, los tipos declarado/en ejecución, las banderas `const`/exportado y los metadatos de declaración. Los miembros de datos estáticos siguen siendo campos y no se duplican en `global_info`.

Para una enumeración `E`, construye `enum_member_info<E>(type<E>().qualified_name, i)` para inspeccionar el nombre de un enumerador, su valor completo `int64` y los metadatos de declaración. Esto complementa las consultas compactas de enumeración ya disponibles en `type<E>`.

## Metadatos de declaración

Las declaraciones pueden llevar anotaciones. El lenguaje almacena nombres, claves y valores de anotación, pero no les asigna un significado específico de aplicación:

```VeroScript
@entity(sample)
struct BaseRecord
{
	int id;
};

struct Record : BaseRecord
{
	@data(display)
	mutable string label;

	@call(sample)
	virtual int add(const int& value) const
	{
		return id + value;
	}
};
```

Un anfitrión, editor u otra herramienta puede enumerar esta información mediante `metadata_count()`, `metadata_key(i)` y `metadata_value(i)`, o usar `has_metadata(key)`, `metadata(key)` y `has_annotation(name)` para búsqueda directa. Una clave inexistente devuelve una cadena vacía desde `metadata(key)`; usa `has_metadata(key)` cuando deba distinguirse un valor vacío de una clave inexistente. En este ejemplo `@entity`, `@data` y `@call` son nombres de metadatos consultables, no comportamientos de negocio integrados; un script o una integración de anfitrión puede definir sus propias convenciones.

Las anotaciones en un catálogo de enlaces del anfitrión y la reflexión de script en tiempo de ejecución son dos capas separadas. Un catálogo de enlaces describe las API del anfitrión, mientras que los tipos de información de reflexión consultan el módulo de script compilado actual.

## Ejemplo completo

El siguiente ejemplo consulta herencia, campos, métodos, métodos estáticos, variables globales de nivel superior, miembros de enumeración y metadatos de declaración:

```VeroScript
@setting(primary)
export const int ReflectionVersion = 1;

@utility(sample)
export int echo_value(const int& value)
{
	return value;
}

enum class RecordState
{
	@display(primary)
	Ready,
	Archived
};

struct BaseRecord
{
	int id;

	int read_id() const
	{
		return id;
	}
};

@entity(sample)
struct Record : BaseRecord
{
	@data(display)
	mutable string label;

	@call(sample)
	virtual int add(const int& value) const
	{
		return id + value;
	}

	static int identity(int value)
	{
		return value;
	}
};

int main()
{
	type<Record> info = type<Record>();
	print("{} ({})", info.name, info.kind());
	print("bases={}, fields={}, methods={}",
		info.base_count(), info.field_count(), info.method_count());

	for (int i = 0; i < info.field_count(); i++)
	{
		field_info<Record> field = field_info<Record>(info.qualified_name, i);
		print("field {}: declared={}, runtime={}, static={}",
			field.name(), field.declared_type(), field.runtime_type(), field.is_static());
	}

	for (int i = 0; i < info.method_count(); i++)
	{
		method_info<Record> method = method_info<Record>(info.qualified_name, i);
		print("method {}: returns={}, params={}, static={}, virtual={}",
			method.name(), method.return_type(), method.parameter_count(),
			method.is_static(), method.is_virtual());
	}

	module_info module = module_info();
	print("module={}, functions={}, globals={}, types={}",
		module.path(), module.function_count(), module.global_count(), module.type_count());

	for (int i = 0; i < module.function_count(); i++)
	{
		function_info function_meta = function_info(i);
		print("function {}: returns={}, exported={}",
			function_meta.name(), function_meta.return_type(), function_meta.is_exported());
	}

	for (int i = 0; i < module.global_count(); i++)
	{
		global_info global_meta = global_info(i);
		print("global {}: declared={}, runtime={}, const={}",
			global_meta.name(), global_meta.declared_type(),
			global_meta.runtime_type(), global_meta.is_const());
	}

	type<RecordState> state_type = type<RecordState>();
	enum_member_info<RecordState> state =
		enum_member_info<RecordState>(state_type.qualified_name, 0);
	print("enum member {}={} annotated={}",
		state.name(), state.value(), state.has_annotation("display"));
	return 0;
}
```

Consulta la entrada de reflexión en el [Índice de ejemplos](../examples.md) para ver una versión ejecutable. La API de reflexión es independiente del tipo de retorno del punto de entrada; el ejemplo usa `int main` y devuelve un código de estado de proceso explícito.

## Límites y errores

- La reflexión admite inspección y las operaciones ejecutables tipadas mostradas anteriormente; no proporciona acceso dinámico sin restricciones a miembros arbitrarios.
- `field_count()`, `method_count()` y los recuentos de miembros de enumeración describen la información de tipo en tiempo de ejecución actual; comprueba los límites antes de indexar.
- La falta de información de tipo, los índices no válidos y las consultas no aplicables son errores en tiempo de ejecución. No trates un índice no válido como un resultado vacío.

Para las reglas de tipos subyacentes, consulta [Tipos de datos](data-types.md), [Estructuras](structs.md), [Clases](classes.md) y [Enumeraciones](enums.md). Las descripciones de interfaz del lado del anfitrión se cubren en [Catálogos de enlaces](../../../../../../Extensions/Language/Cpp/Resources/Docs/User/es-ES/bindings.md).

## Reflexión estructurada

<a id="reflection-metadata-contract"></a>

`type<T>`, `field_info`, `method_info`, `module_info`, `function_info`, `global_info` y `enum_member_info` exponen `annotation_count`/`annotation`/`annotations`, `comment_count`/`comment`/`comments`, `documentation`, `comments_available`, `comments_retention`, `declaration` y `source_metadata`. Comprueba los recuentos antes de indexar. `annotation_info` y `annotation_argument_info` exponen `argument_count`/`argument`/`arguments`; el acceso tipado al valor debe coincidir con la clase escalar. `definition()` devuelve información descriptiva registrada; usa `is_valid()` cuando puede no haber ninguna definición registrada.

La disponibilidad de comentarios la selecciona el anfitrión: `Full`, `Documentation` o `NoComments`; `Unavailable` significa que falta la información del código fuente. `NoComments` no elimina las anotaciones ni la documentación registrada por separado. Los objetos de metadatos conservan una instantánea inmutable, por lo que la recarga en caliente no redirige silenciosamente un objeto antiguo. Las consultas de metadatos no omiten las comprobaciones de acceso ni hacen invocable a un miembro privado.

[Anotaciones y metadatos del código fuente](annotations.md)

## Reflexión de tipos anidados

Usa `display_name()`, `is_nested()`, `is_local()`, `declaring_type_name()`, `declaring_function_name()` y `access()` para la propiedad. `access()` devuelve `none` para una declaración fuera de un tipo. `qualified_name` sigue siendo la identidad concreta en tiempo de ejecución; los nombres visibles no son claves de búsqueda.

`nested_type_count()`, `nested_type_name(i)`, `nested_type_parameter_count(i)` y `nested_type_declaration(i)` enumeran las declaraciones de tipo accesibles y de propiedad directa, incluidas las plantillas no materializadas. Los recuentos de parámetros excluyen los parámetros externos capturados. Los alias no son tipos adicionales en tiempo de ejecución. El contexto de acceso queda fijado al crear la consulta. Los nombres locales o privados no se añaden al descubrimiento global.

## Metadatos de plantillas

`module_info.template_declaration_count()` enumera declaraciones abiertas sin instanciarlas. Las consultas indexadas `template_declaration_id/name/kind/owner` identifican cada registro. `template_parameter_count`, `template_own_parameter_count` y `template_enclosing_parameter_count` separan los entornos. Las consultas de parámetros toman `(declaration_index, parameter_index)` y exponen `template_parameter_id/name/kind/value_type/default/is_enclosing`; la lista combinada de parámetros coloca primero los parámetros envolventes.

`type<T>`, `method_info<T>` y `function_info` exponen `template_declaration_id()`, `template_argument_count()` y las consultas indexadas `template_argument_encoding/name/kind/value_type`. Las consultas separadas `template_enclosing_argument_count/encoding/name` describen los argumentos envolventes. Las declaraciones ordinarias tienen identidades vacías y recuentos en cero. Las codificaciones conservan el ancho entero, el signo y la identidad de enumeración; los nombres visibles no son claves de identidad. Las consultas abiertas no crean métodos ejecutables. Los recuentos existentes solo para parámetros de tipo conservan su significado.

<!-- docs-navigation -->

---

[Documentación de usuario](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../../en-US/language-basics/reflection.md) · [de-DE](../../de-DE/language-basics/reflection.md) · [es-ES](reflection.md) · [fr-FR](../../fr-FR/language-basics/reflection.md) · [it-IT](../../it-IT/language-basics/reflection.md) · [ja-JP](../../ja-JP/language-basics/reflection.md) · [ko-KR](../../ko-KR/language-basics/reflection.md) · [pt-BR](../../pt-BR/language-basics/reflection.md) · [ru-RU](../../ru-RU/language-basics/reflection.md) · [zh-CN](../../zh-CN/language-basics/reflection.md) · [zh-TW](../../zh-TW/language-basics/reflection.md)
