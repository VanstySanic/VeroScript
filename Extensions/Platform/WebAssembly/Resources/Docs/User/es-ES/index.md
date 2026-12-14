# SDK de WebAssembly/WASM

`VeroScriptWebAssembly` es un SDK de WebAssembly sin interfaz gráfica para navegadores y otros hosts de
JavaScript. Proporciona comprobación y ejecución de código fuente en memoria. No incluye
HTML, CSS, un editor ni un framework de interfaz de usuario; el host es responsable de
mostrar la salida y los diagnósticos.

Un host de navegador necesita WebAssembly, módulos ECMAScript y compatibilidad con `bigint` para
enteros Wasm de 64 bits. Compila el envoltorio de TypeScript a un módulo ECMAScript como
parte de la compilación de la aplicación host. Los despliegues con workers también usan Web Workers.

<a id="runtime-factory-configuration"></a>

Las fábricas de TypeScript copian la configuración del llamador antes de crear una instancia de Emscripten. El mismo objeto de opciones, incluido un objeto congelado, puede reutilizarse para runtimes independientes sin que se compartan sus exportaciones, montones ni propiedad. Las opciones declaradas `locateFile` y `wasmBinary` se conservan incluso cuando se heredan.

## Artefactos y despliegue

Despliega el runtime generado y sus declaraciones como un único conjunto coincidente:

| Artefacto | Propósito |
| --- | --- |
| `veroscript-engine.mjs` | Módulo Emscripten con compatibilidad para entrada interactiva. |
| `veroscript-engine.wasm` | Binario WebAssembly para el runtime regular. |
| `veroscript-engine-fast.mjs` | Módulo Emscripten para ejecuciones no interactivas de baja latencia. |
| `veroscript-engine-fast.wasm` | Binario WebAssembly para el runtime rápido. |
| `veroscript-webassembly.ts` | Código fuente del envoltorio TypeScript. |
| `veroscript-webassembly.d.ts` | Declaraciones TypeScript para el envoltorio y la ABI de C de WebAssembly. |
| `veroscript-engine.d.mts` y `veroscript-engine-fast.d.mts` | Declaraciones de opciones de módulo de Emscripten. |

La biblioteca estándar y los catálogos de localización están integrados en el sistema de archivos
virtual del módulo generado. Por lo tanto, importaciones como `import "string.vs"` no
requieren descargar la biblioteca estándar por separado.

El punto de entrada de TypeScript carga el motor Emscripten seleccionado bajo demanda.
Importar el envoltorio no descarga ninguno de los motores; elegir el runtime rápido
carga únicamente el motor rápido, y elegir el runtime regular carga únicamente
el motor interactivo.

El SDK de WebAssembly no contiene la CLI de escritorio, la biblioteca compartida Interop ni
recursos de interfaz de usuario. Si lo compilas tú mismo, usa el SDK de Emscripten y mantén juntas las
versiones de `.mjs`, `.wasm`, declaraciones y ABI. Los archivos generados son
artefactos de publicación y no deben editarse manualmente.

## Elegir un runtime

Usa `createVeroScriptRuntime` cuando un script pueda pausarse para entrada asíncrona.
Usa `createFastVeroScriptRuntime` para comprobaciones y ejecuciones ordinarias donde toda la
entrada ya está disponible:

```TypeScript
import {
	createFastVeroScriptRuntime,
	createVeroScriptRuntime,
} from "./veroscript-webassembly";

const runtime = await createFastVeroScriptRuntime();
console.log(runtime.supportsInteractiveInput); // false
runtime.dispose();

const interactive = await createVeroScriptRuntime();
console.log(interactive.supportsInteractiveInput); // true
interactive.dispose();
```

El runtime rápido omite la instrumentación Asyncify de todo el programa. No puede ejecutar
`runSourceInteractive`; llamar a ese método es un error. El runtime regular
admite callbacks asíncronos `readLine` y mantiene el script suspendido
hasta que se resuelva la promesa devuelta.

## Backends de ejecución

`runSource` y `runSourceInteractive` aceptan `vm`, `mixed` o `jit`:

Los módulos publicados no seleccionan ningún backend JIT. `vm` interpreta bytecode; `mixed` sigue siendo el valor predeterminado y también ejecuta mediante la VM. `jit` devuelve el diagnóstico estructurado `diag.jit_execution_requires_an_explicitly_selected_backend_file_directory_or_factory` antes de ejecutar inicializadores de aplicación o `main`, o solicitar entrada. Los llamadores existentes que usaban `jit` deben seleccionar `vm` o `mixed`. Los nombres de política y los ID de ABI de C permanecen estables; `result.backend` registra la política solicitada y todos los contadores JIT son cero.

## API de TypeScript

El envoltorio exporta los siguientes tipos y funciones públicas:

| API | Significado |
| --- | --- |
| `VeroScriptDiagnosticSeverity` | `"error"`, `"warning"`, `"info"` o `"hint"`. |
| `VeroScriptExecutionBackend` | `"vm" \| "mixed" \| "jit"`. |
| `VeroScriptLanguage` | Tipo de cadena abierto que contiene una etiqueta BCP 47 canónica. |
| `VeroScriptDiagnostic` | Gravedad, mensaje, código, archivo y línea y columna basadas en uno. |
| `VeroScriptResult` | `abiVersion`, `operation`, `success`, `exitCode`, `exitRequested`, `backend`, `output`, `errorOutput`, `diagnostics`, `programHandle` opcional, `timings` y `jit`. |
| `VeroScriptJitStatistics` | `compileAttempts`, `compiledEntries`, `bridgeTrampolineEntries`, `linearTrampolineEntries`, `vmTrampolineEntries`, `unsupportedEntries`, `dispatchAttempts`, `dispatches`, `fallbacks`, `hotFunctions` y `directNativeCalls` para una ejecución. `directNativeCalls` cuenta las llamadas nativas acotadas por generación que omiten el puente de valores de la VM. |
| `VeroScriptRuntime.supportsThreads` | Si el artefacto anuncia concurrencia a nivel de script respaldada por pthread. Los artefactos publicados de navegador devuelven `false`. |
| `VeroScriptRuntime.supportsCompiledPrograms` | Si el artefacto admite manejadores de programa de compilar una vez y ejecutar muchas veces. Los artefactos publicados actuales devuelven `true`. |
| `VeroScriptVirtualFile` | Superposición de importación `{ path: string; source: string }`. |
| `VeroScriptSourceOptions` | `fileLabel` opcional y `files` virtuales. |
| `VeroScriptRunOptions` | Opciones de código fuente más `input`, `args` y `backend`. |
| `VeroScriptInteractiveRunOptions` | Opciones de código fuente más `args`, `backend` y `readLine`. |
| `VeroScriptInputRequest` | Índice de solicitud de entrada basado en cero pasado a `readLine`. |
| `VeroScriptProgram` | Un programa compilado con las operaciones `disposed`, `run`, `runInteractive` y `dispose`. |
| `VeroScriptCompileResult` | El resultado de compilación y un `VeroScriptProgram` opcional; una compilación fallida nunca devuelve un programa. |
| `VeroScriptProgramRunOptions` | `input`, `args` y `backend` por ejecución para un programa compilado. |
| `VeroScriptProgramInteractiveRunOptions` | `args`, `backend` y `readLine` por ejecución para una ejecución interactiva de programa compilado. |
| `VeroScriptRuntime` | Estado del runtime, selección de idioma, comprobación, ejecución y eliminación. |
| `VeroScriptEngineModuleOptions` | Opciones de módulo de Emscripten reenviadas por las fábricas: `locateFile(path, prefix)` o un `wasmBinary` precargado. |
| `createVeroScriptRuntime(options?)` | Crea un runtime con compatibilidad de entrada interactiva. |
| `createFastVeroScriptRuntime(options?)` | Crea un runtime no interactivo de baja latencia. |
| `runtime.compileSource(source, options?)` | Compila código fuente y archivos virtuales una vez para ejecuciones repetidas. |

El patrón normal de ejecución es:

```TypeScript
import { createVeroScriptRuntime } from "./veroscript-webassembly";

const runtime = await createVeroScriptRuntime();
try {
	runtime.setLanguage("zh-CN");
	const result = runtime.runSource(
		`int main(string[] args)
{
	print("argument count={}", len(args));
	return 0;
}`,
		{
			fileLabel: "main.vs",
			args: ["alpha", "beta"],
			backend: "mixed",
		},
	);
	console.log(result.output, result.diagnostics);
}
finally
{
	runtime.dispose();
}
```

Las llamadas a métodos vinculados y otras reentradas nativas en la VM están sujetas a la protección de pila de plataforma del núcleo. El anidamiento excesivo devuelve `diag.call_stack_overflow`. Esta protección es independiente del límite de profundidad de llamada para la recursión interpretada ordinaria. Reduce el anidamiento de reentrada nativa antes de reintentar.

## Compilar una vez, ejecutar muchas

Para ejecuciones repetidas de código fuente sin cambios, llama a `compileSource` una vez y reutiliza el
programa devuelto. Esto evita repetir el análisis sintáctico, la resolución de importaciones, el análisis
semántico y la generación de bytecode:

```TypeScript
const compiled = runtime.compileSource(
	`int main(string[] args)
{
	return len(args);
}`,
	{ fileLabel: "main.vs" },
);

if (compiled.program) {
	const first = compiled.program.run({ args: ["one", "two"], backend: "mixed" });
	const second = compiled.program.run({ args: ["one"], backend: "vm" });
	console.log(first.exitCode, first.timings?.executeMs, first.jit?.dispatches);
	console.log(second.exitCode, second.timings?.executeMs);
	compiled.program.dispose();
}
```

La compilación acepta la misma superposición `fileLabel` y `files` virtuales que la comprobación de
código fuente, pero no `input`, `args` ni `backend` de tiempo de ejecución. Cada
`program.run` posterior recibe un estado de ejecución nuevo y puede elegir su propia entrada,
argumentos y backend. El bytecode compilado se comparte; el estado de la VM y las estadísticas JIT
son por ejecución.

El runtime regular también admite `program.runInteractive({ args, backend,
readLine })`. El runtime rápido no admite ejecución interactiva. Utiliza los indicadores de capacidad
`supportsCompiledPrograms` y `supportsInteractiveInput` cuando trabajes
con artefactos cuyas declaraciones puedan proceder de otra publicación.
Llama a `program.dispose()` cuando el manejador ya no sea necesario; eliminar el
runtime libera todos los manejadores de programa restantes.

Las `options` de fábrica se reenvían al módulo Emscripten generado. Usa
`locateFile(path, prefix)` cuando el archivo `.wasm` se sirva desde una URL personalizada, o
`wasmBinary` cuando el binario ya se haya cargado como `ArrayBuffer` o
`Uint8Array`.

`checkSource` valida el código fuente sin invocar `main`. `runSource` comprueba y
ejecuta el código fuente. Tanto `void main(string[] args)` como `int main(string[] args)` son
puntos de entrada válidos. Un `int main` correcto con valor distinto de cero mantiene `success` en true y
se informa mediante `exitCode`. El envoltorio rechaza caracteres NUL y
valida el JSON de ABI devuelto antes de exponerlo al host.

## Resultados y estado de salida

`VeroScriptResult.success` informa si la compilación y la ejecución finalizaron
normalmente; no equivale a `exitCode === 0`. Un `int main` correcto
puede devolver un código de salida distinto de cero. `exitRequested` es true únicamente cuando el script
llamó explícitamente a `exit(n)`; un retorno ordinario de `int main` no lo establece.

`backend` contiene el backend seleccionado para una ejecución y es `null` en comprobaciones o
errores de API. Una compilación correcta tiene `operation: "compile"` y un `programHandle`
no nulo; una compilación fallida no tiene programa. `timings.compileMs`
mide la compilación y `timings.executeMs` mide la ejecución de un programa. El objeto
opcional `jit` informa la actividad JIT de esa ejecución; los módulos publicados tienen
contadores JIT en cero. `output` y `errorOutput` contienen texto capturado.
Los diagnósticos usan coordenadas de código fuente basadas en uno.

## Selección de idioma

Los runtimes Web comienzan con `en-US` determinista. Utiliza los metadatos de catálogo en lugar
de codificar una lista fija de idiomas:

```TypeScript
const languages = runtime.availableLanguages;
runtime.setLanguage("ja-JP");
console.log(runtime.language);
```

Solo se pueden seleccionar los catálogos integrados en la compilación Web actual. El idioma
seleccionado se vuelve a aplicar antes de cada operación del envoltorio. El estado de configuración regional
subyacente es de ámbito de proceso dentro de un módulo Wasm, por lo que no utilices concurrentemente dos
runtimes en un mismo módulo con distintos requisitos de idioma; usa Web Workers
separados para el aislamiento.

## Archivos importados virtuales

`files` proporciona módulos no guardados para una comprobación o ejecución. Las rutas y el código fuente
deben formar entradas emparejadas, y la superposición no escribe en un sistema de archivos real:

```TypeScript
const result = runtime.runSource(
	`import "helper.vs";

int main()
{
	return answer();
}`,
	{
		fileLabel: "main.vs",
		files: [{
			path: "helper.vs",
			source: `export int answer()
{
	return 42;
}`,
		}],
	},
);
```

## Entrada interactiva

Usa el runtime regular y `runSourceInteractive` cuando el script utilice
`read_line`, entrada tipada o `pause`:

```TypeScript
const result = await runtime.runSourceInteractive(source, {
	args: [],
	readLine: async ({ index }) => terminal.readLine(index),
});
```

Devuelve `null` para fin de archivo. Solo una ejecución interactiva puede esperar en un módulo
Wasm a la vez. El envoltorio de TypeScript rechaza otras operaciones y la eliminación
mientras haya entrada pendiente. En el nivel de la ABI de C sin procesar, todo el módulo está protegido:
la creación y los getters de texto devuelven null, las operaciones de texto con estado devuelven un fallo
de API, los getters numéricos y operaciones de programa devuelven cero, y destroy se
ignora hasta que finalice la llamada interactiva. Las operaciones de memoria devuelven Busy (9),
los getters de resultado de memoria devuelven cero y la liberación de concesiones sigue disponible.

Un fallo de asignación del puente de entrada o una línea que exceda el rango de asignación de Wasm32 devuelve un resultado de API fallido. El módulo permanece disponible para ejecuciones posteriores; `null` sigue señalando un EOF normal.

## Fronteras de host y página

Las operaciones ordinarias `runSource` y `checkSource` son síncronas tras la creación del módulo.
Ejecútalas en un Web Worker para que un script sin acotar no pueda bloquear el hilo principal de la
página; termina el Worker para detener dicho script. Reutiliza un único runtime en lugar
de crear un módulo WebAssembly para cada solicitud.

La línea base actual de navegador no garantiza `spawn` a nivel de script como una
API de concurrencia entre navegadores. No se requieren pthreads de navegador, por lo que la
integración publicada no necesita encabezados COOP/COEP. `supportsThreads` es
`false` en ambos artefactos publicados. Las operaciones de canal, mutex, semáforo y
valor sincronizado que no crean una tarea siguen disponibles en una
ejecución; intentar crear una tarea informa `diag.failed_to_spawn_task_thread`.
Ejecuta programas independientes en Web Workers separados. La entrada asíncrona solo es compatible
con el runtime regular. Para el flujo de trabajo paso a paso de entrada interactiva,
consulta el [tutorial de entrada interactiva del SDK
de WebAssembly](../../../../../../../Resources/Docs/Tutorials/es-ES/toolchain/16-web-interactive-input.md).

## Fachada de C++ y ABI de C

Las ejecuciones de código fuente correctas a través de `FRuntime` también exponen las mismas estadísticas JIT
que el resultado JSON, incluido `directNativeCalls`.

El código WebAssembly puede usar `VeroScript::WebAssembly::FRuntime`, incluida la selección de
idioma, comprobación de código fuente, ejecución de código fuente, archivos virtuales, flujos de entrada,
nombres de backend y conversión de resultados JSON. La fachada actual de C++ expone directamente
operaciones de comprobación/ejecución de código fuente; la propiedad de programas de compilar una vez se expone
mediante la ABI de C y el envoltorio de TypeScript.

Los hosts que no usan el envoltorio de TypeScript pueden incluir `VeroScriptWebAssemblyC.h`.
La ABI de C también expone `vero_web_compile_source_with_context`,
`vero_web_run_program`, `vero_web_run_program_interactive` y
`vero_web_destroy_program`. Un manejador de programa compilado pertenece a su runtime,
puede ejecutarse con estado nuevo y debe liberarse antes de destruir el runtime.
Los ID de backend son `0 = VM`, `1 = Mixed` y `2 = JIT`. La cadena de idioma
permanece válida hasta un cambio de idioma correcto o la destrucción del runtime.
La cadena JSON de idiomas disponibles permanece válida hasta la siguiente
consulta de idiomas disponibles o la destrucción del runtime. El resto del JSON devuelto pertenece
al runtime hasta la siguiente llamada de API que devuelva texto propiedad del runtime o
hasta la destrucción; las cadenas y matrices de entrada se toman prestadas únicamente durante la
llamada.

Para la ABI de proceso multilenguaje de nivel inferior, consulta el [SDK de Interop](../../../../../../../VeroScriptInterop/Resources/Docs/User/es-ES/index.md).

## Memoria gestionada

API de host: `runtime.memory` / `runtime.memory.setLimits` (bigint). Consulta la referencia de [`std::memory`](../../../../../../../VeroScript/Resources/Docs/User/es-ES/standard-library/memory.md) para propiedad, cuotas, expiración de vistas y concesiones.

<a id="managed-memory-contract"></a>

La fachada de host admite búferes, segmentos, copias, lecturas/escrituras escalares, instantáneas y concesiones explícitas. Los tamaños, desplazamientos, cuotas, ID y enteros de 64 bits usan `bigint`; las lecturas/escrituras escalares aceptan orden de bytes little o big endian. `fromArray` toma una instantánea propia, incluidas entradas `Buffer` de Node.js, y `toArray` devuelve una copia. Elimina las regiones cuando termines. Una concesión fija su almacenamiento de respaldo, impide el cambio de tamaño y sigue siendo liberable tras la eliminación del runtime. `withBytes` acepta únicamente callbacks síncronos: no liberes esa concesión, no retengas vistas escribibles ni hagas crecer el montón Wasm dentro del callback. Las concesiones de solo lectura exponen copias; las vistas escribibles se reconstruyen entre callbacks tras el crecimiento del montón. Las llamadas de memoria con estado se rechazan mientras la entrada interactiva esté activa.

Las regiones de host y las sesiones de script tienen cuotas independientes, inicialmente 16 MiB por búfer y 32 MiB retenidos en cada contexto. `runtime.memory.setLimits` cambia únicamente las cuotas de regiones de host; cero significa ilimitado. Estas cuotas cubren el almacenamiento de bytes gestionado, no todo el montón Wasm ni un entorno aislado completo.

## Compatibilidad de Core y diagnósticos

<a id="compiler-diagnostics"></a>

El compilador integrado prepara declaraciones entre archivos y acepta anotaciones estructuradas; las anotaciones desconocidas permanecen como metadatos. El SDK de navegador no registra procesadores nativos de anotaciones. Importa `delegate.vs` para `std::delegate` y `std::multicast_delegate`, cuyos miembros usan nombres en minúsculas. Los diagnósticos preservan `error`, `warning`, `info` y `hint`; los resultados correctos pueden contener diagnósticos que no sean de error. La ejecución de código fuente retiene diagnósticos de compilación, mientras que los programas reutilizables los exponen en el resultado de compilación. El bytecode usa el identificador fijo `VSBC` y la versión de formato `0.7.1`. Recompila paquetes y cachés procedentes de compilaciones de desarrollo anteriores.

## Propiedad interactiva

Las llamadas interactivas vuelven a comprobar el módulo tras leer las opciones. Las solicitudes reentrantes o eliminadas se rechazan antes de tomar propiedad del proveedor de entrada, preservando una ejecución activa y su entrada restante.

<a id="input-provider-failures"></a>

Los errores del proveedor de entrada del SDK y las promesas rechazadas abortan la ejecución actual y rechazan con el error original; los tipos de resultado no válidos y las líneas que contienen NUL rechazan con `TypeError`. El fallo reanuda la pila nativa y realiza la limpieza, por lo que no puede confundirse con un EOF seguido de ejecución ordinaria del script. El runtime y el programa compilado siguen siendo reutilizables. `null` sigue significando EOF normal. Los proveedores de módulo sin procesar no marcados conservan su respaldo EOF existente para entradas rechazadas o no válidas.

## Salida de consola y capacidades

<a id="console-capabilities"></a>

`std::console::write` añade texto sin salto de línea a `output`; `flush` vacía la salida estándar. `std::console::error` usa el canal de líneas de diagnóstico del host: una línea final sin terminar recibe un salto de línea en `errorOutput`. El SDK no tiene host de terminal: las consultas de capacidad devuelven `false`, las dimensiones son cero y las operaciones válidas de color, cursor y borrado devuelven `false` sin secuencias de escape ni borrado de texto capturado. La compatibilidad con entrada asíncrona es independiente de las capacidades de terminal.

Los nombres de color, modos de borrado, coordenadas de cursor, tipos de argumentos o recuentos de argumentos no válidos siguen produciendo diagnósticos antes del respaldo por terminal no compatible. El runtime sigue siendo reutilizable tras el rechazo. El texto capturado se devuelve en `VeroScriptResult` cuando finaliza la ejecución.

## Características actuales del lenguaje

<a id="compiler-and-application-services"></a>

Ambos motores admiten `pair<T, U>` / `std::pair` en minúsculas, `std::attribute<T>`, `std::bind_method` y los módulos integrados `attribute.vs`, `callable.vs`, `i18n.vs`, `compiler.vs` y `traits.vs`. `std::i18n::context` de aplicación admite texto literal, formato con nombre tipado e instantáneas independientes; su idioma no cambia el idioma de diagnóstico del SDK. El SDK no proporciona proveedores de recursos ni de formateadores de aplicación.

`import compiler "builder.vs";` puede cargar una extensión de compilación de script desde `files` durante `checkSource`, `compileSource` o `runSource`. Por tanto, la comprobación puede ejecutar código de extensión aunque no llame a `main` de la aplicación. Core aplica sus límites de extensión y política de capacidades predeterminados. Utiliza un Web Worker cuando la compilación deba permanecer interrumpible por el frontend. Los fallos de extensión producen diagnósticos y dejan el runtime reutilizable.

## Espacio de trabajo de pila interactiva

La entrada interactiva puede suspenderse dentro de llamadas anidadas a métodos vinculados. La reentrada nativa profunda sigue sujeta a la pila de llamadas del host; el motor rápido requiere proporcionar la entrada antes de la ejecución.

## Coincidencia de nombres de anotaciones

<a id="annotation-name-matching"></a>

Los nombres de anotaciones distinguen mayúsculas de minúsculas de forma predeterminada. Una extensión de compilación de script puede establecer `annotation_definition.case_sensitive = false` antes del registro para seleccionar la comparación ASCII sin distinción de mayúsculas e independiente de la configuración regional para esa definición. Las suscripciones de procesadores y la reflexión mediante `has_annotation`, `find_annotations` y `annotation_info.matches_name` siguen esa política. `name()` y `raw_text()` preservan la escritura original; `definition().case_sensitive()` informa de la política. Para anotaciones `@Name`, `find_annotations` y `matches_name` requieren el prefijo `@`; `has_annotation` permite omitirlo. Los nombres de argumentos, las claves de metadatos y las anotaciones no registradas siguen distinguiendo mayúsculas de minúsculas.

## Ejecución de Core y límites

<a id="numeric-and-library-limits"></a>

Core proporciona `std::bigint` y `std::rational` a través de `bigint.vs`, `rational.vs` y `core.vs`. Preservan valores enteros y racionales exactos dentro de la VM; usa `to_string()` al exportar texto exacto. Son independientes del `bigint` de JavaScript usado para argumentos de ancho fijo de la ABI de Wasm. Los tipos genéricos anidados, los tipos anidados heredados y los tipos locales siguen las reglas de ámbito y acceso de Core.

`runtime.setStandardLibraryLimits(maxTextBytes, maxReadBytes, maxSplitParts)` acepta límites `bigint` de 64 bits sin signo para bytes de texto por operación, bytes de lectura masiva y partes de división. Cero no añade ningún límite de host; los argumentos omitidos se restablecen a cero. Los cambios se aplican a ejecuciones de código fuente e interactivas posteriores y a la siguiente ejecución de programas compilados existentes. Los cambios se rechazan mientras se espera entrada interactiva. Estos límites son independientes de las cuotas de memoria gestionada y de los límites numéricos de Core; no acotan todo el montón Wasm. La API Web usa los límites numéricos predeterminados finitos de Core.

<!-- docs-navigation -->

---

[Documentación para usuarios](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
