# Integración en C++

VeroScript puede integrarse en un host C++. Los hosts suelen utilizar `VeroScriptEngine` para comprobaciones o ejecuciones puntuales y `VeroScriptSession` para módulos persistentes, bindings, estado de ejecución y recarga en caliente.

## Seleccionar una VM explícitamente

Core no proporciona un intérprete implícito. Los ejemplos siguientes utilizan la VM de bytecode estática distribuida por separado: busca ambos paquetes del SDK, enlaza ambos objetivos y configura explícitamente cada configuración de motor o Session. Enlazar únicamente no selecciona ningún backend.

```cmake
find_package(VeroScriptCpp 0.8.1 EXACT CONFIG REQUIRED COMPONENTS Runtime)
find_package(VeroScriptBytecodeVm 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE
	VeroScript::VeroScriptCpp VeroScript::VeroScriptBytecodeVm)
```

Para carga dinámica, establece `FEngineConfig::VmBackendPath` o llama a `Session::SetVmBackendPath`, usando el archivo o directorio de la VM desplegada. Una fábrica y una ruta son mutuamente excluyentes. La selección del backend queda fijada una vez comienza la ejecución; `Clear()` no la desbloquea. Los scripts de compilador heredan la VM seleccionada a menos que `ScriptCompileExtensions` especifique su propia fábrica o ruta. La compilación ordinaria sin scripts de compilador no necesita VM.

En una Session existente, un `FEngineConfig` sin fábrica ni ruta de VM preserva la selección actual. Establece `bClearVmBackend=true` para solicitar un borrado explícito antes de que el dominio se congele; fábrica, ruta y borrado son mutuamente excluyentes. `Clear()` restablece el programa cargado, mientras que el dominio de la VM permanece congelado tras la ejecución. Utiliza una nueva Session para cambiar su intérprete a partir de ese punto.

## Puntos de entrada de alto nivel del motor

Incluye la cabecera pública `VeroScriptEngine.h` suministrada por el SDK. `VeroScriptEngine` proporciona puntos de entrada para búferes de código fuente y archivos:

- `CheckSource` / `CheckFile` realizan comprobaciones léxicas, sintácticas y semánticas;
- `RunSource` / `RunFile` cargan y ejecutan un script.

Estos puntos de entrada pueden recibir rutas de importación, argumentos de script, definiciones, rutas de búsqueda de la biblioteca estándar, directorios de caché de bytecode, backends de ejecución y catálogos de bindings.

`FEngineConfig` también expone macros predefinidas estructuradas, rutas de importación implícitas,
superposiciones de código fuente en memoria, una profundidad máxima de llamada, interruptores de importaciones circulares y
acceso a nivel de proyecto, y un flujo de entrada. `RunFile` embebido desactiva por defecto
la caché de bytecode; actívala explícitamente con `bUseBytecodeCache` y
`BytecodeCacheDirectory` cuando corresponda. El backend de ejecución es `Vm`,
`Mixed` o `Jit`, y su valor por defecto es `Mixed`.

Las cachés de bytecode incluyen las identidades de implementación de Core y de la API pública.
Cambiar el código de Core invalida las cachés existentes incluso cuando las versiones de producto y
de bytecode permanecen sin cambios; las ejecuciones repetidas de la misma compilación las reutilizan.

`ExecutionLimits.MaxInstructions` y `ExecutionLimits.TimeoutMilliseconds` son límites cooperativos por ejecución; cero significa sin límite. `ExecutionControl` acepta un `FExecutionControl` compartido; llama a `RequestCancel()` desde otro hilo para solicitar la cancelación. Core aplica las mismas comprobaciones de instrucciones, cancelación y permisos para la ejecución interpretada y la ejecución nativa admitida. La ejecución `Mixed` gobernada utiliza la VM por defecto; una Session puede optar por la ejecución nativa dinámica con `SetJitPolicy` y `FJitPolicy::bEnableControlledMixed=true`. `Jit` explícito y un programa Core AOT estático seleccionado son independientes de ese interruptor. El código sin las capacidades de gobernanza requeridas recurre a la VM antes de entrar. Un callback nativo que ya esté en ejecución no se termina forzosamente. El token de control no se restablece automáticamente; llama a `Reset()` antes de reutilizarlo.

`Capabilities` controla los efectos secundarios de la biblioteca estándar. Sus indicadores cubren lectura/escritura/eliminación de archivos, lectura/escritura del entorno, entrada/salida de consola y creación de tareas. El valor por defecto permite todas ellas; las restricciones se aplican solo a los elementos integrados, por lo que el host sigue siendo responsable de la autorización dentro de los callbacks registrados.
`bAllowProcessDirectoryChange` impide por separado que `chdir` cambie el directorio de trabajo del proceso anfitrión; `chdir` también requiere permiso de escritura del entorno.

Los puntos de entrada devuelven `FRunResult`. `bSuccess` informa de una compilación/ejecución normal; un `int main` satisfactorio o `exit(n)` puede producir aun así un `ExitCode` distinto de cero. `bExitRequested` solo se activa mediante un `exit(n)` explícito, incluido `exit(0)`; un retorno ordinario de `int main` no lo activa. Consulta `Error` y `Diagnostics` para obtener los detalles de fallos.

Cuando un callback nativo invoca un script mediante `FNativeCallContext::ScriptInvoker`, comprueba `TryGetRequestedExitCode` antes de usar el resultado o continuar el callback. Una invocación satisfactoria puede solicitar `exit(0)` u otro código de salida sin producir un valor de retorno. Retorna del callback y deja que la ejecución envolvente informe de la salida en `FRunResult`.

```cpp
#include "VeroScriptBytecodeVmAssembly.h"
#include "VeroScriptEngine.h"

#include <iostream>

int main()
{
	VeroScript::FStreamEngineHost host(std::cout, std::cerr);
	VeroScript::FEngineConfig config;
	VeroScript::BytecodeVm::Configure(config);
	config.ExecutionBackend = VeroScript::EExecutionBackend::Mixed;
	config.ScriptArgs = {"alpha", "beta"};

	const VeroScript::FRunResult result = VeroScript::VeroScriptEngine::RunFile(
		"main.vs",
		host,
		config);

	if (!result.bSuccess)
	{
		return result.ExitCode;
	}
	return result.ExitCode;
}
```

`ERunMode` es independiente del backend: `Eval` utiliza la ruta de inicialización incremental/REPL, `EvalOnce` evalúa el código fuente una vez y `Script` invoca `main` tras cargar. Las ejecuciones con depurador, los rangos de inicialización retenidos y la limpieza acotada utilizan la ruta VM; las funciones persistentes ordinarias pueden usar el JIT seleccionado.

## Depurador de VM embebido

`VeroScriptDebugger` es el depurador síncrono en proceso para hosts que poseen directamente un `VeroScriptVm`. Es independiente de DAP: no abre ninguna conexión de red ni codifica JSON. Incluye `VeroScriptCompile.h`, `VeroScriptDebugger.h` y `VeroScriptVm.h`, compila un búfer de código fuente o un archivo a un `FBytecodeModule`, adjunta un depurador sin transferencia de propiedad con `SetDebugger` y ejecuta el módulo.

Para usar el intérprete de bytecode, incluye `VeroScriptBytecodeVmAssembly.h` y llama a `VeroScript::BytecodeVm::Configure(vm)` antes de ejecutar.

```cpp
#include "VeroScriptCompile.h"
#include "VeroScriptDebugger.h"
#include "VeroScriptVm.h"
#include "VeroScriptBytecodeVmAssembly.h"

#include <iostream>
#include <sstream>

int main()
{
	VeroScript::FCompileResult compiled =
		VeroScript::VeroScriptCompile::CompileFile("main.vs");
	if (!compiled.bSuccess || !compiled.Module)
	{
		return 1;
	}

	std::ostringstream output;
	std::ostringstream errors;
	VeroScript::VeroScriptVm vm(output, std::cin, errors);
	VeroScript::BytecodeVm::Configure(vm);
	VeroScript::VeroScriptDebugger debugger;
	debugger.SetBreakpoint("main.vs", 4);
	debugger.SetStopCallback(
		[](VeroScript::VeroScriptDebugger& active,
			VeroScript::EDebugStopReason reason)
		{
			if (reason == VeroScript::EDebugStopReason::Breakpoint)
			{
				const auto frames = active.GetStackTrace();
				const auto locals = active.GetLocals();
				(void)frames;
				(void)locals;
			}
			active.SetRunMode(VeroScript::EDebugRunMode::Continue);
		});

	vm.SetDebugger(&debugger);
	const bool ok = vm.Execute(
		*compiled.Module,
		VeroScript::ERunMode::Script);
	vm.SetDebugger(nullptr);
	return ok ? vm.GetProcessExitCode() : 1;
}
```

`SetBreakpoint` utiliza números de línea basados en 1. Una etiqueta de archivo vacía coincide con cualquier archivo; una etiqueta no vacía coincide con la etiqueta completa o su nombre base. Un punto de interrupción condicional evalúa su expresión en el marco superior. Los errores de evaluación y las condiciones falsas omiten la detención; los valores booleanos, números distintos de cero y otros resultados no vacíos se tratan como verdaderos.

El callback de detención se ejecuta de forma síncrona mientras la VM está pausada. Utiliza `GetStackTrace`, `GetLocals` y `GetChildren` para inspeccionar el estado. `Evaluate` es de solo lectura y evalúa en el marco seleccionado; utiliza `SetLocal` o `SetChild` para escribir un valor a través de una variable del depurador. Continúa la ejecución, o elige `StepIn`, `StepOver` o `StepOut`, llamando a `SetRunMode` desde el callback. Si el callback no elige un modo, permanece vigente el modo actual.

`RequestPause()` es una solicitud cooperativa segura entre hilos que se observa en puntos seguros de la VM y se notifica como `EDebugStopReason::Pause`. No interrumpe forzosamente un callback nativo. Llama a `ResetPauseRequest()` antes de reutilizar un depurador cuando pueda seguir pendiente una solicitud de pausa anterior. `SetDebugger` no transfiere la propiedad: el depurador debe sobrevivir a la ejecución de la VM y la VM debe sobrevivir a cualquier callback que la utilice. Adjuntar un depurador fuerza el backend de ejecución efectivo a `Vm` e invalida la caché JIT.

Para integración asíncrona con editores, utiliza `VeroScriptDebugSession` o los adaptadores DAP descritos en [Herramientas](../../../../../../../VeroScriptTooling/Resources/Docs/User/es-ES/index.md) y [Depuración](../../../../../../../VeroScriptTooling/Resources/Docs/User/es-ES/debugging.md).

## Depuración de una Session existente

[Depuración de una Session existente](session-debugging.md). `SetDebugBridge`, `ISessionDebugBridge`, `SetDebugBridge(nullptr)`.

## Localización de diagnósticos

Los puntos de entrada del motor inicializan automáticamente la localización de Core. Prefieren `VERO_LOCALIZATION_DIR`, después siguen el orden de búsqueda de despliegue descrito en [Localización de diagnósticos](../../../../../../../VeroScript/Resources/Docs/User/es-ES/localization.md), y seleccionan una cultura a partir de `VERO_LANG` o del idioma de interfaz del sistema. Un host no necesita una llamada de inicialización adicional solo para recibir diagnósticos en inglés.

Para un control explícito del catálogo y del idioma, utiliza `VeroScript::Locale` directamente:

```cpp
#include "VeroScriptLocale.h"

#include <iostream>
#include <string>

int main()
{
	std::string error;
	if (!VeroScript::Locale::LoadCatalogDirectory("localization", &error))
	{
		std::cerr << error << '\n';
		return 1;
	}

	if (!VeroScript::Locale::TrySetLanguageFromTag("zh-CN"))
	{
		return 2;
	}

	const std::string language = VeroScript::Locale::GetLanguageTag();
	std::cout << language << '\n';
	return 0;
}
```

`LoadCatalogDirectory` sustituye el árbol de catálogos de todo el proceso. Una biblioteca o una raíz de biblioteca estándar puede usar `MergeCatalogDirectory` para añadir un árbol `localization/` hermano; los identificadores de mensaje existentes se conservan salvo que se solicite sobrescribirlos. Las operaciones de idioma y catálogo de Core son seguras entre hilos, pero `VeroScriptSession` en sí no es internamente seguro entre hilos. Los hosts deben definir cuándo se permiten cambios de idioma para que los procesos compartidos no reescriban el idioma de visualización en mitad de una solicitud. Consulta [Localización de diagnósticos](../../../../../../../VeroScript/Resources/Docs/User/es-ES/localization.md) para ver los identificadores de mensaje, marcadores de posición y reglas de respaldo en inglés.

## Sesiones persistentes

`VeroScriptSession` está pensada para un editor, juego o herramienta anfitriona que mantiene scripts a lo largo de múltiples ejecuciones. Una sesión puede:

- cargar, ejecutar, recargar y limpiar módulos;
- registrar funciones nativas, tipos de host, campos, propiedades, métodos, operadores y plantillas genéricas de tipos de host;
- instalar callbacks de salida, diagnóstico, interceptación de llamadas y mutación;
- seleccionar ejecución VM, mixta o JIT y configurar la caché de bytecode;
- establecer límites cooperativos de instrucciones/tiempo, cancelación y capacidades de la biblioteca estándar;
- activar explícitamente la recarga en caliente con preservación de estado.

Las llamadas a Session no están sincronizadas internamente. El host debe utilizar un único hilo controlador para `Load`, `Run`, `Reload` y `Clear`, y solicitar recargas mientras la ejecución esté inactiva.

Una sesión persistente típica es:

```cpp
#include "VeroScriptBytecodeVmAssembly.h"
#include "VeroScriptSession.h"

#include <iostream>
#include <string>

int main()
{
	VeroScript::FStreamEngineHost host(std::cout, std::cerr);
	VeroScript::VeroScriptSession session(host);

	VeroScript::FEngineConfig config;
	VeroScript::BytecodeVm::Configure(config);
	config.ExecutionBackend = VeroScript::EExecutionBackend::Mixed;
	std::string configError;
	if (!session.ApplyConfig(config, &configError))
	{
		std::cerr << configError << '\n';
		return 1;
	}

	const VeroScript::FRunResult load = session.LoadFile("main.vs");
	if (!load.bSuccess)
	{
		return load.ExitCode;
	}

	const VeroScript::FRunResult run = session.Run();
	return run.ExitCode;
}
```

<a id="apply-config-result"></a>

`ApplyConfig` devuelve `false` ante una configuración rechazada y puede informar del motivo mediante `OutError`. Compruébalo antes de cargar o ejecutar. Los rechazos de validación ocurren antes de confirmar la configuración; las excepciones de asignación o copia de callbacks pueden propagarse tras cambios parciales, por lo que no garantizan reversión.

`IEngineHost` debe sobrevivir a la sesión y recibe callbacks de `print` y de líneas de diagnóstico. Completa el registro de `RegisterNative`, `RegisterHostType` y `RegisterHostMember` antes de `Load` para que el compilador pueda resolver las declaraciones de host. El registro sobrevive a `Reload` y `Clear`; léelo mediante `GetBindingCatalog`, o expórtalo con `ExportBindingsToFile` para consumidores IDE, LSP y DAP.

La sesión también expone `CompileFile`/`CommitCompiledFile`, `ReloadCompiledModule`, `LoadPackage` y `ReloadPackage`. Esto permite a editores, cargadores de paquetes y sistemas de actualización en caliente separar la compilación de la confirmación. Verifica `CanonicalSignedBytes` de un paquete antes de cruzar un límite de confianza.

`BuildPackage`/`ReadPackage` y `LoadPackage`/`ReloadPackage` de Session operan sobre imágenes Core (`.vslib` o una imagen de aplicación compilada sin procesar). Un `.vsapp` ZIP estándar es un contenedor de aplicación exterior; utiliza el servicio Application y `LoadApplication`/`ReloadApplication` para ese formato. No guardes una imagen de aplicación Core sin procesar con extensión `.vsapp` ni la trates como un contenedor estándar.

## Límite de bindings

Los scripts solo pueden invocar funciones o miembros de host que el host haya registrado y que el compilador pueda resolver. Las descripciones de bindings deben proporcionar información de parámetros y retorno, junto con información de tipo de host, elemento de contenedor o clave/valor. Los nombres duplicados, callbacks nulos y conflictos con elementos integrados se rechazan.

Las copias por valor de estructuras de host requieren un callback de clonado adecuado. Los identificadores de objetos de host siguen las reglas de tiempo de vida y propiedad establecidas por el registro del host. La API completa de bindings está definida por las cabeceras públicas de `VeroScriptCpp`.

La superficie pública de llamadas y extensión también incluye:

- `CallFunction`, `CallMethod`, `CallMethodBypassingInterceptor`, `ConstructObject`, `GetField`/`SetField` y acceso a globales;
- escritura de vuelta de argumentos `ref` mutables, sin escritura de vuelta en caso de fallo o salida;
- `RetainCallable`/`InvokeCallable` para conservar un valor de función de script más allá de un callback nativo;
- `SetInstanceCallInterceptor`, `SetMutationCallback` y `ApplyClassDefaults`;
- `RegisterGenericHostTypeTemplate`/`InstantiateGenericHostType`, alias de tipo, serialización externa y enumeración de referencias de objetos;
- `SetJitPolicy`, `SetJitCacheLimits`, `GetJitCacheStats`, `GetLastJitStats`: la reutilización requiere una fábrica seleccionada, una política efectiva distinta de VM y `FJitPolicy::bReuseSessionCode`. Las invocaciones elegibles de `Run`, `CallFunction`, `CallMethod` e invocables retenidos comparten una caché por generación y una cuota de compilación. Un valor cero en `MaxCompileAttempts` o `MaxCachedEntries` significa sin límite, no desactivado. Las sesiones persistentes y los callbacks estables pueden reutilizar código; los catálogos nativos deben publicar una revisión en tiempo de ejecución mediante `IHostBindingCatalog::GetRevision()`. La ejecución nativa gobernada puede reutilizar código cuando el backend proporciona todas las capacidades de gobernanza requeridas; la Session preserva ese contexto de capacidades entre VMs. Los cambios de configuración, política, backend, módulo o bindings invalidan el código retenido; una recarga fallida preserva el programa anterior. Los valores por defecto son 8 MiB de código ejecutable y 32 MiB de carga útil retenida. `GetJitCacheStats` informa de la contabilidad consolidada de la generación; `GetLastJitStats` describe la invocación más reciente, no la memoria de todo el proceso.

`VeroScriptSession` no es internamente seguro entre hilos. Utiliza el hilo creador para las llamadas ordinarias a la sesión y la destrucción final. Los callbacks de host pueden ejecutarse en hilos worker de la VM, por lo que debes sincronizar el estado externo. Por defecto, `RetainCallable` establece `bOwnerThreadOnly = true`: invocar el invocable retenido en otro hilo falla, incluso si el host serializa el acceso. Para permitir la invocación entre hilos, pasa explícitamente `false` como segundo argumento a `RetainCallable` y serializa externamente todo acceso a la sesión, incluidas la ejecución, configuración, recarga y destrucción.

La limpieza de scripts también es una operación activa de la Session: limpiar o sustituir un programa, desactivar la recarga en caliente, liberar un invocable retenido y destruir la Session pueden invocar destructores de script y callbacks de host. Estos callbacks no deben reentrar en APIs que ejecuten o muten la misma Session. `RetainCallable` también rechaza nuevas raíces durante la limpieza. Programa cualquier trabajo adicional de la Session después de que finalice la limpieza; los callbacks de ejecución ordinarios siguen pudiendo retener valores invocables.

## Observabilidad del JIT nativo

`FJitStats::CostModelVmFallbacks` es el subconjunto de `Fallbacks` dejado deliberadamente
en la VM porque se prevé que una ruta compilada válida sea más lenta. No es
un fallo de compilación ni un cambio semántico. `FJitStats::NativeTypedLoopExecutions`
cuenta las invocaciones de kernels nativos de bucles tipados, incluidas las invocaciones que informan de un
fallo en tiempo de ejecución visible en el código fuente. No es un contador de éxitos.
Ambos son observaciones por ejecución más reciente; un valor cero no demuestra que un destino
o característica no esté disponible.

<a id="threads-and-hot-reload"></a>

## Hilos y recarga en caliente

El host es responsable de coordinar los límites de hilos entre la ejecución de la VM, el control de la sesión y los callbacks nativos. La recarga en caliente es opcional. Las clausuras compatibles, incluido su `this` capturado, pueden migrar cuando la identidad de la función y los nombres y tipos de captura siguen siendo compatibles. Se rechazan las capturas añadidas o eliminadas, los cambios en tipos de captura, las funciones que no pueden reasignarse, los canales activos y los cambios de tipo incompatibles. Los identificadores de invocables retenidos por el host expiran cuando su generación de registro se sustituye con éxito; la limpieza preserva los grafos compartidos con globales vivas o raíces de valor. Los efectos secundarios nativos permanecen fuera de la transacción de estado del script.

Con la recarga en caliente con preservación de estado habilitada, las globales, objetos e identidades de contenedores compatibles pueden migrar; los campos añadidos reciben valores por defecto del lenguaje. Una recarga compila, valida y migra antes de confirmar, y un fallo de inicialización deja disponible el último módulo válido. Desactivar la recarga en caliente o llamar a `Clear` libera normalmente los valores retenidos, incluidos los ciclos de referencias. La recarga en caliente omite la caché de bytecode para que `Reload` recompile el código fuente actual.

Para la ABI C estable entre lenguajes, consulta [SDK de Interop](../../../../../../../VeroScriptInterop/Resources/Docs/User/es-ES/index.md).
Para puntos de entrada en memoria en navegador y WebAssembly, consulta [SDK de WebAssembly/WASM](../../../../../../Platform/WebAssembly/Resources/Docs/User/es-ES/index.md).

## Cuotas de bytes retenidos

Un valor cero en `MaxNativeBytes` o `MaxRetainedPayloadBytes` no permite ningún byte retenido de esa categoría; estos límites de bytes difieren de los presupuestos de política ilimitados cuando son cero.

## Selección explícita del backend JIT

Sin un entorno de módulos instalado, Core y el SDK de C++ no seleccionan automáticamente una implementación JIT concreta.
Utiliza `LoadJitBackend` de `VeroScriptJitBackendLoader.h` para cargar un archivo o directorio de backend, y luego asigna la fábrica compartida a `FEngineConfig::JitBackendFactory`.
Las sesiones aceptan `SetJitBackendFactory` o `SetJitBackendPath`. Una ruta vacía elimina el backend; una carga fallida preserva el backend y la caché actuales.

Las sobrecargas de `RunSource` / `RunFile` con flujos pueden aceptar una fábrica JIT seguida de una fábrica VM; las sobrecargas más cortas no suministran un intérprete. Utiliza `FStreamEngineHost` con `FEngineConfig` para selección basada en rutas o valores por defecto del entorno de módulos, siguiendo [Selección de backends de servicio](../../../../../../../VeroScript/Resources/Docs/User/es-ES/introduction.md#backend-selection). `Vm` y las partes interpretadas de `Mixed` necesitan una fábrica VM disponible; `Jit` explícito también necesita una fábrica JIT. Un host configurado puede resolverlos desde su entorno de módulos o recibir fábricas explícitas. La depuración y la recarga en caliente con preservación de estado requieren una VM adecuada. El Core AOT estático puede usar `Mixed` sin una fábrica JIT dinámica, pero la inicialización interpretada y el respaldo siguen requiriendo una VM.

Instalar un puente de depuración libera el código JIT retenido de la Session. Si posteriormente el puente no devuelve ningún depurador, las llamadas subsiguientes pueden volver a compilar con la fábrica seleccionada. Desconectar no cancela el script ni destruye la Session. Los diseños públicos de Core y C++ han cambiado; recompila los consumidores nativos con SDKs coincidentes.

## Cancelación cooperativa

Configura un `FExecutionControl` compartido mediante `ApplyConfig` o `SetExecutionControl`. `Session::RequestCancel()` puede ejecutarse en un hilo de protocolo, incluso mientras el propietario sustituye ese control en un punto inactivo. Cancela una instantánea compartida del control actual; nulo no tiene efecto y la cancelación no se transfiere a otro control distinto. `GetExecutionControl()` es una referencia prestada del hilo propietario.
La cancelación es cooperativa y no puede interrumpir un callback nativo. Restablece el token antes de reutilizarlo. Espera a que terminen los llamadores de cancelación y la ejecución antes de destruir la Session; desconectar un depurador sigue siendo una operación independiente.

Las sesiones que comparten el mismo token `FExecutionControl` comparten su estado de cancelación. Finaliza los llamadores de cancelación previos antes de `Reset()` y su reutilización, para que una solicitud antigua no pueda cancelar la siguiente ejecución que reutilice el token.

## Memoria gestionada en un host C++

Incluye `VeroScriptMemory.h` para las funciones `Memory::*` de Core.
`FEngineConfig::MemoryLimits` se aplica tanto a `RunSource` como a `RunFile` configurados. `MaxBufferBytes` limita la capacidad de un búfer propio; `MaxRetainedBytes` limita el presupuesto compartido para regiones propias y prestadas. El límite por región también se aplica a la longitud de una región externa. Cero significa sin límite para estos dos límites.

Una Session posee un único contexto de memoria entre VMs de ejecución. Utiliza `GetMemoryContext()`, `SetMemoryLimits()` y `GetMemoryStats()` en el hilo propietario. Cambiar límites requiere que la ejecución esté inactiva; una reducción rechazada deja intactos los límites anteriores. Un límite de memoria rechazado en `ApplyConfig` también deja intactos los demás ajustes de ejecución. Los workers comparten el presupuesto y utilizan sus propios dominios de hilo. Dentro de un callback nativo, utiliza el `FNativeCallContext::MemoryServices` prestado para el contexto de esa ejecución, comprobaciones de trabajo, catálogo de bindings y direcciones de argumentos. No retengas estos servicios tras el callback. `Capabilities.bAllowMemoryAddress` rige el acceso a direcciones; una dirección sin procesar no mantiene vivos los bytes. Antes de exponer una dirección mediante un callback nativo personalizado, comprueba `MemoryAddressesAllowed()`; las llamadas directas del host a las funciones de memoria de Core siguen siendo responsabilidad del host.

`Clear` y la recarga preservan el contexto. La recarga en caliente compatible retiene la identidad de región; una inicialización de reemplazo fallida restaura el programa anterior. La destrucción de la Session ejecuta la limpieza de scripts antes de cerrar el dominio de acceso. No cierres manualmente el contexto prestado ni retengas su referencia tras la destrucción de la Session. Una concesión adquirida retiene los bytes hasta `Memory::ReleaseLease`, incluso después de destruir la Session; la liberación es segura entre hilos, pero el host debe finalizar o sincronizar el acceso nativo antes de liberarla. El propietario y los datos del callback de liberación de una región externa deben sobrevivir a todos los alias y concesiones de región, y su callback no debe lanzar excepciones.

Consulta el ejemplo del SDK `CppMinimal/memory.cpp` y la [referencia de memoria](../../../../../../../VeroScript/Resources/Docs/User/es-ES/standard-library/memory.md) de Core.
Las operaciones de memoria en tiempo de ejecución y los tipos de región no se admiten en la salida AOT de C++ independiente; el emisor informa de un error. Un `import` sin usar de `memory.vs` o `core.vs` sigue siendo compatible.

Pasar `false` a `RetainCallable` no transfiere el dominio de memoria de la Session. Incluso con acceso serializado externamente, las operaciones de región siguen requiriendo el hilo propietario de la Session; un invocable que acceda a una región en otro hilo falla con `diag.memory_wrong_thread`. Los workers de script utilizan sus propios dominios de memoria.

## Macros públicas de módulo

`Defines` y `PredefinedMacros` inicializan cada módulo de forma independiente. Engine y Session utilizan el cargador de módulos del núcleo: las importaciones explícitas exponen macros `#export define`, y `export import` las reenvía (la escritura heredada `#define_export` se rechaza en tiempo de compilación en 0.8.1). `#define` ordinario permanece privado; `ImplicitImportPaths` expone solo declaraciones. `SourceOverlays` sigue las mismas reglas. Consulta la [referencia del preprocesador](../../../../../../../VeroScript/Resources/Docs/User/es-ES/language-basics/preprocessor.md).

Tras editar una dependencia de macro, recarga una Session de archivo con `Reload()` y ejecútala de nuevo para completar la inicialización, o carga el código fuente actualizado con `LoadSource()`. Con recarga en caliente habilitada, `Reload()` migra el estado global compatible; `LoadSource()` sustituye el módulo y restablece su estado. La interfaz pública de macros cambia el formato de bytecode: recompila los archivos `.vslib`/`.vsapp` desplegados con este Core y recompila los consumidores nativos frente a los SDKs coincidentes de Core y C++.

## Procesamiento de anotaciones en tiempo de compilación

Configura Engine y Session con `FEngineConfig::AnnotationProcessing`; Session también expone `SetAnnotationProcessing`/`GetAnnotationProcessing`. Congela el registro de procesadores con `Freeze()` y mantenlo inmutable. Las fábricas crean procesadores independientes para cada preparación de declaraciones. Mantén vivas sus bibliotecas nativas y capturas de callbacks. Configura `FCppCodegenBackend` mediante `FCodegenOptions::AnnotationProcessing` para AOT de C++.

Los procesadores se ejecutan de forma síncrona en el hilo de compilación. Los callbacks de preparación no deben ejecutar ni mutar la misma Session; esas operaciones reentrantes se rechazan. La cancelación propaga la excepción `FAnalysisCancelled` de Core. La cancelación o el fallo de compilación preservan el programa activo. `FRunResult::Diagnostics` conserva advertencias, información y sugerencias (`Warning`/`Information`/`Hint`), y el flujo de errores también informa de ellos; los diagnósticos no fatales no convierten el éxito en fallo. Los resultados de `RunSource`/`RunFile` incluyen diagnósticos de compilación y ejecución.

Utiliza `ReadDependency` para entradas externas que afecten a la generación. Los aciertos de caché siguen preparando declaraciones primero; la identidad del procesador, la configuración, el contenido generado y las dependencias participan en la clave de caché. Establece `Cacheable=false` para procesadores cuyos resultados no sean reproducibles. Los presupuestos personalizados también se aplican a bibliotecas importadas que contengan declaraciones generadas. Consulta `VeroScriptAnnotationProcessing.h` y `VeroScriptProgramPreparation.h` de Core, y el consumidor compilable del SDK en `CppMinimal/main.cpp`.

## Integración de consola del host

`IEngineHost` puede implementar `QueryConsole` y `ExecuteConsole` utilizando los tipos en `VeroScriptConsole.h`. Los valores por defecto informan de que no hay capacidades de terminal. `HasConsoleTextOutput`/`WriteConsoleText` habilitan texto exacto sin salto de línea; `FlushConsoleText` completa el texto pendiente. `FStreamEngineHost` reenvía estas operaciones a su flujo subyacente. Los hosts basados en callbacks deben sincronizar las llamadas desde workers y permanecer vivos durante la limpieza. La VM restaura el estilo y la visibilidad modificados en los límites de ejecución. El estado del terminal es compartido: coordina secuencias completas de color/texto/cursor entre tareas.

La interfaz de terminal añade métodos virtuales. Al actualizar, recompila el host y las extensiones nativas relacionadas usando bibliotecas del SDK Core/C++ de la misma compilación. Si utilizas JIT, despliega también el backend correspondiente.

## Procesamiento general de compilación

Engine y Session reenvían `FEngineConfig::CompileProcessing`; Session también proporciona `SetCompileProcessing`/`GetCompileProcessing`. El AOT de C++ utiliza `FCodegenOptions::CompileProcessing`. Congela `FCompileProcessorRegistry` antes de compilar. Cada compilación posee sus instancias de procesador a lo largo de `RawSource`, `ActiveSource`, `Types`, `Members` y `Bodies`; la emisión AOT preparada reutiliza la generación aceptada. Los callbacks se ejecutan en el hilo de compilación y no pueden reentrar en la misma Session.

Utiliza `ReadDependency` para entradas de generación y `Cacheable=false` para procesadores no deterministas. La generación, dependencias, definiciones de anotaciones, retención de comentarios y presupuestos forman parte de la identidad de la caché de bytecode; el procesamiento sigue ejecutándose antes de un acierto de caché. Un reemplazo fallido o cancelado mantiene el programa activo de la Session. `CompileProcessing` y el registro heredado `AnnotationProcessing` comparten transacciones y presupuestos de Core. Para hosts exclusivamente de anotaciones, aumentar el presupuesto heredado de operaciones/código fuente también aumenta el valor por defecto general sin modificar; un registro general o presupuesto configurado explícitamente sigue siendo autoritativo.

Los nombres de anotaciones distinguen mayúsculas y minúsculas por defecto. Para aceptar variantes de mayúsculas/minúsculas ASCII, pasa `false` como último argumento de `RegisterAnnotation` o establece `FAnnotationDefinition::CaseSensitive=false` en `CompileProcessing.AnnotationDefinitions`. Session usa su registro de bindings, un entorno de módulos inmutable usa su catálogo publicado y el AOT de C++ acepta el catálogo mediante `FCodegenOptions::Bindings`. La política rige las suscripciones de procesadores y la reflexión en tiempo de ejecución; `annotation_info.matches_name()` y `annotation_definition_info.case_sensitive()` la exponen. Se preserva la grafía original. Los nombres de argumentos y las claves de metadatos siguen siendo exactos. `@` es significativo para `matches_name()` y `find_annotations()`; `has_annotation()` también acepta nombres sin `@`. Los registros solapados sensibles/insensibles se rechazan, y los cambios de política invalidan las cachés de bytecode. Estas consultas de reflexión requieren el entorno de ejecución Core (VM, Mixed o JIT alojado); el AOT de C++ independiente las rechaza.

`CommentRetention` controla los comentarios de código fuente retenidos; las consultas de anotaciones/comentarios en tiempo de ejecución están disponibles mediante la VM. Recompila los consumidores nativos y los paquetes de scripts binarios frente a bibliotecas Core/C++ coincidentes tras este cambio en el formato de metadatos de código fuente. Consulta `VeroScriptCompileProcessing.h`, `VeroScriptSourceMetadata.h` y el ejemplo del SDK `CppMinimal/main.cpp`.

Al actualizar los SDKs de Core/C++, utiliza un directorio de compilación limpio o recompila todos los objetos nativos. Con MSVC localizado y Ninja en Windows, ejecuta `chcp 65001` en el Símbolo del sistema para desarrolladores antes tanto de la configuración de CMake como de las compilaciones, de modo que el prefijo de inclusión detectado y la salida del compilador utilicen la misma codificación. De lo contrario, Ninja puede no rastrear cambios en cabeceras.

### Inspeccionar declaraciones

<a id="declaration-inspection"></a>

Utiliza `VeroScriptCompile::InspectFile(path, options)` para obtener declaraciones y diagnósticos. Utiliza `InspectSource(source, fileLabel, options, mode)` para código fuente en memoria, o la sobrecarga de `InspectFile` que acepta un modo. Pasa las mismas opciones de compilación y entorno de módulos que el host. Las importaciones, el preprocesamiento y las extensiones de compilación participan en ambos modos.

`Declarations` es el valor por defecto. Tras comprobar `bSuccess`, lee las declaraciones con `GetDeclarations()`. Selecciona `EDeclarationInspectionMode::FullCompile` para comprobar los cuerpos de funciones ordinarias y obtener `CompiledModule` de la misma preparación.

Para reutilizar resultados de inspección satisfactorios, establece `FCompileOptions::bTrackInputSnapshot`. Mantén alineadas las opciones de compilación y cualquier plan de compilación aplicable. Comprueba que el `InputSnapshot` opcional esté presente y que `InputSnapshot->AreInputsCurrent()` devuelva `true` antes de reutilizarlo.

## Extensiones de compilación en script

`FEngineConfig::ScriptCompileExtensions` configura los scripts de compilador; Session expone `SetScriptCompileExtensions`/`GetScriptCompileExtensions`. Configura `Roots`, `RegistrationEntry` opcional, `Configuration`, superposiciones de código fuente y rutas de biblioteca estándar antes de cargar. `import compiler "builder.vs";` en código fuente está habilitado por defecto; `bAllowSourceImports=false` desactiva esa vía de entrada. Despliega el `compiler.vs` correspondiente junto con el SDK.

Las extensiones se ejecutan en una VM aislada en el hilo de compilación, preservando el estado entre fases. El código de negocio generado se ejecuta en el backend seleccionado. Los bindings de negocio no están disponibles automáticamente para las extensiones; proporciona explícitamente `Bindings` exclusivos de compilador y mantenlos vivos durante toda la compilación. Los callbacks de compilador no deben ejecutar ni mutar la misma Session. Los callbacks nativos enlazados permanecen bajo autorización del host.

Un `ExecutionControl` nulo en la extensión hereda el token de ejecución de Engine/Session. En Session sigue a `SetExecutionControl`; un token suministrado explícitamente permanece independiente, aunque inicialmente sea idéntico al token de ejecución. Los setters afectan a compilaciones/recargas posteriores. Los límites `MaxInstructions`, `TimeoutMilliseconds`, de ruta y de puente de la extensión son independientes de los límites de ejecución de negocio; la cancelación es cooperativa y no puede interrumpir callbacks nativos.

La identidad de la extensión, configuración, fuentes, resultados generados y dependencias declaradas participan en la validación de caché. Lee las entradas de generación mediante servicios de dependencia del compilador; los bindings nativos adicionales desactivan la reutilización salvo que se declaren explícitamente deterministas con una `BindingConfiguration` estable. Una compilación/recarga fallida de una extensión preserva el programa activo de la Session. Recompila todos los consumidores nativos y paquetes de scripts binarios con bibliotecas coincidentes del SDK Core/C++ tras actualizar. El consumidor del SDK `CppMinimal` ejercita las rutas de extensión de Session y AOT.

`GetScriptCompileExtensions` devuelve las opciones configuradas, conservando un control heredado nulo. Leer las opciones, cambiar campos no relacionados y volver a asignarlas preserva la herencia.

## Entornos de módulos y extensiones nativas

Asigna a `FEngineConfig::ModuleEnvironment` una instantánea inmutable de `FModuleEnvironment::Create` antes de comprobar, cargar o ejecutar. Engine y Session utilizan su mapeo de módulos, ámbitos de dependencias, recursos, política de compilación y contratos nativos. Un módulo en memoria mapeado puede pasarse a `CheckFile`/`RunFile`/`LoadFile` usando su ruta canónica `veroscript-module:/...`. Las importaciones quedan autorizadas por la instantánea; la instalación no importa declaraciones automáticamente.

Cuando el entorno proporciona `Bindings`, `GetBindingCatalog`, la exportación de bindings y la vista de depuración de Session exponen ese catálogo. Construye bindings combinados antes de publicar el entorno, usando un registro de preparación (o el registro base de `FNativeExtensionRegistry`) para preservar los IDs de tipo. Session rechaza bindings locales en conflicto y registros posteriores; `GetBindingRegistry` lanza `std::logic_error` mientras el entorno publicado posee el catálogo. Un entorno sin catálogo puede seguir usando registros locales de Session.

No se puede sustituir un entorno mientras una Session tiene un programa cargado. Finaliza la ejecución, llama a `Clear`, aplica la nueva configuración y vuelve a cargar. Una configuración rechazada por validación preserva el programa y los ajustes anteriores; un fallo de compilación preserva el programa activo. Las excepciones de `ApplyConfig` siguen su [contrato de resultado de configuración](#apply-config-result). Los callbacks y objetos nativos que escapan retienen el código de su extensión; libera tareas, identificadores invocables y objetos antes de descargar recursos del host. Carga bibliotecas nativas mediante la API explícita `VeroScriptNativeExtensionLoader.h`; recompila consumidores y módulos nativos con el SDK Core/C++ correspondiente y CRT compartido. Los backends JIT conservan su protocolo de carga independiente.

La ruta actual de compilación con entorno utiliza directamente la preparación de Core y no usa la caché persistente de bytecode de Session/Engine. El AOT de scripts puros admite la instantánea; los programas que requieren contratos de paquetes nativos en tiempo de ejecución se rechazan hasta que se proporcione un adaptador de ejecución de destino.

`GetModuleEnvironment` retiene la instantánea actual; el `ModuleEnvironment` prestado de la vista de depuración expone fuentes en memoria mapeadas y contratos de proveedores. Las superposiciones explícitas de código fuente tienen prioridad. Estas describen las entradas de compilación, no una copia congelada del código fuente principal cargado; el host sigue publicando las revisiones reales de `LoadSource`.

## Usar la biblioteca compartida de host C++

<a id="shared-cpp-host"></a>

La biblioteca opcional `VeroScriptCppHost` está disponible para compilaciones de Windows, Linux y macOS. Una distribución C++ de escritorio compilada con `VEROSCRIPT_BUILD_CPP_HOST_LIBRARY=ON` incluye la biblioteca y el contrato de ejecución correspondiente en su componente `Runtime`. Para comprobar tu paquete, busca `lib/cmake/VeroScriptCppHost/VeroScriptCppHostConfig.cmake` dentro de ese componente. Los SDKs C++ de Android e iOS utilizan el diseño estático.

Al compilar desde código fuente, activa la misma opción con el objetivo de la VM de bytecode disponible, y luego instala los componentes `VeroScriptExecutionContract` y `VeroScriptCppHost` en el mismo prefijo. Establece `CMAKE_PREFIX_PATH` de tu proyecto host al directorio `Runtime` extraído o instalado, o a tu prefijo de instalación de compilación desde código fuente. Sustituye `my_host` por tu objetivo existente. En Windows, haz que el directorio `bin` del prefijo elegido esté disponible para el host al iniciarse para que pueda cargar la DLL y sus dependencias de ejecución.

```cmake
find_package(VeroScriptCppHost CONFIG REQUIRED)
target_link_libraries(my_host PRIVATE VeroScript::VeroScriptCppHost)
```

Incluye `VeroScriptCppHost.h` y llama a `CreateCppHostSession(host)` con tu `IEngineHost`. Comprueba si el resultado es nulo, incluido cuando difiere la identidad de la ABI del SDK. En el hilo de creación, llama a `Configure` antes de cargar código fuente. La biblioteca proporciona su VM de bytecode enlazada como respaldo cuando dejas abierta la selección de VM. Utiliza `LoadSource`, `Run` y `CallFunction` mediante `ICppHostSession`.

Una extensión nativa independiente puede enlazar el objetivo solo de cabeceras `VeroScript::VeroScriptExecutionContract`. Pasa su ruta y opciones de registro como un `FCppHostExtension` a `CreateEnvironment` y usa el entorno resultante en tu configuración. Utiliza la misma compilación del SDK, modo de lenguaje C++ y entorno de ejecución en el host, la biblioteca y las extensiones. Mantén vivos `IEngineHost` y la biblioteca durante su uso. Llama a `Release()` en el hilo de creación y libera todos los valores devueltos, entornos y servicios antes de descargar la biblioteca.

## APIs numéricas exactas

`SetNumericLimits`/`GetNumericLimits` en Session configuran `FNumericLimits`. `VeroScriptNumerics.h` proporciona `FBigInteger`/`FRational` inmutables y operaciones comprobadas `Numerics::Try*` con `FNumericOperationContext` (`Limits`/`Work`). Cero selecciona valores por defecto finitos; trabajo/cancelación, errores y salidas sin modificar en caso de fallo permanecen explícitos. El AOT de código fuente independiente actualmente rechaza las operaciones numéricas exactas de Core.

## Limpieza acotada tras interrupción

<a id="bounded-interruption-cleanup"></a>

Un límite de instrucciones, un tiempo de espera agotado o una cancelación finalizan la ejecución ordinaria. Core ejecuta los bloques `finally` de los ámbitos abiertos y los destructores de script necesarios con una reserva compartida independiente de **16,384 instrucciones lógicas y 50 ms**. Las llamadas anidadas síncronas y las VMs temporales de limpieza comparten esta reserva. El límite agotado o el token de cancelación originales no rechazan inmediatamente la limpieza; los permisos existentes siguen vigentes. La limpieza no puede crear tareas, esperar entrada de consola ni sustituir el fallo original con `exit`.

La primera terminación sigue siendo el error principal. Los fallos secundarios aparecen en `FRunResult.Diagnostics` y `VeroScriptVm::GetCleanupDiagnostics()`. Tras una limpieza satisfactoria, el host puede eliminar límites o restablecer el token de cancelación y volver a llamar. Los cambios de negocio no se revierten.

Una limpieza incompleta, un fallo de limpieza no capturado o el agotamiento de la reserva hacen que `VeroScriptVm::RequiresReset()` y `VeroScriptSession::RequiresReset()` sean `true`. Si se produce una interrupción dentro de un `finally` o destructor ya en ejecución, la limpieza incompleta no se repite y requiere restablecimiento. Las ejecuciones y operaciones de estado retenido posteriores fallan con `diag.execution_state_reset_required`. Llama a `Session.Clear()` y carga un programa nuevo. `Clear` abandona la limpieza de script inconclusa en ese estado inutilizable mientras libera la propiedad nativa; no restablece el token de cancelación del host. Descarta la VM independiente y el estado retenido de Core antes de reutilizarlos. El plazo es cooperativo y no puede interrumpir forzosamente un callback bloqueante del host. VM, Mixed, JIT y las rutas AOT aplicables comparten este contrato de Core. Si una recarga fallida deja la restauración incompleta, o raíces externas impiden `Clear()`, comprueba `RequiresReset()` e `IsLoaded()` después de `Clear` y vuelve a crear la Session cuando no pueda restablecerse. No reanudes la ejecución en la instancia inutilizable.

## Argumentos de selección de backend de Session

`VeroScriptSession::SetVmBackendPath` / `SetJitBackendPath`

Estos setters de Session aceptan un archivo/directorio compatible o un ID de backend instalado cuando el entorno de módulos proporcionado dispone de su resolutor. `auto` solicita candidatos del entorno; para VM puede usar el respaldo retenido del producto. `none` o una cadena nativa vacía desactivan la selección; `""` se mapea a esa solicitud vacía. En una nueva sesión, omitir un ajuste de backend permite la selección del entorno; difiere de borrar explícitamente ese ajuste. Al reconfigurar una sesión existente, omitir la selección de VM preserva su dominio de ejecución. Una selección explícita fallida preserva el backend anterior. Configúralo en el hilo creador inactivo; los cambios de VM deben preceder a la ejecución porque el dominio permanece congelado tras `Clear`/recarga. La selección de JIT sigue siendo independiente de la política de ejecución VM/Mixed/JIT.

Las reglas unificadas de selección automática, explícita y desactivada están documentadas en [Selección de backends de servicio](../../../../../../../VeroScript/Resources/Docs/User/es-ES/introduction.md#backend-selection).

`BytecodeVm::Configure(FEngineConfig&)` suministra `FallbackVmBackendFactory`; `VmBackendFactory` / `VmBackendPath` explícitos tienen prioridad. Una Session preserva el respaldo del producto para que `SetVmBackendPath("auto")` pueda restaurarlo antes de la ejecución.

## Ejecución persistente y consolidación de recargas

Las funciones ordinarias en una Session persistente pueden utilizar su backend Mixed/JIT seleccionado. Los rangos de inicialización retenidos, la depuración y la limpieza acotada mantienen la ruta VM. Las operaciones nativas no admitidas siguen recurriendo a la VM antes de entrar; las reglas de instrucciones, tiempo, cancelación, permisos y profundidad de llamada no cambian.

Los cuerpos de métodos interceptados admitidos también usan negociación de capacidades de backend; las llamadas anidadas mediante `Proceed` conservan la interceptación, la escritura de vuelta de referencias y los controles de ejecución. Los errores de interceptor sin ubicación proporcionada por el host usan el punto de llamada; las ubicaciones explícitas y los errores del cuerpo original se preservan.

Reenviar directamente el resultado original de `Proceed` preserva su límite existente de copia por valor de retorno, incluidas estructuras, tipos de valor nativos y arrays fijos. Un resultado sustituido o prestado sigue recibiendo validación de tipo ordinaria y copia por valor. Los métodos declarados para devolver una referencia conservan la semántica de referencia.

Los bindings nativos y callbacks estables pueden reutilizar código de generación. `IHostBindingCatalog::GetRevision()` publica una revisión de bindings en tiempo de ejecución; cero mantiene inelegibles los catálogos personalizados con callbacks nativos. `FHostBindingRegistry` la actualiza automáticamente. Utiliza `InvalidateRuntimeBindings()` cuando cambios externos afecten al código de callbacks o a la propiedad de su tiempo de vida. Los datos mutables ordinarios leídos por un callback no requieren revisión. No mutes un catálogo durante la ejecución. Los setters de callbacks de Session invalidan el código retenido; cada invocación recibe sus callbacks y servicios actuales.

`RetainMigratableValue(value, root, error)` incorpora explícitamente un grafo mantenido por el host al grafo de migración global ordinario. Se comparten las reglas compatibles de objetos, contenedores, alias, ciclos y clausuras. `root.Read()` devuelve nulo mientras la inicialización de reemplazo está pendiente y se reanuda tras una confirmación satisfactoria o una reversión completada. Los identificadores sin procesar copiados no deben accederse durante la preparación y no se reubican automáticamente. Las raíces ordinarias siguen bloqueando el reemplazo, las raíces de generación siguen expirando y `Load`/`Clear` requieren que se liberen las raíces migrables. La recarga de código fuente requiere `SetHotReloadEnabled(true)`; las recargas transaccionales de paquetes/aplicaciones también utilizan este servicio de migración.

Para una recarga explícita de aplicación, llama a `PrepareReloadApplication` en el hilo propietario inactivo. Inicializa el candidato sin ejecutar `main` e informa de `Prepared` cuando está listo. Llama a `CommitReload` para publicarlo o a `RollbackReload` para restaurar el programa anterior. La ejecución ordinaria, las lecturas de valores retenidos y los cambios de configuración quedan suspendidos hasta la consolidación.

La sobrecarga que recibe `FReloadMigration` mapea nombres antiguos canónicos a nuevos para tipos, globales y funciones. Cada mapeo es uno a uno. Incluye cualificación de módulo y firmas de sobrecarga cuando estén presentes. `HostKeys` reindexa claves de host retenidas en la misma transacción. Utiliza identificadores separados del mismo tipo registrado y protocolo de clave, y mantén estables sus hashes durante la validación.

<a id="selective-root-retirement"></a>

Para retirar raíces específicas al publicar un reemplazo, llama a `PrepareReloadApplication(app, migration, retire)` con un `std::vector<FValueRoot>` de raíces vivas retenidas por `RetainMigratableValue` en esa Session. Hasta la consolidación, las lecturas permanecen suspendidas. `CommitReload` invalida las raíces seleccionadas, incluidas copias del mismo identificador. Tras un `RollbackReload` satisfactorio, las raíces pueden volver a leerse con sus valores anteriores. Las sobrecargas de uno y dos argumentos migran todas las raíces elegibles sin seleccionar ninguna para retiro. Si una raíz separada retiene el mismo valor, esa raíz sigue las reglas ordinarias de migración.

Lee `GetReloadStatus()` en el hilo propietario. `OperationId` es independiente de `PreviousGeneration`, `CandidateGeneration`, `CurrentGeneration` y `CommittedGeneration`. La reversión restaura la generación activa. Los candidatos posteriores reciben números de generación nuevos. `Rejected` deja intacto el programa actual; `Pending` significa preparado en espera; `RolledBack` significa restauración completada; `Applied` significa inicialización confirmada; `AppliedWithErrors` significa que falló la ejecución de negocio posterior o la limpieza de valores en retiro. `ResetRequired` concuerda con `RequiresReset()` y prohíbe ejecuciones posteriores; vuelve a crear la Session si la reversión o la limpieza no pueden completarse. La instantánea describe la solicitud de recarga aceptada más reciente. La reversión de scripts no deshace los efectos secundarios nativos del host.

Core, la integración C++ y el código fuente de Application admiten rutas UTF-8 en C++17 y C++20 mediante `PathUtil::FromUtf8` / `ToUtf8`. Mantén habilitado el soporte normal de `char8_t`. Recompila los backends y módulos nativos frente a la implementación Core correspondiente incluso cuando coincidan las cadenas de versión de producto.

### Validar una recarga preparada

<a id="prepared-reload-validation"></a>

Utiliza este flujo de trabajo con un SDK de Session cuyo `VeroScriptSession.h` declare `ValidatePreparedReload`. Una vez que `PrepareReloadApplication` tiene éxito, puedes pasar un validador a `ValidatePreparedReload` en el hilo propietario inactivo. Lee los metadatos del candidato y su generación con `FPreparedReloadView::GetModule()` y `GetGeneration()`. Utiliza `VisitGlobal` para un valor global. Usa un nombre cualificado si un nombre sin cualificar resulta ambiguo. `VisitClassDefaults` evalúa los inicializadores de campos y los bloques por defecto, incluidos los de las clases base, sobre un prototipo separado temporal bajo las restricciones de ejecución de la recarga preparada.

La vista y la referencia al módulo son válidas durante el validador. Los valores y referencias a prototipos son válidos durante sus visitantes. Copia los datos simples que necesites antes de retornar. Mantén los valores de script prestados en solo lectura y déjalos en la Session. Un visitante de valores puede leer otras globales. Llama a `VisitClassDefaults` después de que retorne cualquier visitante activo.

Un validador satisfactorio deja el candidato en `Prepared` para un `CommitReload` o `RollbackReload` explícito. Un retorno falso, una excepción o una evaluación de prototipo fallida rechazan y revierten el candidato. Inspecciona los diagnósticos y `GetReloadStatus()`. La reversión restaura la generación activa y vuelve a habilitar las lecturas para sus raíces de generación supervivientes. La confirmación retira las raíces de la generación anterior y consolida las raíces migrables. Vuelve a crear la Session si `RequiresReset()` es `true`.

## Corrutinas controladas por el host

<a id="host-driven-coroutines"></a>

Selecciona un backend de VM que anuncie `VmCoroutineCapability` antes de habilitar corrutinas. En el hilo propietario de la Session, llama a `SetCoroutinesEnabled(true)` antes de cargar el programa. `StartCoroutine(name, arguments, handle)` ejecuta una función libre y acepta valores de argumentos sin almacenamiento de ejecución prestado. Utiliza `ResumeCoroutine(handle)` y `GetCoroutineState(handle)` en el mismo hilo. Utiliza `CancelCoroutine(handle)` o `CancelCoroutines()` para cancelar. Finaliza las corrutinas activas antes de cargar o recargar otro programa.

Lee `FCoroutineResult.State` y `Execution`. `Yielded` pausa en `yield`. `Value.Read()` devuelve nulo para un `yield` vacío y un puntero de valor para `yield false`. `Waiting` indica un `await` inconcluso. Reanudar mientras la tarea sigue pendiente devuelve `Waiting`. `Completed`, `Cancelled` y `Failed` finalizan la invocación.

El inicio captura los límites de ejecución y el token de cancelación. Las instrucciones se acumulan entre reanudaciones y el plazo sigue transcurriendo mientras está suspendida. La interrupción utiliza [limpieza acotada](#bounded-interruption-cleanup). Si `RequiresReset()` devuelve `true`, sigue el procedimiento de restablecimiento antes de reutilizar la Session.

## Herencia de clases de host y prototipos de objetos

`FHostBindingRegistry::SetTypeBase(derived, base, errorId)` registra herencia entre dos clases de host registradas del mismo proveedor. Rechaza ciclos. Para permitir que una clase de script derive de una clase de host, habilita por separado `SetTypeInheritable` en ese tipo de host. Configura el registro antes de compilar scripts que utilicen esos tipos.

`CreateObjectPrototype` inicializa almacenamiento de campos separado y omite la fábrica de subclases de host. Utiliza `ApplyClassDefaults` en el prototipo cuando se necesiten bloques de valores por defecto de clase. Durante `CreateObjectStorage`, la fábrica de subclases puede llamar a `ConstructionReceiver->FillFromPrototype` a través de su contexto de callback. Utiliza un prefijo de diseño de campos compatible de la misma Session y generación de programa. La vista del receptor solo es válida durante el callback.

## Observación de campos de contenedor y sustitución de claves de host

`ObserveContainerField(object, field, error)` notifica las mutaciones realizadas a través de alias del contenedor compartido como mutaciones de ese campo mientras su propietario está vivo. Llámalo en el hilo propietario inactivo de la Session. Un contenedor compartido puede tener un único propietario de campo observado a la vez. Los arrays fijos conservan semántica por valor.

`RemapHostKeyIdentity(current, replacement, error)` reindexa una clave de host almacenada en contenedores persistentes. Requiere una Session cargada e inactiva sin corrutinas activas ni reversión pendiente. Conserva ambas cargas útiles de clave durante la validación. Las referencias ordinarias al objeto antiguo no se ven afectadas. Utiliza un reemplazo con el mismo tipo registrado y protocolo de clave. Una colisión de clave rechaza el cambio antes de la publicación.

## Clave de caché de bytecode (`CPP-01`) y opciones de compilación incremental

- **Caché de bytecode en archivo (`vs-env-vsbc-v2`)**: la clave de caché en archivo del SDK de C++ (`vs-env-vsbc-v2`) incorpora la política de compilación efectiva completa (definiciones, macros predefinidas, raíces de importación/stdlib, políticas de importaciones circulares y acceso al proyecto, y extensiones de compilación activas), y su archivo adjunto `vs-env-proof-v1` registra `ver=3` (`CompileInputProofVersion = 3`; las entradas heredadas `ver=2` se invalidan y recompilan automáticamente). Cuando la compilación produce advertencias, el motor recurre a compilar desde código fuente para que las advertencias nunca se pierdan silenciosamente en ejecuciones en caché (`CPP-01`).
- **Reutilización incremental y compilación paralela (`FCompileReuseSession` / `FCompileOptions`)**: `FCompileOptions` añade `MaxParallelCompileThreads`, `IncrementalCacheDirectory` e `IncrementalCacheMaxBytes` (por defecto 64 MiB) estrictamente al final con valores por defecto, preservando la inicialización agregada y la ABI C de Interop `0x102`. Cualquier discrepancia en la caché `VSIC v3`, fragmento heredado `VSIC v1`/`v2`, corrupción, procesador con `Cacheable = false`, advertencia o directorio sin permisos de escritura recurre silenciosamente a la compilación en memoria.

<!-- docs-navigation -->

---

[Documentación de usuario](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../en-US/embedding.md) · [de-DE](../de-DE/embedding.md) · [es-ES](embedding.md) · [fr-FR](../fr-FR/embedding.md) · [it-IT](../it-IT/embedding.md) · [ja-JP](../ja-JP/embedding.md) · [ko-KR](../ko-KR/embedding.md) · [pt-BR](../pt-BR/embedding.md) · [ru-RU](../ru-RU/embedding.md) · [zh-CN](../zh-CN/embedding.md) · [zh-TW](../zh-TW/embedding.md)
