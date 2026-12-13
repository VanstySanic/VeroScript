# Integración y sesión en C++

## Motor sin estado

`VeroScriptEngine` expone `CheckSource`, `CheckFile`, `RunSource` y `RunFile`
para llamadores que no necesitan estado persistente. Las operaciones de archivo pueden usar el
directorio de caché de bytecode. Las etiquetas de código fuente, flujos de entrada, flujos de salida, flujos
de error, política de importaciones circulares y política de acceso a nivel de proyecto son parámetros
explícitos. El resultado contiene información de éxito/fallo y diagnósticos estructurados;
una línea de error escrita en un flujo no sustituye al objeto de resultado.

## Sesión con estado

`VeroScriptSession` posee el módulo cargado, los registros de host, los puentes de entrada/salida,
la configuración de ejecución y el estado opcional de recarga en caliente. El flujo normal
es:

1. Construir una sesión con un `IEngineHost`.
2. Aplicar la configuración y registrar funciones nativas o tipos de host.
3. Cargar código fuente, un archivo o un paquete validado, o compilar y confirmar un módulo.
4. Ejecutar, invocar una función/método, inspeccionar valores o enumerar metadatos.
5. Limpiar o recargar solo cuando las precondiciones de estado de la operación lo permitan.

La configuración, carga, compilación, confirmación, recarga, limpieza y
mutaciones de bindings se rechazan mientras hay una ejecución en curso. `LoadFile` registra
la ruta de recarga respaldada por archivo. `LoadSource` no crea ninguna. Las operaciones de recarga
validan el reemplazo y el tipo de paquete antes de confirmarlo.

## Evaluación y valores

`Run(ERunMode::Eval)` ejecuta la inicialización del módulo sin llamar a `main`.
Las globales entre llamadas persisten únicamente con `SetHotReloadEnabled(true)`. Las llamadas a funciones y métodos
pueden devolver `FValue`, construir objetos, acceder a campos/globales y retener
invocables. Un invocable retenido se libera explícitamente y puede configurarse para
invocación exclusiva en el hilo propietario. Los serializadores externos operan sobre el tipo
de ejecución registrado y la versión codificada; la serialización, la deserialización y la enumeración
de referencias son operaciones independientes.

## Bindings de host y metadatos

El registro cubre funciones nativas, tipos de host, plantillas genéricas de tipos de host,
miembros, operadores, callbacks de clonado, tipos heredables, enumeraciones con ámbito y
fábricas de subclases. Los errores de registro se notifican mediante IDs de diagnóstico
estables. La reflexión enumera tipos, campos, métodos, funciones, globales,
enumeraciones e interfaces cargados y ofrece acceso de solo lectura a metadatos.

## JIT y limpieza

<a id="session-jit-cache"></a>

La reutilización requiere una fábrica seleccionada, una política efectiva distinta de VM y `FJitPolicy::bReuseSessionCode`. Las invocaciones elegibles de `Run`, `CallFunction`, `CallMethod` e invocables retenidos comparten una caché por generación y una cuota de compilación. Un valor cero en `MaxCompileAttempts` o `MaxCachedEntries` significa sin límite, no desactivado. Las sesiones persistentes y los callbacks estables pueden reutilizar código; los catálogos nativos deben publicar una revisión en tiempo de ejecución mediante `IHostBindingCatalog::GetRevision()`. La ejecución nativa gobernada puede reutilizar código cuando el backend proporciona todas las capacidades de gobernanza requeridas; la Session preserva ese contexto de capacidades entre VMs. Los cambios de configuración, política, backend, módulo o bindings invalidan el código retenido; una recarga fallida preserva el programa anterior. Los valores por defecto son 8 MiB de código ejecutable y 32 MiB de carga útil retenida. `GetJitCacheStats` informa de la contabilidad consolidada de la generación; `GetLastJitStats` describe la invocación más reciente, no la memoria de todo el proceso.

## Gobernanza de ejecución

`SetExecutionLimits` acepta límites de instrucciones y de tiempo real; cero significa
sin límite para el campo correspondiente. `SetExecutionControl` instala un objeto de
cancelación compartido seguro entre hilos, y `RequestCancel` puede invocarse mientras
`Run` está activo. La cancelación es cooperativa y nunca termina forzosamente un
callback nativo ni hace seguro un estado de host no sincronizado.

`SetCapabilities` controla los efectos secundarios de la biblioteca estándar, como operaciones de archivos, entorno, consola y tareas. Core aplica esos permisos en las rutas interpretadas y en las rutas nativas admitidas. Establece `bAllowProcessDirectoryChange` en `false` para denegar `chdir` incluso cuando se permitan escrituras de entorno; `chdir` requiere ambos permisos. `SetExecutionBackend` selecciona `Vm`, `Mixed` o `Jit`. `Mixed` gobernado utiliza la VM por defecto; `SetJitPolicy` con `FJitPolicy::bEnableControlledMixed=true` activa la ejecución nativa dinámica. `Jit` explícito y Core AOT estático seleccionado en `Mixed` son independientes de ese interruptor. La falta de capacidades de gobernanza selecciona la VM antes de entrar; la depuración, los rangos de inicialización retenidos y la limpieza acotada utilizan la VM.

## Llamadas, interceptación y persistencia

La superficie pública de llamadas incluye `HasFreeFunction`, `HasInstanceMethod`,
`CallFunction`, `CallMethod`, `CallMethodBypassingInterceptor`,
`ConstructObject`, `RetainCallable`, `InvokeCallable`, acceso a campos/globales,
`ApplyClassDefaults` y enumeración de reflexión. El método de omisión salta únicamente
el interceptor de entrada seleccionado. Un cuerpo de método puede seguir realizando llamadas anidadas que
se interceptan con normalidad. La propiedad de invocables retenidos, el modo de hilo propietario, la captura
débil de `this` y la invalidación por generación de módulo siguen siendo reglas explícitas de tiempo de vida.

`RegisterExternalSerializer`, `SerializeObject`, `DeserializeObject` y
`EnumerateObjectReferences` utilizan los contratos de serialización y referencias prestadas de Interop.
`Reload`, `ReloadCompiledModule` y `ReloadPackage` preparan y
validan reemplazos de forma transaccional; una inicialización fallida conserva el último
módulo funcional e informa de un diagnóstico estructurado.

## Cuotas de bytes retenidos

Un valor cero en `MaxNativeBytes` o `MaxRetainedPayloadBytes` no permite ningún byte retenido de esa categoría; estos límites de bytes difieren de los presupuestos de política ilimitados cuando son cero.

## Cancelación y entrega al host

<a id="session-control-and-streams"></a>

`RequestCancel()` toma atómicamente una instantánea del control configurado, incluso mientras
el propietario lo sustituye en un punto inactivo. Nulo no tiene efecto; la cancelación no se transfiere a un control distinto. `GetExecutionControl()` es una referencia prestada del hilo propietario. Espera a que terminen
las llamadas de cancelación y la ejecución antes de destruir la Session. Las vistas de línea del host se
toman prestadas solo durante el callback. Un sumidero que lanza excepciones establece un fallo de flujo sin
volver a reproducir el evento intentado al reutilizar o destruir. `ResetForReuse` restaura
el estado del flujo; la destrucción suprime las excepciones de callbacks.

Las sesiones que comparten el mismo token `FExecutionControl` comparten su estado de cancelación.
Finaliza los llamadores de cancelación previos antes de `Reset()` y su reutilización, para que una
solicitud antigua no pueda cancelar la siguiente ejecución que reutilice el token.

## Propiedad de implementación

<a id="session-debug-implementation"></a>

`VeroScriptSessionDebug.h` define el puente de depuración de Session y las vistas prestadas; su implementación reside actualmente en `VeroScriptSession.cpp`. `VeroScriptLiveDebugDomain.h` define el contrato del dominio en vivo propiedad del host, consumido por `VeroScriptDapAdapter.cpp`. Los archivos de entrada `.cpp` correspondientes actualmente contienen solo inclusiones de cabeceras. No infieras la propiedad de implementación a partir de sus nombres. Preserva los contratos de hilo controlador y tiempo de vida anteriores.

## Diagnósticos JIT opcionales

`FJitPolicy::Diagnostics.MaxFunctions` tiene valor por defecto cero, lo que desactiva la recopilación por función. Para habilitarla, actualiza una copia de la política existente con los límites de registros/profundidad y `bMeasureTime` opcional, y luego llama a `SetJitPolicy`.

`GetLastJitDiagnostics()` devuelve una instantánea con propiedad de la última ejecución, retenida tras destruir su VM temporal. Cópiala para conservarla en llamadas posteriores. `Run`, la ejecución con depuración, las llamadas a funciones/métodos, la construcción y la invocación de invocables retenidos capturan la misma instantánea. La siguiente ejecución con la recopilación desactivada, o `Clear()`, la borra. Inspecciona `DroppedRecords` cuando se alcanza el límite. Los campos de tiempo permanecen en cero cuando la medición de tiempos está desactivada.

`GetLastJitStats()` informa de las entradas ejecutables reales mediante `NativeLeafExecutions`, `NativeCfgExecutions`, `BridgeExecutions`, `LinearExecutions` y `VmTrampolineExecutions`. Los recuentos de compilación no son recuentos de ejecución. Los recuentos de llamadas escalares/directas y de bucles tipados pueden ser eventos anidados dentro de una invocación de función; no los sumes a los recuentos de entrada de función. Tampoco deben sumarse los tiempos de diagnóstico inclusivos entre funciones.

## Propiedad de recarga preparada

<a id="prepared-reload-ownership"></a>

`PrepareReloadApplication` mantiene suspendidas las raíces de la generación anterior mientras inicializa el candidato. `FPreparedReloadView` proporciona al validador del hilo propietario acceso al módulo candidato y a sus globales. Los prototipos temporales evalúan los valores por defecto heredados a través de la transacción candidata, con los callbacks de depurador suprimidos y la retención de raíces nativas desactivada. Libera los valores temporales frente a las raíces vivas antes de consolidar la recarga. La reversión reanuda las raíces antiguas supervivientes. La confirmación invalida las raíces de la generación anterior y consolida las raíces migrables. Mantén activa la guarda de reentrada durante todo el validador y sus visitantes.

Valida la selección de retiro antes de drenar las raíces antiguas en el punto seguro de reemplazo. Mantén fijados los identificadores seleccionados hasta la consolidación y exclúyelos como raíces de migración mientras preservas los valores alcanzables a través de propietarios supervivientes. Al confirmar, los valores retirados entran en el registro de limpieza de la generación anterior. La prueba `RetireMigratableRoots` cubre el rechazo temprano, la restauración tras una inicialización fallida, la invalidación confirmada y un alias retenido de forma independiente.

`VeroScriptPreparedInspectionTests` en la suite Application ejercita la validación, valores prestados, lecturas anidadas, reversión y confirmación en la VM. La variante `.Jit` también cubre Mixed y JIT cuando el objetivo de backend AsmJit está presente.

<!-- docs-navigation -->

---

[Documentación de desarrollo](index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/es-ES/index.md)

Idioma: [en-US](../en-US/session.md) · [de-DE](../de-DE/session.md) · [es-ES](session.md) · [fr-FR](../fr-FR/session.md) · [it-IT](../it-IT/session.md) · [ja-JP](../ja-JP/session.md) · [ko-KR](../ko-KR/session.md) · [pt-BR](../pt-BR/session.md) · [ru-RU](../ru-RU/session.md) · [zh-CN](../zh-CN/session.md) · [zh-TW](../zh-TW/session.md)
