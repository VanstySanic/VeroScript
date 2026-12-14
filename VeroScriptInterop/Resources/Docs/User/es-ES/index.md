# SDK de Interop

## Compatibilidad de estadísticas JIT

Establezca `struct_size` en `sizeof(vs_interop_jit_stats)` antes de llamar a `vs_interop_session_get_last_jit_stats`. Se rechazan los búferes cortos y los tamaños en cero. `native_typed_loop_executions` cuenta las invocaciones de núcleos nativos de bucles tipados, incluidas aquellas que terminan tras notificar un fallo en tiempo de ejecución visible desde el código fuente. No es un contador de éxitos.

`native_leaf_executions`, `native_cfg_executions`, `bridge_executions`, `linear_executions` y `vm_trampoline_executions` cuentan las entradas ejecutables ordinarias reales, incluidas las entradas que salen por error o transferencia de control. Los campos `*_entries` correspondientes cuentan los artefactos compilados. Son contadores de la última ejecución; un acierto en caché tibia puede ejecutarse sin compilar. `scalar_native_fast_path_calls` cuenta las llamadas nativas de ruta rápida del host. Las llamadas directas y las invocaciones de bucles tipados son eventos anidados y no deben sumarse como llamadas a funciones independientes.

La API de C expone estadísticas agregadas. Las instantáneas de diagnóstico opcionales por función, los motivos de respaldo y los tiempos están disponibles actualmente mediante Core/C++; la política JIT de C no habilita esa recopilación.

`VeroScriptInterop` es una ABI de proceso independiente del lenguaje para C, Python, C#, Rust y otros adaptadores. Expone sesiones, valores, llamadas, enlaces y paquetes de VeroScript sin depender de disposiciones de objetos de C++ ni de tipos de la STL. Para la integración directa en C++, comience con [Integración en el host](../../../../../Extensions/Language/Cpp/Resources/Docs/User/es-ES/embedding.md); para un límite entre lenguajes o una biblioteca dinámica estable, use el SDK descrito aquí.

Las firmas de funciones, disposiciones de estructuras, constantes y disponibilidad de características están definidas por el encabezado público distribuido. Esta página explica los contratos y patrones de uso; consulte ese encabezado para ver la lista completa de declaraciones.

## ABI e instalación

El SDK proporciona un encabezado público `VeroScriptInterop.h` válido en C11 y C++17:

```c
#define VS_INTEROP_ABI_VERSION UINT32_C(0x00000102)
```

Esta versión establece la ABI 0.1.2 como línea base completa. Los 16 bits superiores codifican la versión mayor; los 8 bits siguientes codifican la versión menor y los 8 bits inferiores codifican la versión de parche. Los enlaces requieren una coincidencia exacta de versión. Las estructuras de descriptor y salida comienzan con `struct_size`; las revisiones compatibles futuras añaden campos al final. Las vistas de cadenas fijas y los pares clave/valor carecen intencionadamente de `struct_size` porque su disposición está fijada por el encabezado.

El paquete del SDK proporciona la biblioteca en tiempo de ejecución, el encabezado C11 y el objetivo de importación de CMake. Un adaptador no necesita los encabezados C++ de VeroScript ni una ABI de la STL.

```cmake
find_package(VeroScriptInterop CONFIG REQUIRED)
target_link_libraries(MyAdapter PRIVATE VeroScript::VeroScriptInterop)
```

En Windows, despliegue las DLL en tiempo de ejecución del SDK, los recursos de localización y los avisos de licencia en tiempo de ejecución junto a su ejecutable host. Conserve estos archivos al distribuir la aplicación; copiar solo `VeroScriptInterop.dll` omite sus dependencias de despliegue. Obtenga los ejemplos de integración por separado desde la documentación o las referencias de código fuente.

## Modelo de objetos opacos

La interfaz utiliza identificadores opacos. Los adaptadores no deben inspeccionar su disposición ni liberar memoria propiedad del módulo con el asignador del sistema.

| Identificador | Propósito |
| --- | --- |
| `vs_interop_session` | Sesión aislada de carga, compilación, ejecución y llamadas. |
| `vs_interop_value` | Valor escalar, de objeto, contenedor, función u objeto del host de script. |
| `vs_interop_callable` | Invocable de script retenido más allá del callback nativo actual. |
| `vs_interop_call_context` | Lee argumentos de callback nativo, escribe argumentos por referencia y realiza llamadas anidadas locales al callback. |
| `vs_interop_buffer` | Texto de error, bytes de paquete o salida de serialización propiedad del módulo; libérelo con `vs_interop_buffer_destroy`. |
| `vs_interop_package` | Paquete `.vsapp`/`.vslib` validado en memoria. |
| `vs_interop_intercept_context` | Receptor, destino resuelto y argumentos para un interceptor de instancia. |
| `vs_interop_generic_type_context` | Define un tipo de valor genérico concreto del host, sus miembros y protocolos. |
| `vs_interop_external_serialize_context` / `deserialize_context` | Contextos para callbacks externos de serialización y deserialización de objetos. |

El flujo de trabajo mínimo en C consiste en: crear una sesión, aplicar la configuración, cargar código fuente o un archivo, ejecutar, leer diagnósticos y destruir.

```c
#include "VeroScriptInterop.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

static vs_interop_string_view view(const char* text)
{
	vs_interop_string_view result;
	result.data = text;
	result.size = (uint64_t)strlen(text);
	return result;
}

int main(void)
{
	vs_interop_session* session = NULL;
	vs_interop_session_options options = {0};
	options.struct_size = sizeof(options);

	if (vs_interop_session_create(&options, &session) != VS_INTEROP_STATUS_OK)
	{
		return 1;
	}

	const vs_interop_string_view source = view(
		"int main()\n"
		"{\n"
		"\tprint(\"hello\");\n"
		"\treturn 0;\n"
		"}");
	vs_interop_run_result load = {0};
	load.struct_size = sizeof(load);

	const vs_interop_status load_status = vs_interop_session_load_source(
		session,
		source,
		view("main.vs"),
		&load);

	if (load_status != VS_INTEROP_STATUS_OK || !load.success)
	{
		vs_interop_session_destroy(session);
		return 2;
	}

	vs_interop_run_result run = {0};
	run.struct_size = sizeof(run);
	const vs_interop_status run_status = vs_interop_session_run(
		session,
		VS_INTEROP_RUN_SCRIPT,
		&run);

	const int result = run_status == VS_INTEROP_STATUS_OK && run.success ? 0 : 3;
	vs_interop_session_destroy(session);
	return result;
}
```

El script se pasa mediante escape de cadenas de C. Los scripts reales deben seguir la convención del proyecto de sangría con tabulaciones, llaves en sus propias líneas y un punto de entrada `int main`.

## Estado, diagnósticos y semántica de salida

Todas las llamadas devuelven valores `vs_interop_status` explícitos. Entre los estados habituales se incluyen:

| Constante | Significado |
| --- | --- |
| `VS_INTEROP_STATUS_OK` | La llamada se completó. |
| `VS_INTEROP_STATUS_INVALID_ARGUMENT` | Un identificador, puntero, vista de cadena o argumento de matriz no es válido. |
| `VS_INTEROP_STATUS_WRONG_THREAD` | Se infringió una regla de subprocesos de sesión u objeto. |
| `VS_INTEROP_STATUS_ENGINE_ERROR` | Falló la carga o la ejecución. |
| `VS_INTEROP_STATUS_TYPE_MISMATCH` | Un tipo de valor o tipo del host no coincide. |
| `VS_INTEROP_STATUS_CALLBACK_ERROR` | Un callback del host informó de un fallo. |
| `VS_INTEROP_STATUS_UNSUPPORTED` | La compilación actual no proporciona la capacidad. |
| `VS_INTEROP_STATUS_OUT_OF_MEMORY` / `BUFFER_TOO_SMALL` / `INTERNAL_ERROR` | Fallo de recursos, de búfer de salida o interno. |

`vs_interop_run_result` contiene `struct_size`, `success`, `exit_requested`, `exit_code` y `diagnostic_count`:

- `success` informa de una compilación/ejecución normal, no de si `exit_code` es cero;
- un `int main` exitoso puede devolver un código de salida distinto de cero;
- `exit_requested` se establece únicamente mediante un `exit(n)` explícito, incluido `exit(0)`;
- un retorno ordinario de `int main` no establece `exit_requested`;
- en caso de fallo, `exit_code` es un código de error del motor o de la API en lugar de un código de salida normal del script.

Use `vs_interop_session_diagnostic_count` y `vs_interop_session_get_diagnostic` para leer los diagnósticos. Cada diagnóstico tiene `message`, `message_id`, `file_label`, `line` y `column`; los argumentos pueden leerse y formatearse con las funciones de argumentos de diagnóstico y `format_diagnostic`. Las vistas de cadena devueltas tienen el ciclo de vida documentado para la operación de sesión propietaria.

## Localización

Core mantiene la localización de Interop como un único estado de ámbito de proceso, y las propias operaciones de localización son seguras para subprocesos. No es un ajuste independiente en cada `vs_interop_session`. Un cambio de idioma afecta a los diagnósticos formateados por Core después del cambio, incluido `vs_interop_session_format_diagnostic`.

| Función | Propósito |
| --- | --- |
| `vs_interop_locale_set_language` | Selecciona un idioma cargado a partir de una etiqueta BCP 47 canónica o normalizable; devuelve `VS_INTEROP_STATUS_OK` si tiene éxito. |
| `vs_interop_locale_get_language` | Devuelve la etiqueta cultural canónica que realmente coincidió, como `en-US` o `zh-CN`. |
| `vs_interop_locale_translate` | Devuelve texto traducido en UTF-8 propiedad del módulo usando los catálogos cargados del proceso; los mensajes en inglés desconocidos se copian sin cambios. Libérelo con `vs_interop_buffer_destroy`. |
| `vs_interop_locale_get_available_languages` | Devuelve un búfer JSON UTF-8 propiedad del módulo que contiene las etiquetas culturales canónicas cargadas actualmente. |
| `vs_interop_locale_load_catalog_directory` | Valida y reemplaza el árbol completo de localización de ámbito de proceso. |
| `vs_interop_locale_merge_catalog_directory` | Valida un árbol y lo fusiona en los catálogos activos; `override_existing != 0` reemplaza los ID de mensaje existentes. |

El directorio debe usar la estructura `<culture>/<component>.json` descrita en [Localización de diagnósticos](../../../../../VeroScript/Resources/Docs/User/es-ES/localization.md) y debe incluir una línea base `en-US` completa. Cuando falla la validación o carga del catálogo, `load_catalog_directory` y `merge_catalog_directory` devuelven `VS_INTEROP_STATUS_ENGINE_ERROR` y escriben un búfer de error propiedad del módulo en `out_error`; los argumentos no válidos, los fallos de asignación y las excepciones internas usan sus estados correspondientes. Libere el búfer de error y el búfer JSON de idiomas disponibles con `vs_interop_buffer_destroy`. La vista de cadena de `vs_interop_locale_get_language` no es propiedad del adaptador; cópiela cuando deba retenerla.

```c
/* The view(...) helper from the minimal workflow above is reused here. */
int ConfigureLocale(void)
{
	vs_interop_buffer* error = NULL;
	if (vs_interop_locale_load_catalog_directory(
			view("localization"),
			&error) != VS_INTEROP_STATUS_OK)
	{
		if (error != NULL)
		{
			vs_interop_buffer_destroy(error);
		}
		return 1;
	}

	if (vs_interop_locale_set_language(view("zh-CN")) != VS_INTEROP_STATUS_OK)
	{
		return 2;
	}
	return 0;
}
```

`vs_interop_locale_get_available_languages` devuelve una matriz JSON que contiene las etiquetas culturales canónicas cargadas actualmente. Un adaptador debe usar esa matriz devuelta para rellenar un selector de idioma sin volver a explorar el sistema de archivos del host.

Los adaptadores deben comprobar que `vs_interop_get_capabilities()` contiene `VS_INTEROP_CAP_LOCALIZATION` antes de llamar a estas exportaciones opcionales. Los catálogos pueden cargarse antes de crear sesiones o mientras el proceso está en ejecución, pero un host que comparta un proceso entre hilos o sesiones debe definir cuándo se permiten cambios de idioma para que un mismo lote de interfaz de usuario no mezcle idiomas.

## Configuración de sesión

`vs_interop_session_apply_config` acepta `vs_interop_config`:

| Campo | Propósito |
| --- | --- |
| `import_paths` | Rutas ordinarias de búsqueda de módulos. |
| `implicit_import_paths` | Archivos importados implícitamente en cada módulo fuente; esto no edita ni reexporta declaraciones de origen. |
| `script_args` | Argumentos pasados a `main(string[] args)`. |
| `defines` | Macros tipo objeto o definiciones de compilación condicional. |
| `stdlib_search_paths` | Raíces de búsqueda de la biblioteca estándar. |
| `source_overlays` | Anulaciones de ruta/código fuente en memoria. |
| `bytecode_cache_directory`, `use_bytecode_cache` | Ubicación e interruptor de la caché de bytecode. |
| `max_call_depth` | Límite de recursión/profundidad de llamadas por ejecución; `0` usa el valor del entorno o el predeterminado. |
| `max_instructions` | Número máximo de instrucciones de VM por ejecución; `0` significa ilimitado. |
| `timeout_milliseconds` | Límite de tiempo real de ejecución; `0` significa ilimitado. |
| `execution_backend` | `VM = 0`, `Mixed = 1`, `JIT = 2`. |
| `predefined_macros` | Macros tipo función estructuradas con nombre, parámetros, cuerpo, nombre de origen e indicador variádico. |
| `allow_circular_imports` | Indica si se permiten importaciones cíclicas; habilitado de forma predeterminada. |
| `allow_project_wide_access` | Indica si las declaraciones no exportadas pueden compartirse en todo el proyecto; deshabilitado de forma predeterminada. |
| `enable_execution_control` | Instala el token de cancelación cooperativa; una configuración exitosa restablece una solicitud de cancelación previa. |
| `capability_policy_enabled` | Habilita la política de efectos secundarios de la biblioteca estándar. |
| `allowed_script_capabilities` | Máscara de bits de `FILE_READ`, `FILE_WRITE`, `FILE_DELETE`, `ENVIRONMENT_READ`, `ENVIRONMENT_WRITE`, `CONSOLE_INPUT`, `CONSOLE_OUTPUT`, `TASK_SPAWN` y `PROCESS_DIRECTORY_CHANGE`. Se usa solo cuando la política está habilitada. `chdir` necesita tanto `ENVIRONMENT_WRITE` como `PROCESS_DIRECTORY_CHANGE`. |

`max_instructions` y `timeout_milliseconds` son límites cooperativos por ejecución; cero deshabilita el límite correspondiente. Un límite distinto de cero o `enable_execution_control` requiere comprobaciones cooperativas en la VM o en una ruta JIT controlada elegible. El modo Mixed gobernado usa la VM de forma predeterminada; establezca `vs_interop_jit_policy.enable_controlled_mixed` solo después de medir la carga de trabajo objetivo. La selección explícita de JIT es independiente de ese interruptor. Consulte el bit `VS_INTEROP_JIT_CAP_CONTROLLED_EXECUTION` del backend seleccionado y el contador `controlled_native_executions` de la última ejecución; las entradas no admitidas o preferidas por la VM mantienen el respaldo gobernado de la VM. `vs_interop_session_request_cancel` es seguro para subprocesos y solicita la cancelación de una sesión con control de ejecución habilitado. Devuelve `VS_INTEROP_STATUS_INVALID_ARGUMENT` cuando el control de ejecución no está habilitado y no finaliza forzosamente un callback nativo ya en curso. Mantenga la sesión viva hasta que la solicitud retorne.

Cuando `capability_policy_enabled` es distinto de cero, solo se conceden a las funciones integradas de la biblioteca estándar los bits de `allowed_script_capabilities`. Los callbacks del host quedan fuera de esta política y deben aplicar su propia autorización. Compruebe `VS_INTEROP_CAP_EXECUTION_GOVERNANCE` antes de depender de estas características opcionales de gobernanza.

`vs_interop_jit_policy` controla los umbrales de frecuencia del backend mixto, el máximo de intentos de compilación, la capacidad de caché y el presupuesto de compilación anticipada. `vs_interop_session_get_last_jit_stats` devuelve los contadores más recientes de compilación, caché, despacho, respaldo, omisión por presupuesto, ruta rápida y `direct_native_calls`. `direct_native_calls` cuenta las llamadas JIT con ámbito de generación que alcanzaron otra entrada nativa sin pasar por el puente de valores de la VM.

### Caché reutilizable de código de sesión

Compruebe primero `VS_INTEROP_CAP_SESSION_JIT_CACHE`. Esta capacidad opcional expone `vs_interop_jit_cache_limits` y `vs_interop_jit_cache_stats`, junto con las funciones de sesión para establecer/obtener límites y obtener estadísticas. Inicialice `struct_size` para cada estructura extensible suministrada o recibida. Los límites predeterminados son 8 MiB de código nativo y 32 MiB de carga útil retenida total; un límite en cero deshabilita la retención para ese recurso. Esta caché es independiente de la caché de bytecode y retiene código compilado para llamadas elegibles ordinarias de Run, EvalOnce y funciones. Sus estadísticas son valores acumulados consolidados del contexto, no mediciones de memoria en vivo ni de todo el proceso. La reconfiguración o una invalidación del contexto borra el código retenido, mientras que un límite de recursos recurre de forma segura a la ejecución en VM sin cambiar la semántica del script.

Para la reutilización, `vs_interop_jit_policy.reuse_session_code` debe ser distinto de cero (valor predeterminado). Un presupuesto de política en cero para `max_compile_attempts` o `max_cached_entries` significa ilimitado para ese contador; los límites de retención de código nativo y carga útil siguen aplicándose.

La elegibilidad requiere un backend efectivo distinto de VM y una revisión de enlace estable. Las sesiones persistentes y de recarga en caliente pueden reutilizar código vinculado a la generación. Los cambios en los enlaces nativos, interceptores de instancia o callbacks de mutación invalidan el código retenido. La depuración, la inicialización retenida y la limpieza acotada usan la VM. La ejecución gobernada puede retener código controlado compatible y su identidad de gobernanza entre llamadas; no restablece la cuota de compilación del contexto.

### Macros públicas y paquetes

`defines` y `predefined_macros` inicializan cada módulo fuente. `#define` es privado; `#export define` publica la definición final del módulo (la escritura heredada `#define_export` se rechaza en tiempo de compilación en 0.8.1). Un `import` explícito activa las macros públicas después de su cadena de ruta; `export import` y `#include` también las reexportan. `implicit_import_paths` expone únicamente declaraciones. Estas reglas también se aplican a `source_overlays`. Las macros públicas tipo función se expanden en el entorno del llamador y no capturan macros auxiliares privadas. Diferentes orígenes con el mismo nombre de macro entran en conflicto; use `#undef` antes de reemplazar una. Un cierre de dependencias fuente cíclico que contenga cualquier `#export define`, incluida una directiva inactiva, se rechaza independientemente de `allow_circular_imports`.

Los paquetes de biblioteca compilados mediante la ABI C conservan las macros públicas con cualquier valor de `strip_debug_info`. Las exportaciones condicionales se fijan en tiempo de compilación; las definiciones del consumidor no las reevalúan. Los paquetes de aplicación no llevan macros públicas. El bytecode usa un identificador `VSBC` fijo y una versión de formato separada que debe coincidir exactamente al cargar; recompile desde el código fuente los paquetes y cachés que contengan `VRS\0` / `VRS\1` / `VRS\2` / `VRS\3` / `VRS\4`. La ABI C pública sigue siendo 0.1.2. Recompile los backends JIT independientes contra el Core actual; las huellas o disposiciones de encabezado incompatibles se rechazan durante la carga.

## Tipos y valores

`vs_interop_value_create_array` canoniza el tipo de elemento y comprueba cada valor. Una ranura de objeto acepta un objeto derivado de script que implemente su clase base o interfaz declarada, usando los metadatos de módulo propios del valor de origen. Las declaraciones de contenedores siguen siendo invariantes: esto no hace que `array<Derived>` sea asignable a `array<Base>` ni añade conversiones numéricas o de contenedores implícitas.

`vs_interop_native_type_desc` describe recursivamente los tipos de retorno, los parámetros y los argumentos de tipo de contenedor para funciones y miembros del host. Los tipos nativos públicos incluyen:

| Categoría | Identificadores de tipo |
| --- | --- |
| Escalares | `VOID`, `BOOL`, `INT32`, `UINT32`, `INT64`, `UINT64`, `FLOAT`, `DOUBLE`, `INT8`, `UINT8`, `INT16`, `UINT16`, `STRING`. |
| Host y enumeración | `HOST_OBJECT`, `ENUM`; el campo de nombre lleva un tipo del host, un nombre de enumeración o una firma de función. |
| Contenedores | `ARRAY`, `MAP`, `SET`, `QUEUE`, `STACK`, `ORDERED_MAP`, `DEQUE`, `CHANNEL`, `MULTI_MAP`, `ORDERED_MULTI_MAP`, `PRIORITY_QUEUE`, `MULTI_SET`, `ORDERED_MULTI_SET`. |
| Invocable | `FUNCTION`. |

`vs_interop_value_kind` distingue además `OBJECT`, `NATIVE_ARRAY`, `WSTRING`, `FUNCTION` y `HOST_OBJECT`. Los valores numéricos de ancho fijo son tipos distintos: `FLOAT` es binary32, `DOUBLE` es binary64, y un adaptador no debe colapsar `INT8`/`UINT8`/`INT16`/`UINT16` en `INT32` ni en un `int` sin signo de C.

Use las funciones emparejadas `vs_interop_value_set_*`/`get_*` para los escalares. El texto UTF-8 utiliza `vs_interop_string_view` delimitado por longitud; las cadenas anchas utilizan unidades de código UTF-16 más una longitud explícita. Los valores pueden crearse, clonarse, restablecerse y destruirse. `clone` copia la semántica de referencia del envoltorio de valor; no realiza automáticamente una copia profunda de la carga útil de un contenedor u objeto. Use `vs_interop_value_assign(destination, source)` para copiar un valor completo en tiempo de ejecución en un destino escribible conservando la semántica de identidad de contenedores y objetos. La operación rechaza destinos prestados de solo lectura.

Las matrices, colas, pilas, colas dobles, mapas, conjuntos y canales disponen de operaciones dedicadas de creación, recuento, lectura, comprobación de pertenencia, envío, recepción y cierre. Las claves de mapas y conjuntos admiten los tipos de clave del lenguaje, incluidos los enteros y cadenas admitidos, enumeraciones con ámbito, valores del host y objetos de clase de script. Los objetos de script se comparan por identidad. Un objeto derivado puede usarse con su clase base de script como tipo de clave declarado. Los valores del host usan identidad de forma predeterminada o un protocolo de igualdad y hash registrado. Una clave de mapa ausente devuelve éxito con `out_found == 0` y conserva el valor de salida. Para los contenedores con claves de estructura de script, C Interop admite `count` y enumeración, mientras que la búsqueda por clave (`vs_interop_value_map_get`, `vs_interop_value_set_contains`) y la creación desde C (`vs_interop_value_create_map*`, `vs_interop_value_create_set*`) devuelven explícitamente `VS_INTEROP_STATUS_UNSUPPORTED`. Recibir desde un canal abierto puede bloquear. Cerrar un canal despierta a los hilos en espera.

## Tipos de valor en la ABI

La ABI 0.1.2 incluye los tipos de valor `NULL`, `MULTI_MAP`, `ORDERED_MULTI_MAP`, `PRIORITY_QUEUE`, `MULTI_SET` y `ORDERED_MULTI_SET`. Use `vs_interop_value_set_null` y `vs_interop_value_is_null` para el `null` de script; `null` es un tipo de valor real, no un identificador no válido. Las llamadas nativas tipadas pueden normalizar un valor de objeto del host nulo a la referencia de host anulable declarada.

`vs_interop_value_create_sequence` acepta `PRIORITY_QUEUE` además de matrices, colas, pilas y colas dobles. Su entrada tiene un orden de inserción arbitrario y la VM la normaliza según la semántica de cola de prioridad. Use `vs_interop_value_create_map_kind` para variantes ordinarias y multimapa; los multimapas conservan cada asociación clave/valor repetida, mientras que los mapas ordinarios reemplazan una clave duplicada. Use `vs_interop_value_create_set_kind` para variantes ordinarias y multiconjunto; los multiconjuntos conservan los elementos duplicados.

`vs_interop_value_set_host_object_ex` añade un callback opcional `vs_interop_host_object_is_type`. El callback informa si una carga útil es compatible con un tipo del host esperado durante la validación de sobrecargas o tipos. No debe lanzar excepciones, retener la vista prestada del nombre de tipo ni cruzar el límite de la ABI con una excepción. El constructor de objeto del host heredado es equivalente a la forma extendida sin callback de subtipo.

## Enlaces nativos y llamadas

Los adaptadores pueden registrar:

- `vs_interop_session_register_native` para una función nativa compacta;
- `vs_interop_session_register_host_function` para tipos de retorno estructurados, parámetros, documentación, nombres de parámetros, anotaciones y metadatos genéricos;
- `vs_interop_session_register_host_type`, `vs_interop_session_register_host_member` y `vs_interop_session_register_host_protocol` para enumeraciones, estructuras, clases, constructores, métodos, propiedades, campos, miembros estáticos, operadores, clonación, igualdad, hash y fábricas de subclases.

Los indicadores de parámetro son indicadores de bits: `VS_INTEROP_PARAM_REF = 0x01` y `VS_INTEROP_PARAM_CONST_REF = 0x02`. `const ref` debe incluir el bit de referencia. Los callbacks del host pueden leer argumentos, acceder a argumentos mutables, obtener `host_this` y la generación del programa, y realizar invocaciones locales al callback de una función de script o de un invocable retenido mediante `vs_interop_call_context`.

Las llamadas a funciones de script, métodos, constructores, campos y variables globales utilizan:

| Capacidad | Funciones representativas |
| --- | --- |
| Funciones libres y métodos | `vs_interop_session_call_function`, `vs_interop_session_call_method`. |
| Omisión del interceptor | `vs_interop_session_call_method_bypassing_interceptor`. |
| Consultas | `vs_interop_session_has_function`, `vs_interop_session_has_method`. |
| Objetos y miembros | `vs_interop_session_construct_object`, `vs_interop_session_get_field`, `vs_interop_session_set_field`, `vs_interop_session_get_global`, `vs_interop_session_set_global`. |
| Invocables retenidos | `vs_interop_session_retain_callable`, `vs_interop_callable_invoke`, `vs_interop_callable_destroy`, `vs_interop_callable_is_valid`. |

Los identificadores de argumento deben ser escribibles porque las llamadas exitosas confirman los valores finales `ref`/`out` de vuelta en esos identificadores. Los argumentos por valor y `const ref` no se escriben de vuelta. Los argumentos se validan antes de que el script se ejecute, de modo que los argumentos no válidos no pueden fallar después de producir efectos secundarios en el script. Un valor de solo lectura prestado de un contexto de callback nativo debe clonarse antes de retenerlo o pasarlo a una llamada anidada.

## Reflexión, interceptación y puntos de extensión

Las sesiones pueden exportar dos vistas JSON:

- `vs_interop_session_export_bindings_json` contiene funciones, tipos del host, miembros, metadatos de contenedores, indicadores de parámetro, nombres de parámetros, documentación y anotaciones para adaptadores de IDE, LSP y comprobación estática;
- `vs_interop_session_export_reflection_json` contiene tipos del módulo cargado, campos, métodos, variables globales y metadatos de declaración para herramientas en tiempo de ejecución.

Un vocabulario de anotaciones describe nombres y argumentos admitidos; las instancias de anotación describen qué declaraciones llevan realmente esas anotaciones. Son conceptos de datos separados.

La sesión también puede registrar:

- `vs_interop_session_set_instance_call_interceptor`, que devuelve `UNHANDLED`, `HANDLED` o `FAILED`; `proceed` usa el destino y la sobrecarga ya resueltos;
- `vs_interop_session_set_mutation_callback` para escrituras de campos, adiciones, eliminaciones, asignaciones y vaciados de contenedores, con tipo de objeto, campo, valor y generación de mutación;
- `vs_interop_session_apply_class_defaults` para valores predeterminados de clase proporcionados por el host;
- `vs_interop_session_register_generic_host_type_template` y `vs_interop_session_instantiate_generic_host_type` para tipos de valor del host creados síncronamente por callback;
- `vs_interop_session_register_type_alias` para alias transparentes del host;
- `vs_interop_session_register_external_serializer`, `vs_interop_session_serialize_object`, `vs_interop_session_deserialize_object` y `vs_interop_session_enumerate_object_references` para codificación externa, decodificación y recorrido recursivo de referencias.

Un deserializador externo puede añadir asignaciones de campos con nombre a una transacción temporal, pero no puede acceder directamente al almacenamiento de objetos de script. Los metadatos desconocidos de paquetes del host se conservan byte a byte.

## Paquetes y recarga en caliente

<a id="package-container-format"></a>

Un `.vslib` es una imagen de biblioteca de Core. Una imagen de aplicación de Core sin procesar es la carga útil compilada dentro de un contenedor ZIP `.vsapp` estándar. Con el soporte de Application habilitado, las API de bytes de paquete también aceptan ZIP de aplicación ordinarios y las compilaciones de aplicación devuelven contenedores ZIP; sin él, las compilaciones de aplicación devuelven imágenes de Core sin procesar. Para opciones explícitas de entorno de host, firma o protección, use la API de carga de Application. Los bytes canónicos firmados del paquete son los bytes del contenedor original para un contenedor de aplicación retenido, o los bytes canónicos de Core para una imagen sin procesar. El análisis no establece confianza en el publicador.

Interop puede leer, validar, compilar y ejecutar paquetes `.vsapp` y `.vslib` en memoria:

- `vs_interop_package_read` realiza la validación central de formato, versión y estructura;
- `vs_interop_package_get_kind`, `vs_interop_package_get_name`, `vs_interop_package_get_version`, `vs_interop_package_metadata_count` y `vs_interop_package_get_metadata` leen la información del paquete;
- `vs_interop_package_get_canonical_signed_bytes` devuelve bytes prestados estables entre plataformas; el host debe verificar las firmas antes de cruzar un límite de confianza;
- `vs_interop_session_load_package` carga un paquete de aplicación o biblioteca;
- `vs_interop_session_reload_package` recarga de forma transaccional y consume el módulo solo en caso de éxito;
- `vs_interop_session_build_package_file` compila bytes de paquete en memoria.

Los paquetes y las cachés de bytecode producidos por la disposición de desarrollo anterior utilizan un número mágico de bytecode más antiguo. Recompílelos desde el código fuente antes de cargarlos con el entorno de ejecución actual; `vs_interop_package_read` rechaza la disposición anterior.

Habilite la recarga en caliente desde código fuente con `vs_interop_session_set_hot_reload_enabled`. `vs_interop_session_reload` y `vs_interop_session_reload_package` pueden preparar un reemplazo para su inicialización en la siguiente ejecución. Si `VS_INTEROP_CAP_RELOAD_STATUS` está establecido, inicialice `vs_interop_reload_status.struct_size` y consulte `vs_interop_session_get_reload_status` en el hilo creador. `PENDING` significa que el candidato está preparado y la generación anterior sigue confirmada. `ROLLED_BACK` restaura la generación anterior. `APPLIED_WITH_ERRORS` mantiene el candidato confirmado tras un error posterior de ejecución o limpieza. `RESET_REQUIRED` requiere borrar la sesión y volver a cargar el programa. Si `vs_interop_session_clear` informa de una reversión sin resolver, destruya y vuelva a crear la sesión. Use `operation_id` para correlacionar instantáneas a lo largo de la consolidación.

Las variables globales compatibles, los campos y la identidad de los objetos pueden migrar. Los cambios de tipo incompatibles, los canales activos y las clausuras con captura pueden impedir la migración. Libere los valores C propios vinculados al módulo actual antes de reemplazarlo. Los efectos secundarios nativos quedan fuera de la transacción de script.

## Hilos, préstamo y destrucción

Los adaptadores deben observar estos límites:

- la creación de sesiones, las API ordinarias de sesión y la destrucción final están confinadas al hilo creador;
- la destrucción en un hilo incorrecto devuelve `VS_INTEROP_STATUS_WRONG_THREAD` sin consumir el identificador;
- un invocable retenido con `owner_thread_only == 0` puede invocarse desde otro hilo únicamente cuando el host serializa todos los accesos a la sesión; la sesión en sí sigue sin ser segura para subprocesos;
- los callbacks desencadenados por la ejecución de scripts pueden originarse en hilos de trabajo de la VM y pueden solaparse, por lo que los entornos de ejecución externos deben adquirir su propio bloqueo y sincronizar el estado compartido;
- los contextos de callback, vistas de cadenas, vistas de elementos de contenedor y argumentos de metadatos del host se prestan durante el ciclo de vida documentado del callback o la operación; copie cadenas o clone valores antes de retenerlos;
- las cadenas, bytes y vistas propiedad del módulo no deben ser liberados por el adaptador; los objetos `vs_interop_buffer` propiedad del módulo se liberan únicamente con `vs_interop_buffer_destroy`;
- los callbacks externos no deben desenrollar excepciones a través de la ABI C; almacene el error en el contexto y devuelva `VS_INTEROP_CALLBACK_ERROR`;
- los ciclos de vida de valores, objetos y contenedores siguen la semántica de referencia de VeroScript; copiar una estructura C no es una operación de copia profunda.

## Negociación de capacidades y compatibilidad

`vs_interop_get_capabilities()` informa bits de capacidad opcionales para paquetes, recarga en caliente, enlaces del host, JSON de enlaces, JSON de reflexión, interceptación de instancias, callbacks de mutación, valores de contenedor, invocables retenidos, tipos genéricos del host, serialización externa, diagnósticos JIT, localización, primitivos numéricos distintos, enumeración de contenedores, gobernanza de ejecución, caché reutilizable de código de sesión, selección explícita de backend e inicialización de un solo uso. Compruebe primero la ABI y después las capacidades antes de llamar a exportaciones opcionales. El descubrimiento de capacidades no cambia `VS_INTEROP_ABI_VERSION`.

`vs_interop_get_capabilities()` anuncia características de la API del proceso, incluida `VS_INTEROP_CAP_JIT_BACKEND_SELECTION`. Su resultado global no establece `VS_INTEROP_CAP_NATIVE_JIT` ni `VS_INTEROP_CAP_NATIVE_TYPED_LOOPS`: no hay ningún backend implícito. Consulte `vs_interop_session_get_jit_backend_info` e inspeccione `native_code`, `VS_INTEROP_JIT_CAP_NATIVE_CODE` y `VS_INTEROP_JIT_CAP_NATIVE_TYPED_LOOPS` para el backend seleccionado en la sesión. La cadena de plataforma del host no establece capacidad nativa. La estructura `vs_interop_jit_stats` actual incluye `cost_model_vm_fallbacks` y `native_typed_loop_executions`.

Las reglas de compatibilidad no cambian las firmas existentes, los valores de enumeración ni las disposiciones de estructuras publicadas. Los nuevos campos de estructura se añaden al final y se protegen con `struct_size`. Los adaptadores pueden registrar `vs_interop_get_runtime_version` y `vs_interop_get_host_platform` para diagnósticos en lugar de codificar de forma fija disposiciones de plataforma.

El SDK no prescribe políticas de Python, C#, Rust, Unreal o AOT y no incluye esos entornos de ejecución. Depende de la superficie de integración pública `VeroScriptCpp` sin modificar el núcleo del lenguaje. Para puntos de entrada en memoria seguros para el navegador, consulte [SDK de WebAssembly/WASM](../../../../../Extensions/Platform/WebAssembly/Resources/Docs/User/es-ES/index.md). Para el formato del catálogo de enlaces a nivel de campo, consulte [Enlaces del host](../../../../../Extensions/Language/Cpp/Resources/Docs/User/es-ES/bindings.md).

## Modos de ejecución

`VS_INTEROP_RUN_EVAL` conserva la semántica de evaluación incremental. `VS_INTEROP_RUN_EVAL_ONCE`, anunciado por `VS_INTEROP_CAP_EVAL_ONCE`, ejecuta el inicializador del módulo una vez sin invocar `main` y permite que el backend JIT seleccionado ejecute la inicialización. `VS_INTEROP_RUN_SCRIPT` invoca además `main`. Establezca la política de ejecución por separado; sin un backend seleccionado, Mixed usa la VM y JIT forzado falla antes de la ejecución.

En una sesión ordinaria, cada ejecución inicializa un estado nuevo; EvalOnce no hace que las ejecuciones posteriores omitan la inicialización. Las sesiones de recarga en caliente retienen las variables globales inicializadas. La inicialización retenida usa la VM. Las ejecuciones elegibles usan el backend seleccionado.

## Selección explícita de JIT

La política de ejecución y la selección de backend son independientes. Sin un entorno de módulos instalado, Runtime no proporciona ningún módulo predeterminado: mixed usa la VM sin un backend seleccionado; jit forzado falla antes de la ejecución. Seleccione un archivo o directorio de biblioteca compatible instalado de forma independiente con `vs_interop_session_set_jit_backend` mientras la sesión esté inactiva en su hilo propietario. `vs_interop_session_set_jit_backend(session, (vs_interop_string_view){NULL, 0})` deshabilita la selección. Un reemplazo fallido conserva el backend anterior. Use `vs_interop_session_get_jit_backend` / `vs_interop_session_get_jit_backend_info` para conocer la identidad real seleccionada y las capacidades nativas; `backend-services` por sí solo es el contrato de servicio de Core. La depuración, la inicialización retenida y la limpieza acotada usan la VM. El modo Mixed gobernado usa la VM de forma predeterminada a menos que se habilite `enable_controlled_mixed`; JIT explícito es independiente de ese interruptor. Las entradas controladas elegibles pueden usar JIT, mientras que las entradas no admitidas o preferidas por la VM recurren a la VM manteniendo las comprobaciones. El descubrimiento de archivos/directorios y las reglas de la ABI se describen en la guía de JIT.

Inicialice el `struct_size` de la estructura de información antes de consultar. Sus vistas de texto se prestan de la fábrica seleccionada; cópielas antes de cambiar la selección de backend o destruir la sesión.

[JIT](../../../../../Modules/Execution/VeroScriptAsmJit/Resources/Docs/User/es-ES/index.md)

## Memoria administrada

API del host: `vs_interop_memory_*` / `vs_interop_session_set_memory_limits`. Consulte la referencia de [`std::memory`](../../../../../VeroScript/Resources/Docs/User/es-ES/standard-library/memory.md) para propiedad, cuotas, caducidad de vistas y concesiones.

Descubra esta extensión aditiva con `VS_INTEROP_CAP_MEMORY`; las disposiciones existentes y la versión de la ABI permanecen sin cambios. Proporcione exactamente un contexto: una `session` inactiva en el hilo propietario, o `call` durante su callback nativo. La reentrada en la sesión devuelve `BUSY`; las operaciones de callback usan las comprobaciones de gobernanza de la VM activa. Inicialice `struct_size` para límites, estadísticas y concesiones. Las cuotas en cero son ilimitadas. Aplicar configuración, Run y Clear conservan la contabilidad de las regiones retenidas por el host.

`from_array` requiere elementos `uint8`; `to_array` y `clone` de memoria copian bytes de forma independiente. Las consultas de dirección requieren `VS_INTEROP_SCRIPT_CAP_MEMORY_ADDRESS` cuando la política está habilitada; los ID de objeto y el acceso acotado a bytes no lo requieren. Una concesión de escritura excluye el acceso concurrente a bytes; todas las concesiones impiden el cambio de tamaño y la invalidación, y una concesión de lectura excluye la mutación de bytes. Sincronice el trabajo nativo antes de liberar el token exactamente una vez. La liberación es segura para subprocesos y sigue siendo válida tras la destrucción de la sesión. El registro externo exitoso adopta a `owner`; su callback se ejecuta una vez en el último hilo que libera. En caso de fallo, el host conserva la responsabilidad sobre el propietario. Mantenga vivos el código de su callback y los datos de usuario hasta la liberación final.

## Anotaciones de compilación y gravedad de diagnóstico

Compruebe `VS_INTEROP_COMPILE_CAP_ANNOTATION_PROCESSING` mediante `vs_interop_get_compile_capabilities()`. Los hosts nativos de C++ crean un servicio opaco con `CreateAnnotationProcessingService` de `VeroScriptInteropAnnotation.h` y un registro congelado, utilizando el SDK de Core y la ABI del compilador/STL nativos coincidentes. Los hosts C11 solo pasan el identificador opaco. `vs_interop_annotation_service_retain` devuelve otro identificador propio; libere cada uno con `vs_interop_annotation_service_release`. Adjúntelo en el hilo creador inactivo con `vs_interop_session_set_annotation_service`. La sesión copia la configuración, de modo que los identificadores del llamador pueden liberarse inmediatamente; el ApplyConfig ordinario la conserva y NULL la borra explícitamente. Los cambios de configuración desde callbacks de compilación o de liberación del servicio se rechazan. Mantenga el código nativo y los datos de callback vivos hasta que todos los identificadores y sesiones adjuntas liberen el servicio. Los identificadores son locales al proceso y no se pueden serializar.

La disposición de diagnóstico existente y la ABI C 0.1.2 permanecen estables. Consulte la gravedad con `vs_interop_session_get_diagnostic_severity`: `VS_INTEROP_DIAGNOSTIC_SEVERITY_ERROR`, `WARNING`, `INFORMATION` y `HINT` usan los valores 0, 1, 2 y 3 respectivamente con el mismo prefijo. Las consultas no válidas o desde otro hilo dejan la salida sin cambios. Las notas pueden acompañar una compilación exitosa; use el estado del resultado y el indicador de éxito. El texto del último error selecciona el error primario cuando las notas preceden a un fallo.

## variant

<a id="exported-value-lifetime"></a>

Los valores propiedad de script exportados se registran como raíces de sesión. Léalos y úselos en el hilo creador. Liberar un envoltorio en otro hilo pone en cola la limpieza para un punto seguro del propietario. Libere todas las instantáneas propias antes de reemplazar, recargar o borrar un módulo; cerrar la sesión invalida los envoltorios dependientes de módulo y ejecuta la limpieza del lenguaje. Las cajas primitivas independientes siguen siendo utilizables tras el cierre. No se realiza ninguna asignación implícita desde `object`/`dynamic` de C# ni desde objetos arbitrarios de Python.

`VS_INTEROP_VALUE_VARIANT = 33`; `VS_INTEROP_NATIVE_VARIANT = 29`; `VS_INTEROP_CAP_VARIANT = 0x01000000`.

```c
vs_interop_value_set_variant_empty(box);
vs_interop_value_set_variant(session, box, type_name, payload);
vs_interop_variant_has_value(box, &present);
vs_interop_variant_get_type_name(box, &type_name);
vs_interop_variant_get(box, output);
```

Un destino `variant` conocido encapsula un valor concreto de forma implícita. La lectura usa `cast<T>` o `try_cast<T>` explícitos; `variant_is<T>` comprueba el tipo almacenado exacto sin conversión. `optional<T>` y `try_cast<T>` son elementos integrados de Core y no requieren importar `core.vs`. `cast<T>` en un `variant` vacío falla; `try_cast<T>` en un `variant` vacío o en una discrepancia de conversión ordinaria devuelve un `optional` vacío. Los fallos de copia, la cancelación y los límites siguen siendo errores.

Los valores siguen siendo `HOST_OBJECT`; `numeric_kind` verifica 0 otro/no disponible, 1 bigint, 2 rational, y devuelve 0 para valores propiedad de script cerrados o de otro hilo. Compruebe `VS_INTEROP_CAP_NUMERICS`. `numeric_parse`/`to_text`/`convert` toman exactamente un contexto: una sesión inactiva en el hilo propietario o el contexto prestado de llamada nativa activa. El texto tiene longitud UTF-8 explícita; `to_text` escribe un valor de cadena. `convert` apunta a etiquetas `VS_INTEROP_NATIVE_*` de entero/float/double de ancho fijo, `exact_float` es 0 o 1, y los fallos conservan las salidas. Inicialice `numeric_limits.struct_size` y `reserved=0`; los campos en cero seleccionan valores predeterminados finitos de Core, no un tope del montón del proceso.

`vs_interop_session_set_numeric_limits`
`vs_interop_value_numeric_kind`
`vs_interop_numeric_parse`
`vs_interop_numeric_to_text`
`vs_interop_numeric_convert`

## Propiedad de valores dependientes de módulo

<a id="value-domain-confinement"></a>

Poseer un identificador de valor no separa la carga útil de su sesión. Los objetos de script, funciones y contenedores con ranuras de valores de módulo están confinados al hilo creador de la sesión y dejan de estar disponibles cuando esta se cierra, incluso cuando el contenedor está vacío. Un mapa cuyo tipo de clave es una clase de script o un conjunto cuyo tipo de elemento es una clase de script sigue la misma regla. Los contenedores creados en C se vinculan al usarse por primera vez en una sesión. Los alias y clones conservan la propiedad. Los callbacks de hilos de trabajo de la VM solo pueden exportar valores propios independientes. Esto excluye contenedores con claves de objeto de script o ranuras `variant`/función, incluidos contenedores vacíos. Libere los identificadores propios después de usarlos, incluso tras cerrar la sesión.

Para mapas y conjuntos, incluidas las variantes ordenadas y múltiples, una clave de objeto de script vivo se compara por identidad. El tipo de clave o de elemento de conjunto declarado debe ser la clase de script del objeto o una de sus clases base de script. Por ejemplo, dos instancias de la misma clase con campos idénticos son claves distintas.

## Argumentos de selección de backend de sesión

`vs_interop_session_set_vm_backend` / `vs_interop_session_set_jit_backend`

Estos establecedores de sesión aceptan un archivo o directorio compatible o un ID de backend instalado cuando el entorno de módulos suministrado proporciona su resolvedor. `auto` solicita candidatos del entorno; para la VM puede usar el respaldo retenido del producto. `none` o una cadena nativa vacía deshabilita la selección; `{NULL, 0}` equivale a esa solicitud vacía. En una sesión nueva, omitir un ajuste de backend permite la selección del entorno; difiere de borrar explícitamente ese ajuste. Al reconfigurar una sesión existente, omitir la selección de VM conserva su dominio de ejecución. Una selección explícita fallida conserva el backend anterior. Establézcalo en el hilo creador inactivo; los cambios de VM deben preceder a la ejecución porque el dominio permanece congelado tras Clear/reload. La selección de JIT sigue siendo independiente de la política de ejecución VM/Mixed/JIT.

Las reglas unificadas de selección automática, explícita y deshabilitada se documentan en [Selección de backends de servicio](../../../../../VeroScript/Resources/Docs/User/es-ES/introduction.md#backend-selection).

`VS_INTEROP_VM_CAP_COROUTINE` en `vs_interop_session_get_vm_backend_info` describe el backend de VM seleccionado. Las llamadas de sesión en C siguen siendo síncronas. Use la [API de sesión de C++](../../../../../Extensions/Language/Cpp/Resources/Docs/User/es-ES/embedding.md#host-driven-coroutines) para impulsar una corrutina reanudable.

<a id="host-memory-ownership"></a>

## Propiedad compartida de memoria del host

Cree búferes, vistas acotadas e instantáneas de bytes mediante la API de memoria de la sesión. Use el hilo propietario de la sesión mientras esté inactiva; dentro de un callback nativo registrado, use su contexto de memoria activo. Un identificador de valor copiado no transfiere su dominio de acceso a memoria.

Establezca los límites antes de asignar. Cero significa ilimitado. El límite por búfer se aplica a la capacidad; el límite retenido incluye la capacidad propia y los bytes externos, incluidos los picos de crecimiento. Reducir los límites por debajo del uso retenido falla sin cambiar la configuración. Run, Clear y reload no liberan las regiones retenidas por el host ni restablecen su contabilidad. Son cuotas de almacenamiento de bytes, no un límite completo del montón ni un entorno aislado.

Una concesión de escritura excluye el acceso concurrente a bytes; todas las concesiones impiden el cambio de tamaño y la invalidación, y las concesiones de lectura excluyen las escrituras. Finalice el trabajo nativo antes de liberar una concesión. La liberación de una concesión puede ejecutarse en otro hilo y sigue siendo válida tras la destrucción de la sesión, pero las nuevas operaciones no pueden usar una sesión destruida. El registro externo retiene al propietario hasta que se libera el último alias o concesión; la invalidación caduca todos los alias. Las observaciones de direcciones sin procesar no conservan la propiedad.

Los ID de objeto preservan la identidad `uint64` y no amplían el ciclo de vida del objeto. Las consultas de dirección necesitan la capacidad de dirección de memoria del host cuando la política está habilitada. Consulte los argumentos de referencia originales solo durante su callback nativo; las copias por valor no tienen dirección de referencia original. Mantenga todos los contextos de callback dentro de su ámbito de callback.

<!-- docs-navigation -->

---

[Documentación de usuario](index.md) · [VeroScript](../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
