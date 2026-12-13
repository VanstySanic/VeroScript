# Servicios JIT y concurrencia del núcleo

[Backends de VM reemplazables](vm-backends.md)

<a id="native-abi-version"></a>

`VEROSCRIPT_VERSION_CODE` codifica la versión del producto (`VEROSCRIPT_VERSION`) como `major:8`/`minor:8`/`patch:16` bits. El protocolo de enlace del módulo JIT y los campos `CoreVersion` de JIT/AOT utilizan este mismo valor; el descriptor AOT de C lo denomina `core_version`. No existe un contador independiente de versión de contrato o API JIT. La compatibilidad binaria sigue requiriendo huellas de encabezados públicos, diseños de descriptores, cadena de herramientas y comprobaciones de plataforma; AOT también verifica la identidad de implementación del núcleo. Recompile los consumidores C++ estáticos y los binarios de backend con encabezados y bibliotecas coincidentes. Las versiones de lanzamiento de paquetes siguen siendo metadatos independientes.

## Propiedad y selección

Consulte [Backends de VM reemplazables](vm-backends.md#vm-provider-assembly).

[El módulo opcional AsmJit](../../../../../Modules/Execution/VeroScriptAsmJit/Resources/Docs/Developer/es-ES/index.md) es propietario de la IR, la reducción, la emisión nativa, la ejecución Linear portátil, los adaptadores ABI, los destinos directos y la memoria temporal de ejecución. Sus encabezados privados y macros de arquitectura no forman parte del Core SDK. Core informa `backend-services`; consulte la descripción de la factoría seleccionada para conocer el destino real y las capacidades nativas.

## Compilación e invocación

`EJitCompilationResult` distingue `Ready`, `Unsupported`, `Deferred` y `Failed`. El código no soportado y los aplazamientos de recursos sin cambios pueden utilizar la VM; un fallo de compilación es un error. La publicación sigue la validación de propiedad, servicios y recursos. La identidad del programa incluye las generaciones de módulos y enlaces nativos.

`EJitInvocationResult` distingue `NotEntered`, `Returned`, `ControlTransfer` y `Failed`. Solo `NotEntered` permite la repetición en el intérprete. Una vez iniciada la entrada, los fallos, `throw`, la salida y la cancelación se propagan sin repetir efectos secundarios. Los valores devueltos son comprobados por Core. Los ejecutables conservan su código y su propietario de módulo; los contextos de invocación, tokens de marco y vistas de datos son prestados. Tras una llamada anidada o una reentrada del host, vuelva a adquirir el almacenamiento prestado de objetos y contenedores.

Los encabezados públicos de servicios son `VeroScriptJitRuntimeServices.h`, `VeroScriptJitFrameServices.h`, `VeroScriptJitValueServices.h`, `VeroScriptJitCallServices.h` y `VeroScriptJitScalarServices.h`. Conservan la semántica del intérprete para copias, referencias, campos `const`, despacho de métodos, notificaciones de mutación, errores y profundidad lógica de llamadas.

Un propietario suministrado mediante `SetJitProgramOwner` mantiene viva una generación de módulo inmutable: no modifique su contenido a través de otro alias mutable. Sustituya los módulos en un límite inactivo. La ejecución directa de `VeroScriptVm` no avanza automáticamente la generación de programa ni el propietario configurados. Si sobreviven valores a un cambio de programa, el host debe actualizar esa identidad y mantener vivo el módulo definidor para la limpieza o migración soportada. La sustitución y recarga de sesiones gestionan esta identidad.

## Política, estadísticas y reutilización de sesiones

`FJitPolicy` controla el umbral de calentamiento, los intentos de compilación, las decisiones en caché y la compilación anticipada. Los presupuestos de política en cero significan capacidad ilimitada. `Vm` omite el backend; `Mixed` espera al calentamiento; `Jit` prefiere la compilación sujeta a la política. La gobernanza de ejecución y las capacidades del backend seleccionan una ruta JIT controlada validada o la VM. La depuración y las rutas no soportadas conservan la VM.

`bReuseSessionCode` tiene `true` como valor predeterminado. Las invocaciones elegibles de `Run`, `CallFunction`, `CallMethod` e invocables retenidos comparten en préstamo la misma caché de generación y la cuota acumulada de compilación, incluidos los presupuestos de política ilimitados. La reutilización requiere una factoría inyectada y un modo distinto de VM; la ejecución persistente y las devoluciones de llamada estables pueden reutilizar código. Los catálogos nativos publican revisiones en tiempo de ejecución mediante `IHostBindingCatalog::GetRevision()`. Los cambios de política o configuración, `Reload` y `Clear` invalidan el estado retenido. Una recarga fallida conserva el programa anterior.

`FSessionJitCacheLimits` tiene como valores predeterminados 8 MiB de código ejecutable y 32 MiB de carga útil retenida; cero no permite retención para esa categoría. La memoria temporal se incluye en la carga útil retenida. Un rechazo por recursos recurre a la VM sin volver a descontar cuota de compilación consumida. `FSessionJitCacheStats` informa la contabilidad consolidada de la generación. `FJitStats` es la instantánea de la última ejecución; los contadores de rutas específicos del backend describen la ejecución real. `NativeTypedLoopExecutions`, `DirectNativeCalls` y `CostModelVmFallbacks` permanecen diferenciados. Un respaldo a VM por modelo de coste no es un fallo de ejecución.

## Concurrencia

Core es propietario de la creación de tareas, uniones, tiempos de espera, cancelación cooperativa, canales, mutex, semáforos y valores sincronizados. Los canales bloqueados observan el cierre. Los trabajadores comparten factorías inmutables y el programa propietario, mientras que las instancias, estadísticas, memoria temporal y errores permanecen locales. La finalización de una tarea libera las raíces del lenguaje.

## Validación

Los cambios requieren regresiones de contrato, diferenciales entre backends, de ciclo de vida, depuración y concurrencia. Compile el módulo habilitado, deshabilitado y habilitado sin emisión nativa. Un árbol de código fuente independiente sin el módulo debe compilar Core y los consumidores C++. Conserve las puertas de rendimiento existentes y pruebe la inyección explícita del SDK.

<a id="construction-dispatch"></a>

Durante la construcción o destrucción, los destinos virtuales deben resolverse a través de la fase de ciclo de vida actual de Core. `bConstructionIncomplete` y `bDestroying` requieren esta comprobación; `GetTypeName` y `RuntimeTypeIndex` siguen describiendo el objeto real y el diseño de campos. Una optimización debe declinar antes de producir efectos secundarios cuando no pueda preservar el despacho por fase, y no debe reutilizar una caché virtual ordinaria de tipo real. Las llamadas no virtuales enlazadas explícitamente y las entradas de constructor nativo seleccionadas por Core conservan sus rutas existentes.

## Diagnósticos de ejecución

`PlanReason` / `PlannedKind` describen el plan en caché actual cuando se consulta la instantánea. `Fallbacks` conserva los eventos históricos de rechazo de esa ejecución, incluidas las decisiones de calentamiento previas a una compilación exitosa.

La recopilación detallada utiliza el despacho instrumentado de la VM oficial, lo que puede reducir la fusión de instrucciones y exponer límites adicionales de llamada a Core. Sus tiempos y recuentos de límites no son una medición de la ruta desactivada. Los contadores agregados de entradas reales siguen disponibles sin recopilación detallada.

`NativeLeafEntries` / `NativeCfgEntries` cuentan artefactos compilados. `NativeLeafExecutions` / `NativeCfgExecutions` cuentan entradas ejecutables reales, incluidas las que terminan con errores. Las entradas controladas, los bucles tipados y las llamadas directas anidadas conservan sus contadores separados. `ScalarNativeFastPathCalls` cuenta únicamente la ruta rápida escalar nativa del host. Las entradas Linear, Bridge y trampolín de VM tienen contadores separados. Estos eventos se solapan y no deben sumarse como llamadas de script independientes.

Configure `FJitPolicy::Diagnostics` antes de la ejecución: establezca `MaxFunctions` (por ejemplo 128), `MaxDepth` (256) y opcionalmente `bMeasureTime`. Tras la ejecución, consulte `VeroScriptVm::GetJitDiagnostics()` o `VeroScriptSession::GetLastJitDiagnostics()`. Los registros contienen identidad de función con ámbito de generación, módulo, tipos de entrada reales, resultados, histogramas de respaldo y nanosegundos inclusivos/propios opcionales. Solo se registran límites de llamada a Core; las operaciones en línea y la recursión nativa directa sin entrada a Core no tienen registros separados. Los tiempos inclusivos se solapan; el tiempo propio resta únicamente los hijos registrados. La ejecución más externa restablece la instantánea; la reentrada y la limpieza pertenecen a esa ejecución. `ResetJitStats()` también la borra.

Establezca `MaxSites` junto con `MaxFunctions` para recopilar registros acotados de sitios de bucles y llamadas directas. `BytecodeOffset` identifica una ubicación en el plan JIT ejecutado. La inserción en línea puede desplazar los desplazamientos respecto al bytecode original de la función. Utilice diagnósticos de origen para las ubicaciones de origen.

El valor predeterminado `MaxFunctions=0` no realiza ninguna asignación de registros, lecturas de reloj ni registro de eventos. La recopilación está acotada a 4096 funciones, profundidad 32768 y 4096 bytes por nombre/motivo. `DroppedRecords` indica cobertura parcial. Desactive la medición de tiempo para una recopilación solo de recuentos. Realice pruebas de rendimiento con los diagnósticos desactivados y ejecute una pasada de diagnóstico aparte.

`GetFunctionReason()` / `GetFunctionFallbackReason()` exponen las decisiones de compilación y el último rechazo en tiempo de ejecución, incluidos los planes de VM exitosos. Las limitaciones obligatorias de excepciones, referencias y propiedad son distintas de la selección por modelo de coste; las restricciones de tiempo de ejecución desconocidas utilizan `RuntimeGuard`. `CostModelVmFallbacks` excluye los respaldos obligatorios por `finally`/referencias. Un respaldo razonable a VM sigue formando parte de la política normal de ejecución.

`finally` conserva el desenrollado de Core y la limpieza acotada. El orden y recuento de los getters y el estado de enlace explícito no cambian. Una expresión escalar acotada puede actualizar una captura de referencia escribible simple sin devoluciones de llamada ni gobernanza; las capturas con alias o múltiples, los envoltorios de solo lectura, los orígenes de mutación y las comprobaciones fallidas conservan la ejecución canónica. Las cachés reutilizadas de búsqueda de marcos están protegidas por función, módulo y generación.

Los contadores agregados se asignan a través de las API existentes de C Interop, C++, C# y Python. Las instantáneas detalladas están disponibles en Core/C++. Recompile Core, VM, JIT, Interop y consumidores nativos coincidentes tras estos cambios en diseños y servicios públicos.

<!-- docs-navigation -->

---

[Documentación para desarrolladores](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/es-ES/index.md)

Idioma: [en-US](../en-US/jit-and-concurrency.md) · [de-DE](../de-DE/jit-and-concurrency.md) · [es-ES](jit-and-concurrency.md) · [fr-FR](../fr-FR/jit-and-concurrency.md) · [it-IT](../it-IT/jit-and-concurrency.md) · [ja-JP](../ja-JP/jit-and-concurrency.md) · [ko-KR](../ko-KR/jit-and-concurrency.md) · [pt-BR](../pt-BR/jit-and-concurrency.md) · [ru-RU](../ru-RU/jit-and-concurrency.md) · [zh-CN](../zh-CN/jit-and-concurrency.md) · [zh-TW](../zh-TW/jit-and-concurrency.md)
