# 13: Reflexión en tiempo de ejecución

Este tutorial construye un pequeño inspector de tipos para explicar la API de reflexión de VeroScript. La reflexión expone metadatos del sistema de tipos del script actual y operaciones tipadas para campos y métodos públicos de script. Es útil para herramientas, editores y adaptadores de serialización; no convierte miembros arbitrarios en una interfaz dinámica de llamadas por cadena ni elude el control de acceso.

## Paso 1: añadir metadatos a las declaraciones

Las anotaciones pueden adjuntarse a tipos, campos, métodos, funciones libres, variables globales y miembros de enumeraciones:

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

	int score;

	int add_score(int amount)
	{
		score += amount;
		return score;
	}
};
```

El lenguaje almacena los nombres, claves y valores de las anotaciones, pero no interpreta su significado específico de aplicación. Aquí `entity`, `data` y `call` son convenciones de metadatos definidas por el usuario, no palabras clave que generen comportamiento automáticamente.

Los pasos siguientes continúan en el mismo archivo. Conserva esta declaración de `Record` y sustituye o amplía `main` a medida que avanzas.

## Paso 2: obtener información de tipo

`type<Record>` describe el propio tipo `Record`:

```VeroScript
int main()
{
	type<Record> info = type<Record>();
	print("name={}, qualified={}", info.name, info.qualified_name);
	print("kind={}, abstract={}", info.kind(), info.is_abstract());
	print("fields={}, methods={}", info.field_count(), info.method_count());
	return 0;
}
```

`name` es el nombre corto y `qualified_name` es el nombre cualificado. Los objetos de información de campo y método se construyen con ese nombre cualificado y un índice basado en cero, por lo que suele conservarse primero un objeto `type<T>`.

## Paso 3: enumerar campos

Lee cada campo con `field_info<Record>(info.qualified_name, i)`:

```VeroScript
int main()
{
	type<Record> info = type<Record>();

	for (int i = 0; i < info.field_count(); i++)
	{
		field_info<Record> field = field_info<Record>(info.qualified_name, i);
		print("field {}: declared={}, runtime={}, static={}, mutable={}",
			field.name(), field.declared_type(), field.runtime_type(),
			field.is_static(), field.is_mutable());

		for (int j = 0; j < field.metadata_count(); j++)
		{
			print("  metadata {}={}", field.metadata_key(j), field.metadata_value(j));
		}
	}

	return 0;
}
```

La información de campo también indica si un campo está declarado directamente en el tipo actual y si usa el modificador contextual `mutable`. `declared_type()` sirve para mostrar la declaración fuente, mientras que `runtime_type()` muestra el tipo registrado por el tiempo de ejecución.

## Paso 4: enumerar métodos y parámetros

`method_info<T>` proporciona modificadores de método e información de parámetros:

```VeroScript
int main()
{
	type<Record> info = type<Record>();

	for (int i = 0; i < info.method_count(); i++)
	{
		method_info<Record> method = method_info<Record>(info.qualified_name, i);
		print("method {}: returns={}, static={}, virtual={}, const={}",
			method.name(), method.return_type(), method.is_static(),
			method.is_virtual(), method.is_const());

		for (int j = 0; j < method.parameter_count(); j++)
		{
			print("  param {}: name={}, type={}, ref={}, const={}",
				j, method.parameter_name(j), method.parameter_type(j),
				method.parameter_is_ref(j), method.parameter_is_const(j));
		}
	}

	return 0;
}
```

`parameter_type(j)` devuelve el tipo subyacente tras retirar los calificadores de referencia `&` o `const &`. Comprueba `parameter_is_ref(j)` y `parameter_is_const(j)` por separado cuando una herramienta necesite reconstruir la semántica completa del parámetro.

## Paso 5: inspeccionar la superficie del módulo

`module_info` enumera las funciones libres, variables globales de nivel superior y tipos de script visibles desde el módulo de entrada. Construye `function_info(i)` y `global_info(i)` con índices acotados por sus recuentos:

```VeroScript
module_info module = module_info();
print("module={}, globals={}, types={}",
	module.path(), module.global_count(), module.type_count());

for (int i = 0; i < module.function_count(); i++)
{
	function_info function_meta = function_info(i);
	print("{} -> {}", function_meta.name(), function_meta.return_type());
}

for (int i = 0; i < module.global_count(); i++)
{
	global_info global_meta = global_info(i);
	print("global {}: declared={}, const={}",
		global_meta.name(), global_meta.declared_type(), global_meta.is_const());
}
```

Todos los descriptores de declaración proporcionan `has_metadata(key)`, `metadata(key)` y `has_annotation(name)`. Para anotaciones de miembros de enumeraciones, construye `enum_member_info<E>(type<E>().qualified_name, i)`.

Por ejemplo, lee el primer miembro de `RecordState`:

```VeroScript
type<RecordState> state_type = type<RecordState>();
enum_member_info<RecordState> state =
	enum_member_info<RecordState>(state_type.qualified_name, 0);

print("{}={}, annotated={}",
	state.name(), state.value(), state.has_annotation("display"));
```

## Paso 6: gestionar recuentos y errores

Las consultas de reflexión usan recuentos e índices en lugar de devolver un objeto dinámico posiblemente vacío. Comprueba los recuentos de campos, métodos, funciones, globales, tipos o miembros de enum antes de indexar. Los índices fuera de rango, la información de tipo faltante y las consultas no aplicables son errores en tiempo de ejecución.

La reflexión ejecutable tipada se limita a campos públicos de instancia de script y métodos públicos de instancia o estáticos de script. No elude el control de acceso ni proporciona búsqueda e invocación sin restricciones por cadena. Los nombres con la forma `__reflection_*` son símbolos auxiliares internos, no una API de script, y no deben usarse directamente.

## Paso 7: leer, escribir e invocar miembros seleccionados

Selecciona los descriptores por sus metadatos y proporciona después el tipo exacto de campo o retorno a la operación tipada. Los argumentos de método son posicionales:

```VeroScript
int main()
{
	type<Record> info = type<Record>();
	int score_index = -1;
	int add_index = -1;
	int identity_index = -1;
	for (int i = 0; i < info.field_count(); i++)
	{
		field_info<Record> candidate = field_info<Record>(info.qualified_name, i);
		if (candidate.name() == "score")
		{
			score_index = i;
		}
	}
	for (int i = 0; i < info.method_count(); i++)
	{
		method_info<Record> candidate = method_info<Record>(info.qualified_name, i);
		if (candidate.name() == "add_score")
		{
			add_index = i;
		}
		if (candidate.name() == "identity")
		{
			identity_index = i;
		}
	}
	if (score_index < 0 || add_index < 0 || identity_index < 0) return 1;

	field_info<Record> score = field_info<Record>(info.qualified_name, score_index);
	method_info<Record> add = method_info<Record>(info.qualified_name, add_index);
	method_info<Record> identity = method_info<Record>(info.qualified_name, identity_index);
	Record record = Record();
	score.set<int>(record, 10);
	print("score={}", score.get<int>(record));
	print("add_score={}", add.invoke<int>(record, 5));
	print("identity={}", identity.invoke_static<int>(21));
	return 0;
}
```

`get<V>` y `set<V>` operan sobre un campo de instancia; `invoke<R>` llama a un método de instancia e `invoke_static<R>` llama a un método estático. El tipo de valor o retorno del miembro seleccionado debe coincidir exactamente con `V` o `R`. La referencia completa documenta firmas no admitidas y límites específicos de cada backend.

## Ejercicios

1. Añade un método estático a `Record` y localízalo con `is_static()`.
2. Muestra las bases directas de `Record` con `base_count()` y `base_name(i)`.
3. Muestra los miembros de `RecordState` con `enum_member_count()`, `enum_member_name(i)` y `enum_member_value(i)`.
4. Escribe una herramienta que imprima únicamente los campos que tengan metadatos `@data`.

Consulta [Reflexión](../../../../../VeroScript/Resources/Docs/User/es-ES/language-basics/reflection.md) para ver las reglas completas. El ejemplo de inspección es [`examples/reflection.vs`](../../../../../VeroScript/Resources/Scripts/examples/reflection.vs), y las operaciones ejecutables se muestran en [`examples/reflection_executable.vs`](../../../../../VeroScript/Resources/Scripts/examples/reflection_executable.vs). Las descripciones de interfaz del anfitrión y la reflexión de scripts son capas distintas; los catálogos del anfitrión se tratan en [Catálogos de enlaces](../../../../../Extensions/Language/Cpp/Resources/Docs/User/es-ES/bindings.md).

Con esto concluye la ruta principal de tutoriales. Consulta la [referencia de la cadena de herramientas](../../../User/es-ES/toolchain/index.md) o la [referencia de la biblioteca estándar](../../../../../VeroScript/Resources/Docs/User/es-ES/standard-library/index.md) siempre que lo necesites.

<!-- docs-navigation -->

---

[Tutoriales](../index.md)

Idioma: [en-US](../../en-US/advanced/13-reflection.md) · [de-DE](../../de-DE/advanced/13-reflection.md) · [es-ES](13-reflection.md) · [fr-FR](../../fr-FR/advanced/13-reflection.md) · [it-IT](../../it-IT/advanced/13-reflection.md) · [ja-JP](../../ja-JP/advanced/13-reflection.md) · [ko-KR](../../ko-KR/advanced/13-reflection.md) · [pt-BR](../../pt-BR/advanced/13-reflection.md) · [ru-RU](../../ru-RU/advanced/13-reflection.md) · [zh-CN](../../zh-CN/advanced/13-reflection.md) · [zh-TW](../../zh-TW/advanced/13-reflection.md)
