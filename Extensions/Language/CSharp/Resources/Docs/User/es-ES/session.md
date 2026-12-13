# Sesiones y tiempo de ejecución de C#

## Despliegue

Haz referencia al paquete `VeroScript.CSharp` y despliega una biblioteca compartida de confianza `VeroScriptInterop` para el sistema operativo y la arquitectura. El paquete administrado no instala un tiempo de ejecución de .NET ni activos nativos RID. Si la biblioteca nativa no está en un directorio seguro del cargador, establece `VEROSCRIPT_INTEROP_LIBRARY` con una ruta absoluta. Las rutas relativas de biblioteca se rechazan para evitar ambigüedad en la búsqueda del directorio de trabajo. Establece esta ruta antes de la primera llamada al SDK. Las llamadas posteriores reutilizan la biblioteca nativa seleccionada.

El paquete proporciona activos administrados para .NET 8 y .NET 9. El host elige el despliegue dependiente del marco o autónomo; la biblioteca nativa debe seguir coincidiendo con la arquitectura del proceso.

## Configuración

`VeroScriptConfiguration` incluye:

| Propiedad | Significado |
| --- | --- |
| `ImportPaths` | Rutas de búsqueda adicionales para módulos. |
| `ImplicitImportPaths` | Archivos importados implícitamente en cada módulo de código fuente. |
| `ScriptArguments` | Argumentos pasados a `main(string[] args)`. |
| `Defines` | Macros de tipo objeto o definiciones de compilación condicional. |
| `StandardLibrarySearchPaths` | Raíces adicionales de la biblioteca estándar. |
| `SourceOverlays` | Reemplazos en memoria de ruta/código fuente. |
| `PredefinedMacros` | Macros estructuradas de estilo host. |
| `BytecodeCacheDirectory` y `UseBytecodeCache` | Ubicación e interruptor de la caché de bytecode. |
| `MaxCallDepth` | Límite de recursión por ejecución; cero usa el valor predeterminado del tiempo de ejecución. |
| `MaxInstructions` | Máximo de instrucciones ejecutadas entre la VM y rutas JIT controladas elegibles; cero significa ilimitado. |
| `TimeoutMilliseconds` | Límite de tiempo real de ejecución; cero significa ilimitado. |
| `EnableExecutionControl` | Habilita la cancelación cooperativa para la sesión. |
| `CapabilityPolicyEnabled` | Habilita la política de efectos secundarios de la biblioteca estándar. |
| `AllowedScriptCapabilities` | Concede capacidades de archivos, entorno, consola y creación de tareas cuando la política está habilitada. |
| `ExecutionBackend` | `Vm`, `Mixed` (predeterminado) o `Jit`. |
| `AllowCircularImports` | Indica si se permiten grafos de módulos cíclicos. |
| `AllowProjectWideAccess` | Indica si las declaraciones no exportadas se comparten en todo el proyecto. |

Aplica la configuración antes de cargar el código fuente:

```CSharp
session.ApplyConfiguration(new VeroScriptConfiguration
{
	ImportPaths = ["modules"],
	ScriptArguments = ["release"],
	ExecutionBackend = VeroScriptExecutionBackend.Mixed,
	UseBytecodeCache = true,
	AllowCircularImports = true,
});
```

## Carga, ejecución y llamadas

`LoadSource` compila un búfer de código fuente en memoria y `LoadFile` carga un archivo. `Run(VeroScriptRunMode.Script)` inicializa el módulo e invoca `main`; `Eval` usa la ruta de evaluación incremental. `EvalOnce` ejecuta la inicialización sin `main` y permite la ejecución JIT del inicializador con el backend seleccionado. Las sesiones ordinarias inicializan un estado nuevo en cada ejecución; las sesiones con recarga en caliente conservan las variables globales inicializadas y utilizan la VM para la inicialización retenida. Este modo requiere `VeroScriptCapabilities.EvalOnce`; los tiempos de ejecución más antiguos lanzan `NotSupportedException` antes de ejecutar. Una sesión también puede cargar o recargar un `VeroScriptPackage`. `Clear` descarta el estado del programa cargado y `SetInput` suministra el búfer utilizado por las funciones de entrada de la biblioteca estándar para la siguiente ejecución.

Después de cargar, usa `IsLoaded` para inspeccionar el estado de la sesión y usa `CallFunction`, `CallMethod`, `Construct`, `GetField`, `SetField`, `GetGlobal` y `SetGlobal`. La sobrecarga que acepta un `VeroScriptValue` de destino evita asignar un contenedor de retorno separado cuando el host ya posee uno.

Usa `HasFunction` y `HasMethod` antes de llamadas opcionales. Habilita explícitamente la recarga de código fuente con preservación de estado antes de llamar a `Reload`:

```CSharp
session.HotReloadEnabled = true;
var reloaded = session.Reload();
```

Llama a `GetReloadStatus()` en el hilo creador después de `Reload`, `ReloadPackage` o la ejecución que inicializa el reemplazo. `Pending` significa que el candidato espera inicialización, `RolledBack` restaura la generación anterior y `AppliedWithErrors` significa que el candidato se confirmó antes de un error posterior. Inspecciona `CommittedGeneration` y `OperationId` para identificar el resultado. Para `ResetRequired`, llama a `Clear` y vuelve a cargar el programa. Recrea la sesión si no se puede limpiar. Esta consulta preserva los diagnósticos y requiere `VeroScriptCapabilities.ReloadStatus`.

Cuando un resolvedor de backend rechaza `ApplyConfiguration`, lanza `VeroScriptException` con el motivo nativo y conserva la política de cancelación anterior. Un cambio rechazado de `HotReloadEnabled` también lanza una excepción. Inspecciona `GetReloadStatus()` y sigue la instrucción de recuperación notificada. Los fallos de cancelación informan de la operación de cancelación y de su estado nativo. Cuando el control de ejecución está deshabilitado, el error nativo anterior sigue disponible para el hilo creador.

`VeroScriptRunResult` informa de `Success`, `ExitRequested`, `ExitCode` y el recuento de diagnósticos. Los fallos de compilación y de script/tiempo de ejecución normalmente se devuelven como `Success == false`. El rechazo de propiedad nativa también puede devolver una ejecución fallida con diagnósticos estructurados; comprueba el resultado y `GetDiagnostics()`. Otros fallos de estado nativo lanzan `VeroScriptException`; las comprobaciones administradas de argumentos, ciclo de vida y compatibilidad de ABI lanzan sus excepciones administradas correspondientes.

## Límites de ejecución, cancelación y capacidades

`MaxInstructions` y `TimeoutMilliseconds` son límites cooperativos por ejecución; cero deshabilita el límite correspondiente. La VM y las rutas JIT controladas elegibles preservan la contabilidad de instrucciones, los límites, la cancelación y las restricciones de capacidades. El modo `Mixed` controlado recurre a la VM de forma predeterminada; habilita `VeroScriptJitPolicy.EnableControlledMixed` únicamente después de medir la carga de trabajo de destino. La selección explícita de `Jit` es independiente de este interruptor. Las entradas no admitidas o preferentes de VM mantienen el respaldo controlado en la VM. Un límite o una solicitud de cancelación no termina forzosamente un callback del host nativo o administrado que ya esté en ejecución.

Cuando `EnableExecutionControl` es `true`, llama a `RequestCancellation()` para solicitar la cancelación de la ejecución activa. Es seguro entre hilos y es la única operación de sesión que puede llamarse desde un hilo no propietario. Mantén viva la sesión hasta que regrese la llamada. La solicitud es cooperativa y puede observarse únicamente en puntos seguros de ejecución. Aplicar correctamente una configuración restablece el token de cancelación de la sesión, de modo que esta pueda prepararse para otra ejecución tras una cancelación.

Cuando `CapabilityPolicyEnabled` es `true`, solo los indicadores en `AllowedScriptCapabilities` están disponibles para los efectos secundarios de la biblioteca estándar: `FileRead`, `FileWrite`, `FileDelete`, `EnvironmentRead`, `EnvironmentWrite`, `ConsoleInput`, `ConsoleOutput`, `TaskSpawn` y `ProcessDirectoryChange`. `chdir` requiere tanto `EnvironmentWrite` como `ProcessDirectoryChange`. La política cubre las funciones integradas; los callbacks del host siguen siendo responsables de su propia autorización. Con la política deshabilitada, estas funciones integradas conservan el comportamiento predeterminado de permitirlo todo.

## Diagnósticos y localización

Usa `GetDiagnostics()` para registros estructurados y `GetDiagnosticArguments(index)` para los marcadores de posición del catálogo. `FormatDiagnostic` formatea un registro en el idioma actual del proceso. `VeroScriptRuntime` expone `AbiVersion`, `RuntimeVersion`, `HostPlatform`, `Capabilities`, `CurrentLanguage` y el JSON de idiomas disponibles. `GetLastError()` devuelve el texto de error más reciente a nivel de sesión cuando un fallo de transporte o del adaptador necesita contexto adicional.

```CSharp
VeroScriptRuntime.CurrentLanguage = "zh-CN";
var diagnostic = session.FormatDiagnostic(0);
```

Los mensajes del tiempo de ejecución utilizan el catálogo seleccionado. Los errores exclusivos del adaptador y los marcadores de posición de respaldo usan texto en inglés.

## Backends y política JIT

`Mixed` utiliza compilación JIT para las funciones admitidas y respaldo en VM para el resto. `Jit` solicita compilación anticipada, pero no es un modo estricto sin respaldo; `Vm` es solo intérprete. Un depurador conectado fuerza la ejecución en la VM. La recarga en caliente usa la VM para la inicialización retenida. Las llamadas elegibles pueden usar el backend JIT seleccionado.

```CSharp
session.SetJitPolicy(new VeroScriptJitPolicy(
	MixedHotCallThreshold: 2,
	MaxCompileAttempts: 256,
	MaxCachedEntries: 256,
	EagerCompileBudget: 64));
VeroScriptJitStats stats = session.GetLastJitStats();
```

Las estadísticas describen la actividad de compilación, despacho, respaldo, presupuesto y rutas rápidas de la ejecución más reciente. `DirectNativeCalls` cuenta las llamadas JIT con ámbito de generación que alcanzaron otra entrada nativa sin pasar por el puente de valores de la VM. Son contadores de diagnóstico, no garantías de rendimiento. Mide ejecuciones normales sin depuración con entradas fijas y ten en cuenta el calentamiento.

### Capacidades y contadores del JIT nativo

`NativeLeafExecutions`, `NativeCfgExecutions`, `BridgeExecutions`, `LinearExecutions` y `VmTrampolineExecutions` cuentan entradas ejecutables ordinarias reales durante la ejecución más reciente, incluidas las entradas que salen con errores o transferencias de control. Las propiedades `*Entries` correspondientes cuentan artefactos generados. Una caché caliente puede ejecutarse sin compilar; `GetJitCacheStats().CompileAttempts` sigue siendo acumulativo para el contexto de caché retenido. `ScalarNativeFastPathCalls` cuenta llamadas nativas del host; las llamadas directas y los kernels de bucles tipados son eventos anidados, por lo que no deben sumarse a las entradas ordinarias. Los tiempos de ejecución compatibles más antiguos devuelven cero para los contadores que no proporcionan. Estas son estadísticas agregadas; los diagnósticos JIT opcionales por función siguen formando parte de la API nativa Core/C++.

`CostModelVmFallbacks` es el subconjunto de `Fallbacks` seleccionado deliberadamente cuando se prevé que una ruta compilada válida cueste más que la VM; no es un fallo de compilación ni un cambio en la semántica del script. `NativeTypedLoopExecutions` cuenta invocaciones de kernels nativos de bucles tipados, incluidas invocaciones que notifican un fallo en tiempo de ejecución visible en el código fuente. No es un contador de éxitos. Comprueba `session.GetJitBackendInfo().CapabilityFlags` para `VeroScriptJitBackendCapabilities.NativeCode` y `VeroScriptJitBackendCapabilities.NativeTypedLoops` por separado. No infieras ninguna de las dos capacidades a partir de `HostPlatform` ni de un contador distinto de cero.

La capacidad `ControlledExecution` del backend informa del soporte para ejecución JIT controlada. `ControlledNativeExecutions` cuenta invocaciones de entradas nativas controladas y `AotExecutions` cuenta invocaciones de entradas AOT. Ni el soporte ni la activación de la política garantizan que una entrada determinada se ejecute de forma nativa.

### Caché reutilizable de código de sesión

Esta caché es independiente de la caché de bytecode. Cuando `VeroScriptRuntime.Capabilities` incluye `SessionJitCache`, usa `SetJitCacheLimits`, `GetJitCacheLimits` y `GetJitCacheStats` para gobernar el código compilado retenido por ejecuciones de sesión elegibles. `VeroScriptJitPolicy.ReuseSessionCode` es `true` de forma predeterminada. Un `MaxCompileAttempts` o `MaxCachedEntries` en cero significa recuentos ilimitados, incluido en el contexto retenido; los techos de bytes de código nativo y carga útil completa siguen aplicándose. La reutilización requiere un backend efectivo distinto de VM y una revisión estable para los enlaces de funciones nativas. Los cambios en enlaces o callbacks invalidan el contexto. La ejecución controlada puede reutilizar un contexto con requisitos de gobierno coincidentes. Los valores predeterminados son 8 MiB de código nativo y 32 MiB de carga útil total retenida; cero no permite ninguna retención del recurso correspondiente. Las estadísticas de caché son valores acumulativos estabilizados para el contexto de caché actual, no contadores de memoria en vivo ni de todo el proceso. Cambiar la política, los límites de caché, el backend, la configuración, la generación del módulo, los enlaces o el estado de recarga en caliente/observabilidad invalida ese contexto; alcanzar un límite de recursos recurre al respaldo de forma segura en lugar de cambiar la semántica del script.

## Concurrencia y callbacks

Las sesiones tienen afinidad con el hilo creador. Los callbacks de script pueden llegar de forma concurrente desde hilos de trabajo de la VM, así que sincroniza el estado administrado compartido. Los callbacks de salida, diagnóstico y mutación no pueden notificar fallos a través de la ABI; sus excepciones quedan contenidas. Las excepciones de funciones del host, interceptores, fábricas genéricas y serialización se convierten en fallos de callback.

## Selección independiente de la VM

<a id="vm-execution-domain"></a>

El producto estándar de Interop ensambla explícitamente la VM de bytecode. La selección de VM es independiente de `ExecutionBackend` y de la selección de JIT. En el hilo creador inactivo, usa `SetVmBackend(path)` para seleccionar un archivo o directorio de biblioteca de intérprete compatible; `null` o vacío limpia la selección. Un reemplazo fallido conserva la elección anterior. `GetVmBackendInfo()` copia su identidad, versión, destino, ruta de biblioteca, capacidades brutas de VM y estado seleccionado/congelado. Las selecciones estáticas tienen una ruta de biblioteca vacía. Los bits de capacidades de la VM describen bytecode (1), gobierno (2), depuración (4), recarga en caliente (8) y limpieza (16), independientemente de los indicadores de capacidades del proceso.

Comprueba `VeroScriptCapabilities.VmBackendSelection`; los tiempos de ejecución más antiguos con la misma ABI que carezcan de esta característica lanzan `NotSupportedException` antes de llamar a las exportaciones opcionales. La ejecución confirmada congela el dominio, incluidos el JIT y las extensiones de compilación. `Clear` y la recarga no lo descongelan: crea una nueva sesión para cambiar una elección congelada. Limpiar la selección no restaura la VM del producto y puede dejar la ejecución sin intérprete. Las instantáneas de metadatos administradas siguen siendo legibles después de un reemplazo o liberación.

## Selección explícita de JIT

La política de ejecución y la selección de backend son independientes. Sin un entorno de módulos instalado, el tiempo de ejecución no suministra ningún módulo predeterminado: `Mixed` usa la VM sin un backend seleccionado; `Jit` forzado falla antes de la ejecución. Selecciona un archivo o directorio de biblioteca compatible instalado de forma independiente con `VeroScriptSession.SetJitBackend(path)` mientras la sesión está inactiva en su hilo propietario. `SetJitBackend(null)` / `SetJitBackend("")` deshabilita la selección. Un reemplazo fallido conserva el backend anterior. Usa `GetJitBackend()` / `GetJitBackendInfo()` para la identidad seleccionada real y las capacidades nativas; `backend-services` por sí solo es el contrato de servicios de Core. La ejecución controlada sigue la política JIT controlada descrita arriba. El descubrimiento de archivos/directorios y las reglas de ABI se describen en la guía del JIT.

[JIT](../../../../../../../Modules/Execution/VeroScriptAsmJit/Resources/Docs/User/es-ES/index.md)

```CSharp
using var session = new VeroScriptSession();
session.SetJitBackend("/absolute/path/to/Jit");
session.LoadSource("int main(){ return 0; }");
var result = session.Run();
```

<a id="jit-backend-capabilities"></a>

Consulta `session.GetJitBackendInfo().CapabilityFlags` con `VeroScriptJitBackendCapabilities` para el backend seleccionado. `Capabilities` conserva la máscara nativa sin procesar, incluidos los bits desconocidos. La instantánea posee sus cadenas y sobrevive al reemplazo del backend o a la liberación de la sesión. Sin backend seleccionado, sus indicadores son `None`. `VeroScriptRuntime.Capabilities` a nivel de tiempo de ejecución informa de los servicios de Core y no de las características nativas del backend seleccionado.

<a id="diagnostic-translation"></a>

`VeroScriptRuntime.Translate(englishMessage)` traduce un diagnóstico usando el idioma y los catálogos actuales de todo el proceso. Los mensajes desconocidos, incluidos los caracteres NUL incrustados, se devuelven sin cambios; una entrada vacía devuelve una cadena vacía. Se rechazan la entrada `null` y el UTF-16 no válido. El enlace copia el búfer UTF-8 propiedad del módulo desde `vs_interop_locale_translate` a una cadena administrada y lo libera con `vs_interop_buffer_destroy` tanto en caso de éxito como de fallo.

<a id="session-disposal"></a>

## Liberación de la sesión

Una vez que `VeroScriptSession.Dispose()` tiene éxito, el contenedor administrado rechaza cualquier uso posterior. Una llamada nativa o un desmontaje que ya estén en curso pueden seguir entregando callbacks hasta que regresen. Mantén disponible hasta entonces el estado de aplicación utilizado por esos callbacks. Siguen aplicándose las reglas del hilo creador y de valores prestados.

## Liberación de invocables retenidos

<a id="callable-disposal"></a>

`VeroScriptCallable.Dispose()` invalida inmediatamente el contenedor administrado. Si hay una invocación activa, la destrucción nativa se difiere hasta que regrese su última invocación activa. La liberación no espera detrás de la ejecución nativa, por lo que un callback puede esperar a que otro hilo libere este contenedor. Las invocaciones sobre el mismo contenedor siguen serializadas. Esta regla de ciclo de vida no relaja las comprobaciones de hilo propietario ni el requisito de serializar externamente el acceso a la sesión.

## Servicios de anotaciones y gravedad de diagnósticos

`VeroScriptRuntime.CompileCapabilities` informa de los servicios en tiempo de compilación independientemente de las capacidades de ejecución y JIT. `AnnotationProcessing` habilita `SetAnnotationProcessingService(nint)` con un identificador de servicio opaco y válido proporcionado por una extensión nativa. Adjunta o limpia el servicio en el hilo creador mientras la sesión está inactiva; `0` lo limpia. La sesión copia la configuración, por lo que el llamador puede liberar su identificador después de adjuntarlo. `ApplyConfiguration` conserva el servicio. Mantén válidos el código del procesador y los datos de callbacks hasta su último uso. Los tiempos de ejecución más antiguos con la misma ABI informan `None` y rechazan esta operación con `NotSupportedException`.

`GetDiagnostics()` conserva `Severity`: `Error`, `Warning`, `Information` o `Hint`. Un recuento de diagnósticos distinto de cero no implica un fallo de compilación: las advertencias, información y sugerencias de los procesadores pueden acompañar a `Success == true`. Los tiempos de ejecución más antiguos sin consulta de gravedad siguen siendo legibles e informan `Error`.

## Callbacks de consola del host

`VeroScriptSessionOptions.ConsoleQuery` informa `VeroScriptConsoleInfo`: terminal de salida, soporte de color/cursor/borrado y recuentos visibles de columnas/filas. Las dimensiones no positivas significan desconocidas. Los controles requieren tanto una consulta como `ConsoleControl`; omitir cualquiera de ellos deja los controles sin soporte. `ConsoleControl` recibe `VeroScriptConsoleOperation` y dos enteros: colores ANSI de primer plano/fondo `0..15` o predeterminado `-1`; modo de borrado de línea después/antes/todo `0/1/2`; columna/fila con base cero; visibilidad del cursor `0/1` en el primer argumento. Los argumentos no usados son cero.

`ConsoleWrite` recibe el texto exacto de `std::console::write`, incluido NUL incrustado, sin salto de línea añadido. Omitirlo conserva la salida almacenada en búfer de `Print`. Devuelve `true` solo tras completarse correctamente de forma síncrona. Las excepciones de consulta informan ausencia de capacidades; las excepciones de control devuelven fallo; `false` o una excepción desde el callback de escritura hace fallar la ejecución del script.

Los callbacks permanecen enraizados hasta la destrucción de la sesión, pueden ejecutarse de forma concurrente en trabajadores de la VM y deben sincronizar el estado compartido. El tiempo de ejecución puede restablecer el estilo y mostrar el cursor en la frontera de ejecución, incluso tras un fallo o una cancelación. No liberes la sesión ni vuelvas a entrar en operaciones ordinarias de la sesión desde estos callbacks. La entrada de terminal es independiente de las capacidades de salida. Los nuevos callbacks requieren un tiempo de ejecución nativo coincidente; los tiempos de ejecución más antiguos con la misma ABI conservan la salida por líneas pero ignoran los callbacks de consola finales.

Los scripts cargados mediante el SDK de C# pueden usar alias primitivos en la reflexión ejecutable y en firmas invocables, incluidos contenedores de valores anidados y almacenamiento por referencia. Por ejemplo, `array<long>` puede solicitarse como `array<int64>`. Esto no relaja el signo, el ancho entero, la identidad de objeto ni la constancia de referencia. La ejecución desde código fuente y desde paquetes serializados utiliza las mismas comprobaciones de Core.

Los callbacks de protocolo del host (`Clone`, `Equals`, `Hash`, fábricas de subclases) permanecen enraizados hasta que se libera su último valor nativo sellado, incluso después de liberar la sesión y en otro hilo. Los callbacks no deben acceder a la sesión liberada. Suministrar callbacks de protocolo administrados requiere la exportación nativa opcional de retención de callbacks; los tiempos de ejecución más antiguos con la misma ABI lanzan `NotSupportedException` antes del registro. Si la retención falla después del registro del protocolo, la sesión se cierra para evitar datos de callback no válidos. La reversión de fábricas genéricas libera una sola vez las raíces transferidas o administradas.

## Servicios generales de compilación y entornos de módulos

`SetCompileProcessingService(nint)` adjunta una canalización de compilación nativa del SDK y requiere `CompileCapabilities.GeneralProcessing`; `0` la limpia. Llámalo en el hilo creador de una sesión inactiva con un identificador opaco válido. La sesión copia la configuración, por lo que el llamador puede liberar su identificador después. `ApplyConfiguration` ordinario conserva el servicio. El código del procesador y los datos de callbacks deben sobrevivir hasta su uso final.

`ApplyConfiguration(configuration, moduleEnvironment)` selecciona explícitamente una instantánea nativa inmutable del SDK y requiere `Capabilities.ModuleEnvironment`. `0` la elimina; la sobrecarga de un argumento conserva la selección. Llámalo en el hilo creador de una sesión inactiva. Tras el éxito, la sesión retiene la instantánea y el llamador puede liberar su identificador. Llama a `Clear()` antes de cambiar de instantánea. Los catálogos propiedad del entorno prohíben el registro local y las importaciones de catálogos; prepara en su lugar una instantánea nativa combinada. Los enlaces locales en conflicto se rechazan antes de cambiar la configuración o el estado de cancelación. Mantén cargados los módulos nativos proveedores, de enlaces y de procesadores hasta su último uso. Los tiempos de ejecución más antiguos no compatibles lanzan `NotSupportedException`.

## Argumentos de selección de backend de la sesión

`VeroScriptSession.SetVmBackend` / `SetJitBackend`

Estos establecedores de sesión aceptan un archivo/directorio compatible o un ID de backend instalado cuando el entorno de módulos proporcionado suministra su resolvedor. `auto` solicita candidatos del entorno; para VM puede usar el respaldo del producto retenido. `none` o una cadena nativa vacía deshabilitan la selección; `null` / `""` se asignan a esa solicitud vacía. En una sesión nueva, omitir un ajuste de backend permite la selección del entorno; esto difiere de limpiar explícitamente ese ajuste. Al reconfigurar una sesión existente, omitir la selección de VM conserva su dominio de ejecución. Una selección explícita fallida conserva el backend anterior. Configúralo en el hilo creador inactivo; los cambios de VM deben preceder a la ejecución porque el dominio permanece congelado después de `Clear`/recarga. La selección de JIT sigue siendo independiente de la política de ejecución VM/Mixed/JIT.

Las reglas unificadas de selección automática, explícita y deshabilitada se documentan en [Selección de backend de servicio](../../../../../../../VeroScript/Resources/Docs/User/es-ES/introduction.md#backend-selection).

`VeroScriptRuntime.CompileCapabilities` usa `VeroScriptCompileCapabilities`, por separado de las capacidades de ejecución. Los tiempos de ejecución más antiguos con la misma ABI sin esa consulta informan `VeroScriptCompileCapabilities.None`. `GetJitBackendInfo().CapabilityFlags` usa `VeroScriptJitBackendCapabilities`, incluido `DirectScalarCalls`; estos indicadores describen el soporte del backend en lugar de demostrar que se ejecutó una entrada nativa. `VeroScriptDiagnostic.Severity` clasifica cada diagnóstico estructurado.

<!-- docs-navigation -->

---

[Documentación de usuario](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../en-US/session.md) · [de-DE](../de-DE/session.md) · [es-ES](session.md) · [fr-FR](../fr-FR/session.md) · [it-IT](../it-IT/session.md) · [ja-JP](../ja-JP/session.md) · [ko-KR](../ko-KR/session.md) · [pt-BR](../pt-BR/session.md) · [ru-RU](../ru-RU/session.md) · [zh-CN](../zh-CN/session.md) · [zh-TW](../zh-TW/session.md)
