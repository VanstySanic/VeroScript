# Sesiones y ejecución en Python

Limpiar una sesión o deshabilitar la recarga en caliente puede ejecutar destructores de script y callbacks de Python. Las excepciones de callbacks se notifican inmediatamente como `CallbackError`; los cambios de limpieza o configuración ya completados permanecen vigentes.

Cerrar una sesión viva durante una operación o callback activo lanza `Error` y la mantiene utilizable. Ciérrala después de que regrese la operación externa. Durante la finalización, `closed` ya es `True` y llamar repetidamente a `close()` es inofensivo.

`Session` posee una sesión del compilador/tiempo de ejecución de VeroScript. Usa un gestor de contexto para cerrarla en el hilo que la creó:

```Python
from veroscript import Backend, Session

with Session(
	backend=Backend.MIXED,
	import_paths=("modules",),
	script_args=("release",),
	use_bytecode_cache=True,
	allow_circular_imports=True,
) as session:
	loaded = session.load_file("main.vs")
	if not loaded.success:
		print(loaded.diagnostics)
	else:
		run = session.run()
```

## Opciones del constructor

| Opción | Significado |
| --- | --- |
| `backend` | `Backend.VM`, `Backend.MIXED` (predeterminado) o `Backend.JIT`. |
| `import_paths` | Rutas de búsqueda adicionales para módulos. |
| `implicit_import_paths` | Módulos importados implícitamente en cada código fuente compilado. |
| `script_args` | Valores pasados a `main(string[] args)`. |
| `defines` | Macros de tipo objeto o definiciones de compilación condicional. |
| `stdlib_search_paths` | Raíces adicionales de la biblioteca estándar. |
| `source_overlays` | Mapeo de ruta virtual a código fuente en memoria. |
| `bytecode_cache_directory` | Raíz de caché cuando el almacenamiento en caché de bytecode está habilitado. |
| `use_bytecode_cache` | Habilita el almacenamiento en caché de bytecode en archivos; por defecto `False` para la integración en Python. |
| `max_call_depth` | Límite de profundidad de llamada por sesión; `0` usa el valor predeterminado del tiempo de ejecución. |
| `max_instructions` | Máximo de instrucciones de VM por ejecución; `0` significa ilimitado. |
| `timeout_milliseconds` | Límite de tiempo real de ejecución; `0` significa ilimitado. |
| `enable_execution_control` | Habilita el token de cancelación cooperativa para la sesión. |
| `capability_policy_enabled` | Restringe los efectos secundarios de la biblioteca estándar a `allowed_script_capabilities` cuando está habilitado. |
| `allowed_script_capabilities` | Indicadores de bits para permisos de archivos, entorno, consola y creación de tareas. |
| `allow_circular_imports` | Permite importaciones cíclicas; el valor predeterminado en Python es `False`. |
| `allow_project_wide_access` | Comparte declaraciones no exportadas en todo el ámbito de proyecto configurado. |
| `hot_reload_enabled` | Habilita operaciones de recarga con preservación de estado; por defecto `False`. |
| `print_callback` | Recibe líneas de salida del script. |
| `diagnostic_callback` | Recibe líneas de diagnóstico. |

`load_source` compila código fuente desde una cadena; `load_file` lee un archivo; `load_package` carga un `Package` analizado; y `reload_package` reemplaza el paquete actual. `run(RunMode.SCRIPT)` invoca `main`; `RunMode.EVAL` usa la ruta de evaluación incremental.

`clear()` descarta el estado del programa cargado. `set_input(text)` suministra el búfer utilizado por las funciones de entrada de la biblioteca estándar para la siguiente ejecución, y `set_hot_reload_enabled(True)` habilita la recarga de código fuente con preservación de estado después de la construcción.

## Límites de ejecución, cancelación y capacidades

`max_instructions` y `timeout_milliseconds` son límites cooperativos por ejecución. Cero deshabilita el límite correspondiente. La VM usa puntos seguros para aplicar estos límites, y las entradas nativas controladas compatibles aplican el mismo gobierno. Los límites y la cancelación surten efecto en la siguiente comprobación después de que regrese un callback nativo bloqueante del host.

Cuando `enable_execution_control=True`, llama a `request_cancellation()` desde cualquier hilo de Python para solicitar la cancelación de la ejecución activa. La sesión debe permanecer viva hasta que regrese la solicitud. La solicitud de cancelación permanece establecida para esa sesión; crea una nueva `Session` antes de iniciar otra ejecución.

Cuando `capability_policy_enabled=True`, solo los bits concedidos por `allowed_script_capabilities` están disponibles para los efectos secundarios de la biblioteca estándar: lectura/escritura/eliminación de archivos, lectura/escritura de entorno, entrada/salida de consola, creación de tareas y `PROCESS_DIRECTORY_CHANGE`. `chdir` requiere tanto `ENVIRONMENT_WRITE` como `PROCESS_DIRECTORY_CHANGE`. La política cubre las funciones integradas; los callbacks del host siguen siendo responsables de su propia autorización. Con la política deshabilitada, el comportamiento predeterminado es permitir todas estas funciones integradas.

## Resultados y errores

`RunResult` contiene:

| Campo | Significado |
| --- | --- |
| `success` | La compilación o ejecución finalizó normalmente. Una salida de script distinta de cero sigue considerándose éxito. |
| `exit_requested` | El script llamó explícitamente a `exit(n)`. |
| `exit_code` | El código de `int main` o `exit(n)`, o un código de fallo del motor. |
| `diagnostics` | Registros `Diagnostic` estructurados con ID de mensaje, etiqueta de archivo, línea, columna y argumentos. |

Los métodos que devuelven valores, como `call`, lanzan `VeroScriptError` cuando el `RunResult` devuelto no tiene éxito. `Session.call`, `construct`, `call_method`, `call_method_bypassing_interceptor` y llamar a un `RetainedCallable` también lanzan `VeroScriptError` ante un `exit(n)` explícito, incluido `exit(0)`. Lee el código de salida en `error.result.exit_code` o usa `RetainedCallable.invoke` para recibir el resultado completo de ejecución. Los fallos de transporte, tipo, hilo o callback lanzan `Error`, `TypeMismatchError`, `ThreadError` o `CallbackError` según corresponda. Inspecciona `VeroScriptError.result` para ver el fallo estructurado.

## Llamadas y acceso al estado

Después de cargar un módulo, una sesión puede llamar a funciones y métodos, construir objetos, acceder a campos y acceder a variables globales:

```Python
with Session() as session:
	session.load_source("""
struct Counter { int value = 0; }
int Add(int left, int right) { return left + right; }
""", "api.vs")
	assert session.call("Add", 20, 22) == 42
	instance = session.construct("Counter")
	session.set_field(instance, "value", 7)
	assert session.get_field(instance, "value") == 7
```

Usa `has_function(name, argument_count)` y `has_method(instance, name, argument_count)` antes de llamadas opcionales. Las lecturas y escrituras globales requieren soporte de estado de recarga en caliente según el contrato del tiempo de ejecución del núcleo.

Los nombres públicos de acceso al estado son `is_loaded`, `get_global(name)` y `set_global(name, value)`. `load_source`, `load_file`, `load_package` y `reload_package` devuelven un `RunResult`; `call`, `construct`, `call_method`, `get_field` y `set_field` lanzan `VeroScriptError` cuando el resultado de la operación no tiene éxito. Usa `clear()` para descartar el programa cargado y `reload()` para recargar el código fuente conservando el estado.

## Backend y política JIT

`MIXED` es el punto de partida habitual. Las funciones admitidas pueden usar ejecución optimizada mientras que los cuerpos no admitidos recurren a la VM. `JIT` solicita compilación anticipada, pero no es un modo estricto sin respaldo. `VM` es solo intérprete.

Usa `JitPolicy` únicamente cuando el host necesite controlar los presupuestos de compilación:

```Python
from veroscript import JitPolicy

session.set_jit_policy(JitPolicy(
	mixed_hot_call_threshold=2,
	max_compile_attempts=256,
	max_cached_entries=256,
	eager_compile_budget=64,
))
stats = session.jit_stats
```

Los campos de política controlan el umbral de calentamiento en modo mixto, los intentos de compilación, las entradas en caché y la compilación anticipada. Las estadísticas son contadores de diagnóstico, no garantías de rendimiento. Compara ejecuciones normales sin depuración con entradas fijas y ten en cuenta el calentamiento; la caché de bytecode cambia el tiempo de compilación, no el trabajo del script. El mapeo `jit_stats` incluye `direct_native_calls`, que cuenta llamadas JIT con ámbito de generación que alcanzaron otra entrada nativa sin pasar por el puente de valores de la VM.

`jit_stats` es una instantánea propietaria de la última invocación. Las entradas ejecutables reales se informan mediante `native_leaf_executions`, `native_cfg_executions`, `bridge_executions`, `linear_executions`, `vm_trampoline_executions`, `controlled_native_executions` y `aot_executions`, incluidas las entradas que fallan o transfieren el control. Los recuentos de compilación y de entradas en caché son independientes; `direct_native_calls`, las rutas rápidas escalares y los bucles tipados cuentan eventos anidados y no deben sumarse como entradas de función independientes. La ejecución en VM deja en cero estos contadores de entradas ejecutables. Una nueva invocación los restablece, incluso cuando se reutiliza código compilado; `clear()` restablece la instantánea de la sesión. `jit_cache_stats` retiene los totales acumulativos de compilación y recursos para el contexto reutilizable.

### Caché reutilizable de código de sesión

<a id="session-jit-cache"></a>

`JitCacheLimits` controla el código retenido entre invocaciones ordinarias elegibles de `Session.call`/nativo `CallFunction`; es independiente de la caché de bytecode. `JitPolicy.reuse_session_code` es `True` por defecto. Un `max_compile_attempts` o `max_cached_entries` en cero significa recuentos ilimitados, incluido en el contexto retenido. La reutilización requiere una fábrica JIT compatible seleccionada y una política efectiva con capacidad JIT. Las sesiones persistentes y los callbacks estables pueden reutilizar código. Los catálogos nativos de enlaces deben proporcionar una revisión en tiempo de ejecución. La ejecución nativa controlada puede reutilizar un contexto con requisitos de gobierno coincidentes.

`max_native_bytes` tiene un valor predeterminado de 8 MiB y `max_retained_payload_bytes` de 32 MiB; cero no permite ninguna retención de ese recurso. Configura e inspecciona mediante `session.set_jit_cache_limits(...)`, `session.jit_cache_limits` y `session.jit_cache_stats`. Las estadísticas son valores acumulativos estabilizados de contexto, no mediciones de memoria en vivo ni de todo el proceso. Cambiar la política, los límites, la configuración, el módulo, el backend o una frontera observable del host invalida el contexto; un límite de recursos selecciona un respaldo seguro.

El modo `Backend.MIXED` controlado usa la VM de forma predeterminada. `session.set_jit_policy(JitPolicy(enable_controlled_mixed=True))` activa la ejecución nativa controlada compatible; la selección explícita de `Backend.JIT` es independiente de ese interruptor. Las entradas no admitidas recurren al respaldo antes de ejecutarse. La depuración, la inicialización retenida y la limpieza acotada utilizan la VM.

## Recarga y concurrencia

`Session` está confinada al hilo creador. Ciérrala en el hilo creador. Las llamadas nativas liberan el GIL cuando es posible, pero una misma `Session` y un mismo `Value` no deben mutarse de forma concurrente desde varios hilos de Python. Los callbacks de script pueden ejecutarse en hilos de trabajo de la VM, así que sincroniza el estado compartido de Python en los callbacks.

Con la recarga en caliente habilitada, `reload()` recompila el código fuente modificado e intenta migrar el estado compatible. Los valores incompatibles pueden impedir la migración. La reversión del script deja en su lugar los efectos secundarios nativos.

Comprueba `CAPABILITIES & RuntimeCapabilities.RELOAD_STATUS` antes de leer `session.reload_status` en su hilo creador. La instantánea `ReloadStatus` devuelta identifica la recarga mediante `operation_id` y separa `current_generation` de `committed_generation`. `PENDING` significa que el candidato está preparado y espera inicialización. `REJECTED` deja el programa anterior en su lugar, y `ROLLED_BACK` significa que la restauración finalizó. `APPLIED_WITH_ERRORS` significa que el candidato se confirmó antes de que fallara la ejecución o la limpieza. `RESET_REQUIRED` bloquea cualquier ejecución posterior. Recrea la sesión si `clear()` no puede restablecerla. Los valores externos vivos pueden impedir la preparación mientras conservan el estado anterior.

## Selección de VM

El paquete estándar de Python incluye la VM estática de bytecode, por lo que las sesiones ordinarias no necesitan ninguna biblioteca VM externa. `RuntimeCapabilities.VM_BACKEND_SELECTION` identifica el soporte para la API de selección. En el hilo creador de la sesión mientras está inactiva, usa `set_vm_backend(path)` antes de la primera ejecución para seleccionar un archivo o directorio de VM compatible; `None` o una cadena vacía limpia la selección. Un reemplazo fallido conserva la VM anterior. La ejecución congela la selección, incluso después de `clear()`; crea una nueva sesión para cambiarla. Esta selección es independiente de la política de ejecución `Backend.VM`, `MIXED` o `JIT`.

`get_vm_backend_info()` devuelve una instantánea propietaria `VmBackendInfo` con `id`, `version`, `target`, `library_path`, `capabilities`, `selected` y `frozen`. Una VM estática tiene `library_path` vacío; `selected` distingue esto de la ausencia de VM seleccionada. La instantánea sigue siendo válida después del reemplazo o del cierre de la sesión.

## Selección explícita de JIT

La política de ejecución y la selección de backend son independientes. Sin un entorno de módulos instalado, el tiempo de ejecución no suministra ningún módulo predeterminado: `MIXED` usa la VM sin un backend seleccionado; `JIT` forzado falla antes de la ejecución. Selecciona un archivo o directorio de biblioteca compatible instalado de forma independiente con `Session.set_jit_backend(path)` mientras la sesión está inactiva en su hilo propietario. `set_jit_backend(None)` / `set_jit_backend("")` deshabilita la selección. Un reemplazo fallido conserva el backend anterior. Usa `get_jit_backend()` / `get_jit_backend_info()` para la identidad seleccionada real y las capacidades nativas; `backend-services` por sí solo es el contrato de servicios de Core. Las llamadas elegibles en sesiones persistentes pueden usar el backend seleccionado. El descubrimiento de archivos/directorios y las reglas de ABI se describen en la guía del JIT.

[JIT](../../../../../../../Modules/Execution/VeroScriptAsmJit/Resources/Docs/User/es-ES/index.md)

```python
with Session(backend=Backend.MIXED) as session:
	session.set_jit_backend("/absolute/path/to/Jit")
	session.load_source("int main(){ return 0; }")
	result = session.run()
```

## Evaluación de una sola vez y características del backend

En sesiones ordinarias, `run(RunMode.EVAL_ONCE)` ejecuta el inicializador del módulo una vez por llamada sin invocar `main`, y permite la compilación del inicializador por el backend JIT seleccionado. `RunMode.EVAL` mantiene la ruta incremental; `RunMode.SCRIPT` también invoca `main`. `RuntimeCapabilities.EVAL_ONCE` anuncia este modo. Las sesiones con recarga en caliente conservan las variables globales inicializadas y usan la VM para la inicialización retenida.

`get_jit_backend_info()` devuelve una instantánea propietaria `JitBackendInfo`. Su campo `capabilities` utiliza `JitBackendCapabilities`: `NATIVE_CODE`, `PORTABLE_EXECUTION`, `NATIVE_TYPED_LOOPS` y `DIRECT_SCALAR_CALLS`. Usa esta instantánea para inspeccionar el módulo seleccionado; `CAPABILITIES` describe los servicios del tiempo de ejecución de Core. La instantánea sigue siendo válida después del reemplazo del backend o del cierre de la sesión.

## Servicios de compilación y gravedad de diagnósticos

`COMPILE_CAPABILITIES` y `CompileCapabilities.ANNOTATION_PROCESSING` describen los servicios de compilación independientemente de `CAPABILITIES` y del backend JIT seleccionado. `Diagnostic.severity` es un valor de `DiagnosticSeverity`: `ERROR`, `WARNING`, `INFORMATION` o `HINT`. Inspecciona `RunResult.success` para determinar si la operación tuvo éxito; una lista de diagnósticos no vacía puede contener mensajes no fatales.

`session.set_annotation_processing_service(handle)` adjunta un identificador opaco válido creado por una extensión nativa del SDK mientras la sesión está inactiva. La sesión copia su configuración, por lo que el productor puede liberar su propio identificador después. Mantén vivos el módulo procesador nativo y los datos de callbacks hasta que se limpie el servicio o se cierre la sesión. `None` o `0` lo limpia. Las direcciones enteras arbitrarias no son identificadores de servicio. `register_annotation(...)` declara el vocabulario de anotaciones; no instala un procesador en tiempo de compilación.

## Integración de consola del host

`Session(console_query=..., console_control=..., console_write=...)` acepta callbacks opcionales de terminal. La consulta devuelve `ConsoleInfo(output_terminal, color, cursor, clear, width, height)`; las dimensiones en cero significan desconocidas. El controlador recibe `ConsoleOperation` y dos enteros: paleta ANSI 0..15/predeterminado=-1, modos de línea después/antes/todo=0/1/2, columna/fila con base cero o visibilidad 0/1. Devuelve `True` para éxito síncrono. El callback de escritura recibe el texto exacto sin salto de línea y devuelve `bool`. Omitirlo mantiene los callbacks de impresión en búfer. Retén y sincroniza los callbacks hasta el cierre de la sesión; las excepciones de callbacks de Python se notifican como `CallbackError`. Coordina secuencias completas de terminal entre tareas.

## Entornos de módulos resueltos y procesamiento general

`Session(module_environment=handle)` acepta un identificador de instantánea opaco creado por `VeroScript::Interop::CreateModuleEnvironment` en el SDK nativo correspondiente. La sesión retiene el entorno inmutable; el productor puede liberar su identificador después de la construcción. El entorno define la propiedad del código fuente, las importaciones exactas, los recursos, los servicios de compilación y las dependencias de ejecución. Debe suministrar las raíces de biblioteca estándar y la propiedad necesarias; Python no añade ninguna raíz de biblioteca estándar empaquetada en este modo. Crea una nueva sesión para reemplazar la instantánea. Un catálogo de enlaces propiedad del entorno rechaza el registro local, por lo que debes combinar los enlaces antes de publicarlo. `None` o `0` selecciona la configuración ordinaria; las direcciones arbitrarias no son válidas. Consulta `RuntimeCapabilities.MODULE_ENVIRONMENT` para comprobar el soporte.

`set_compile_processing_service(handle)` adjunta un servicio de procesamiento general del SDK nativo con las mismas reglas de inactividad, hilo creador y ciclo de vida que el servicio de anotaciones. `None` o `0` lo limpia. Su capacidad es `CompileCapabilities.GENERAL_PROCESSING`; configura las extensiones de compilación de scripts por separado con `set_script_compile_extensions(...)`.

## Clausuras y almacenamiento estático local

Los valores de función de script admiten capturas inicializadas y `mutable`. `Value.clone()` y `retain_callable()` comparten el entorno de clausura existente; evaluar la lambda de nuevo crea un entorno separado. Las capturas por referencia conservan su almacenamiento después de que regrese la función de script creadora. Un invocable retenido deja de ser válido cuando se cierra su sesión.

Las variables locales `static` pertenecen a un estado de ejecución. Las operaciones `call()` ordinarias crean estados nuevos; `hot_reload_enabled=True` conserva el estado entre llamadas. Cerrar la sesión libera su estado estático retenido. [Python AOT](aot.md) independiente rechaza las lambdas de código fuente y las declaraciones locales `static`.

## Argumentos de selección de backend de la sesión

`Session.set_vm_backend` / `set_jit_backend`

Estos establecedores de sesión aceptan un archivo/directorio compatible o un ID de backend instalado cuando el entorno de módulos proporcionado suministra su resolvedor. `auto` solicita candidatos del entorno; para VM puede usar el respaldo del producto retenido. `none` o una cadena nativa vacía deshabilitan la selección; `None` / `""` se asignan a esa solicitud vacía. En una sesión nueva, omitir un ajuste de backend permite la selección del entorno; esto difiere de limpiar explícitamente ese ajuste. Al reconfigurar una sesión existente, omitir la selección de VM conserva su dominio de ejecución. Una selección explícita fallida conserva el backend anterior. Configúralo en el hilo creador inactivo; los cambios de VM deben preceder a la ejecución porque el dominio permanece congelado después de `Clear`/recarga. La selección de JIT sigue siendo independiente de la política de ejecución VM/Mixed/JIT.

Las reglas unificadas de selección automática, explícita y deshabilitada se documentan en [Selección de backend de servicio](../../../../../../../VeroScript/Resources/Docs/User/es-ES/introduction.md#backend-selection).

<!-- docs-navigation -->

---

[Documentación de usuario](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../en-US/session.md) · [de-DE](../de-DE/session.md) · [es-ES](session.md) · [fr-FR](../fr-FR/session.md) · [it-IT](../it-IT/session.md) · [ja-JP](../ja-JP/session.md) · [ko-KR](../ko-KR/session.md) · [pt-BR](../pt-BR/session.md) · [ru-RU](../ru-RU/session.md) · [zh-CN](../zh-CN/session.md) · [zh-TW](../zh-TW/session.md)
