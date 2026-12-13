# Runtime y enlaces de WebAssembly

## Fábricas de runtime

`createVeroScriptRuntime()` es la fábrica compatible con Asyncify para entrada
interactiva. `createFastVeroScriptRuntime()` omite la instrumentación de pila Asyncify de todo el programa
y es la ruta preferida cuando toda la entrada se proporciona antes de la
ejecución. Ambas fábricas exponen el mismo contrato de lenguaje y resultado donde los
indicadores de capacidad lo permiten.

`runSource` es síncrono tras la creación del módulo. `runSourceInteractive` mantiene
suspendido el estado de la VM/script mientras un proveedor de entrada espera una línea lógica. Solo
puede haber una ejecución interactiva activa por módulo Wasm. Una excepción del proveedor
rechaza la promesa después de que el runtime salga de su espera de entrada de forma segura.

Consulta [SDK de WebAssembly/WASM](../../User/es-ES/index.md#runtime-factory-configuration).

## Entradas y resultados

Las ejecuciones aceptan una etiqueta de archivo, archivos virtuales opcionales, entrada estándar,
argumentos de script y un backend seleccionado `vm`, `mixed` o `jit`. Se admiten `void main(string[]
args)` e `int main(string[] args)`. Un resultado entero distinto de cero sigue siendo
una ejecución correcta y se devuelve como `exitCode`. Se rechaza la entrada con NUL incrustado.

La línea base del navegador no anuncia hilos de trabajo a nivel de script. Un
programa sin acotar se detiene terminando su Web Worker propietario. Los programas
independientes deben usar módulos de runtime o workers independientes.

Consulta [ABI de WebAssembly, artefactos y contrato de publicación — Capacidades de programa y entrada](release-contract.md#web-execution-policy).

La reflexión ejecutable de campos y métodos se ejecuta en los backends `vm` y `mixed`.
La creación de tareas invocables, al igual que la creación de tareas heredada, no está disponible en
los módulos publicados de navegador sin pthread. Los auxiliares `is_file`, `is_directory` y
`remove_dir` acceden únicamente al sistema de archivos virtual del módulo, incluidos los
archivos integrados de la biblioteca estándar; no pueden acceder a los archivos locales de un visitante.

## Programas compilados

`compileSource` acepta la etiqueta de archivo fuente y los archivos virtuales en memoria y
devuelve un resultado más un `VeroScriptProgram` propio opcional. El manejador de programa
puede ejecutarse repetidamente con nueva entrada, argumentos y selección de backend sin
volver a analizar el grafo fuente. Cada ejecución tiene un estado de ejecución nuevo; los diagnósticos
de compilación permanecen en el resultado de compilación.

`VeroScriptProgram.dispose()` libera el manejador nativo y es idempotente en la
frontera del SDK. El runtime realiza un seguimiento de los programas vivos y los libera durante la eliminación
del runtime. La ejecución compilada interactiva requiere el artefacto Asyncify, un
proveedor `readLine` y que no exista otra ejecución interactiva activa en ese módulo WebAssembly.
## Superficie completa de código fuente y programa compilado

El SDK de TypeScript asigna runSource a vero_web_run_source_with_context,
incluidos argumentos de script, el backend seleccionado y archivos virtuales en memoria emparejados.
compileSource se asigna a vero_web_compile_source_with_context; un resultado correcto
es propietario de un VeroScriptProgram. VeroScriptProgram.run usa
vero_web_run_program, y runInteractive usa la función exclusiva de Asyncify
vero_web_run_program_interactive. Una ejecución de programa recibe un estado de VM nuevo y
puede seleccionar su propia entrada, argumentos y backend.

La superficie nativa de C++ tiene las operaciones correspondientes FRuntime::RunSource,
RunSourceWithInputStream y CheckSource, además de SetLanguage y
GetAvailableLanguages. La ABI de C expone adicionalmente puntos de entrada de argumentos, opciones,
contexto, compilación, programa, interactivo y comprobación de contexto. Las matrices y cadenas
de la ABI de C se toman prestadas durante la llamada; el JSON y los punteros de resultado devueltos
siguen las reglas de ciclo de vida propiedad del runtime.
VeroScriptResult mantiene backend, salida, salida de error, diagnósticos, tiempos,
manejador de programa y estadísticas JIT por ejecución como campos separados.

## Asignación de campos de resultado y JIT

`VeroScriptResult.jit` es null en comprobaciones, compilaciones, errores de API o una ejecución de código fuente que falla al cargar. Una ejecución cargada devuelve contadores por ejecución incluso cuando la ejecución se rechaza antes de la inicialización del script, como con una solicitud explícita de `jit` sin backend. Todos los contadores son cero en los módulos publicados. `directNativeCalls` y `compileAttempts` son estadísticas, no valores de versión del lenguaje o de la ABI.

## Memoria gestionada

Consulta [SDK de WebAssembly/WASM — Memoria gestionada](../../User/es-ES/index.md#managed-memory-contract).

## Limpieza ante fallos e instantáneas

Un fallo de asignación del puente de entrada y un desbordamiento de tamaño de Wasm32 reanudan la pila nativa y devuelven un resultado de API fallido, preservando el módulo para ejecuciones posteriores. La inyección de fallos cubre tanto ejecución de código fuente como compilada con `vm` y `mixed`, incluida la recuperación tras cada fallo. El EOF normal conserva su comportamiento existente.

La limpieza ante fallos preserva la propiedad: la asignación de entrada interactiva se libera incluso si copiar su línea lanza una excepción, y un programa compilado se elimina si su JSON de resultado no puede producirse antes de que su manejador llegue al llamador. Las concesiones de solo lectura crean una instantánea propia; `toArray` devuelve esa instantánea sin una segunda copia completa. Las pruebas de regresión cubren el ciclo de vida independiente de las instantáneas y las variables globales de memoria gestionada nuevas tras una ejecución compilada fallida.

## Compatibilidad de Core y diagnósticos

Consulta [SDK de WebAssembly/WASM — Compatibilidad de Core y diagnósticos](../../User/es-ES/index.md#compiler-diagnostics).

## Propiedad interactiva

Las llamadas interactivas vuelven a comprobar el módulo tras leer las opciones. Las solicitudes reentrantes o eliminadas se rechazan antes de tomar propiedad del proveedor de entrada, preservando una ejecución activa y su entrada restante.

Las tablas de punteros de cadena se asignan según el recuento real de elementos serializados, por lo que una iteración de matriz personalizada o cambiante no puede escribir más allá de una asignación basada en la longitud inicial. Tanto los auxiliares síncronos como los asíncronos validan el límite de Wasm32. La eliminación del runtime recorre los programas rastreados sin crear una segunda matriz.

Consulta [SDK de WebAssembly/WASM — Propiedad interactiva](../../User/es-ES/index.md#input-provider-failures).

## Salida de consola y capacidades

Consulta [SDK de WebAssembly/WASM — Salida de consola y capacidades](../../User/es-ES/index.md#console-capabilities).

Los nombres de color, modos de borrado, coordenadas de cursor, tipos de argumentos o recuentos de argumentos no válidos siguen produciendo diagnósticos antes del respaldo por terminal no compatible. El runtime sigue siendo reutilizable tras el rechazo. El texto capturado se devuelve en `VeroScriptResult` cuando finaliza la ejecución.

## Características actuales del lenguaje

Consulta [SDK de WebAssembly/WASM — Características actuales del lenguaje](../../User/es-ES/index.md#compiler-and-application-services).

La ABI de C publicada y las opciones de TypeScript no exponen `FModuleEnvironment`, el registro de extensiones nativas, los proveedores de recursos ni `FEngineConfig::I18nServices`. Core admite el registro nativo estático en WebAssembly para compilaciones C++ personalizadas; las bibliotecas dinámicas de escritorio no pueden cargarse en los motores publicados. Estas integraciones de host requieren un artefacto configurado por separado. Las superposiciones de código fuente existentes y la propiedad de programas conservan sus contratos.

## Coincidencia de nombres de anotaciones

Consulta [SDK de WebAssembly/WASM — Coincidencia de nombres de anotaciones](../../User/es-ES/index.md#annotation-name-matching).

Los registros de anotaciones en conflicto con nombres aceptados superpuestos producen un diagnóstico de compilación. Ambos motores aplican la misma política durante la comprobación, la ejecución de código fuente y la creación de programas compilados. Los programas compilados conservan sus políticas de definición; vuelve a compilar para cambiarlas. La ABI de C Web y las opciones de TypeScript no cambian. Recompila paquetes de desarrollo y cachés anteriores tras cambios en el contrato de metadatos fuente; los manejadores de programa del SDK permanecen en memoria.

## Ejecución de Core y límites

Consulta [SDK de WebAssembly/WASM — Ejecución de Core y límites](../../User/es-ES/index.md#numeric-and-library-limits).

La ejecución repetida de programas compilados puede reutilizar espacio de trabajo interno mientras cada ejecución comienza con variables globales, locales y argumentos de script nuevos, incluso tras un fallo. Recompila ambas variantes Wasm y vuelve a ejecutar las puertas de publicación existentes del SDK tras cambios en Core. Los registros anteriores de verificación del SDK cubren únicamente sus artefactos registrados.

<!-- docs-navigation -->

---

[Documentación para desarrolladores](index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/es-ES/index.md)

Idioma: [en-US](../en-US/runtime-and-bindings.md) · [de-DE](../de-DE/runtime-and-bindings.md) · [es-ES](runtime-and-bindings.md) · [fr-FR](../fr-FR/runtime-and-bindings.md) · [it-IT](../it-IT/runtime-and-bindings.md) · [ja-JP](../ja-JP/runtime-and-bindings.md) · [ko-KR](../ko-KR/runtime-and-bindings.md) · [pt-BR](../pt-BR/runtime-and-bindings.md) · [ru-RU](../ru-RU/runtime-and-bindings.md) · [zh-CN](../zh-CN/runtime-and-bindings.md) · [zh-TW](../zh-TW/runtime-and-bindings.md)
