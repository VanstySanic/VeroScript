# Tiempo de ejecución de C# y adaptador de Interop

## Estadística de bucles tipados

`NativeTypedLoopExecutions` cuenta las invocaciones de kernels nativos de bucles tipados, incluida cualquier invocación que termine tras notificar un fallo en tiempo de ejecución visible en el código fuente. Es un contador de observabilidad de ejecución, no un contador de éxitos.

`VeroScriptCSharp` es un contenedor administrado sobre `VeroScriptInterop`. El contenedor gestiona las conversiones ergonómicas, las concesiones, las raíces de callbacks y las excepciones administradas; la ABI C controla el diseño nativo, los valores de estado y las reglas de ciclo de vida.

## Puerta de compatibilidad

`VeroScriptRuntime` expone la versión de ABI, la versión semántica del tiempo de ejecución, la plataforma del host, los bits de capacidades, el idioma actual, el JSON de idiomas disponibles y las operaciones de carga/fusión de catálogos. `EnsureCompatible()` es la puerta de entrada administrada. La versión de ABI y la versión semántica del producto son valores distintos y nunca deben combinarse en una cadena de versión mostrada.

`EnsureCompatible()` compara el valor completo de la ABI con `SupportedAbiVersion`, actualmente `0x00000102` (0.1.2). Cualquier discrepancia lanza `NotSupportedException`; una coincidencia de versión principal o una ABI numéricamente más reciente no bastan. Mantén alineados `NativeMethods.AbiVersion`, el encabezado nativo, el contrato de API pública y la documentación del paquete cuando cambie la ABI.

`LoadCatalogDirectory` reemplaza el árbol de catálogos del tiempo de ejecución tras validar su línea base `en-US`. `MergeCatalogDirectory` agrega un árbol validado a los catálogos actuales y puede permitir explícitamente sobrescribir los ID existentes. Un host administrado debe elegir deliberadamente entre reemplazo y ampliación; no debe emular la fusión de catálogos copiando archivos JSON en un directorio de salida ni codificando de forma fija una lista de culturas.

## Sesión e identificadores

`VeroScriptSession` posee el identificador de sesión nativo y las raíces administradas registradas. Las operaciones de sesión deben cumplir las reglas subyacentes de estado inactivo/en ejecución y de hilo creador. `VeroScriptValue` puede poseer un valor nativo o exponer una vista prestada dentro de un `BorrowScope`; los valores prestados no pueden escapar del ámbito. `VeroScriptPackage` posee un identificador de paquete, expone metadatos del paquete y bytes firmados canónicos, y realiza el seguimiento de si el módulo compilado sigue disponible para cargarse.

`VeroScriptCallable` registra un hilo propietario cuando se solicita. La liberación mientras una invocación está activa se difiere hasta que la llamada nativa suelte el identificador. Esto protege únicamente el ciclo de vida; no hace legal la invocación entre hilos.

## Marshaling

El adaptador realiza explícitamente el marshaling de enteros de ancho fijo, valores de punto flotante, booleanos, cadenas UTF-8, cadenas anchas, enumeraciones, objetos del host, búferes, arreglos, mapas, conjuntos, colas, pilas, colas dobles y canales. Los auxiliares UTF-8/UTF-16 y las concesiones de búferes nativos deben preservar la propiedad y copiar cualquier vista prestada antes de liberar a su propietario.

Las excepciones administradas se capturan en las fronteras de callbacks nativos y se convierten al canal de errores de la ABI. No deben cruzar sin control un marco de callback de C.

## Dominios de ejecución de la VM

Consulta [Sesiones y tiempo de ejecución de C# — Selección independiente de la VM](../../User/es-ES/session.md#vm-execution-domain).

## Configuración, cancelación y JIT

`VeroScriptConfiguration` se aplica antes de cargar o ejecutar una sesión. Sus campos de ejecución son `MaxCallDepth`, `MaxInstructions`, `TimeoutMilliseconds`, `EnableExecutionControl`, `CapabilityPolicyEnabled`, `AllowedScriptCapabilities` y `ExecutionBackend`, además de las superposiciones de código fuente y la política de importación. Los valores cero en instrucciones y tiempo de espera dejan ese límite sin restricción. Cuando la política de capacidades está habilitada, los indicadores permitidos rigen los efectos secundarios de la biblioteca estándar sobre archivos, entorno, consola y tareas; la VM debe hacer cumplir cualquier restricción antes de que una entrada JIT pueda eludirla.

`RequestCancellation` marca el objeto nativo de control de ejecución y puede llamarse de forma segura desde un hilo no propietario. Es cooperativa y no detiene un callback que ya se esté ejecutando en código nativo o administrado. `SetJitPolicy` aplica los ajustes de compilación adaptativa e invalida el estado compilado reutilizable. `GetLastJitStats` devuelve la variación de la ejecución más reciente. Las invocaciones ordinarias elegibles de `CallFunction` reutilizan código compilado entre instancias nuevas de la VM de forma predeterminada; las variables globales y los objetos de script no persisten entre llamadas. Establece `VeroScriptJitPolicy.ReuseSessionCode` en `false` para desactivarlo. La reutilización requiere un backend efectivo distinto de VM y un catálogo nativo de enlaces con revisión. Los cambios en enlaces, observadores o generación del programa invalidan el código retenido. La ejecución controlada puede reutilizar un contexto con requisitos de gobierno coincidentes. Los presupuestos en cero de intentos de compilación o entradas en caché significan recuentos ilimitados; los techos de bytes de código nativo retenido y carga útil completa siguen aplicándose.

La ejecución `Mixed` controlada recurre a la VM de forma predeterminada. Habilita `VeroScriptJitPolicy.EnableControlledMixed` únicamente después de medir la carga de trabajo de destino. La selección explícita de `Jit` es independiente de este interruptor. Las entradas no admitidas o preferentes de VM mantienen el respaldo controlado en la VM. La capacidad `ControlledExecution` del backend informa del soporte, mientras que `ControlledNativeExecutions` y `AotExecutions` informan de las invocaciones reales de entradas nativas controladas y AOT.

`SetJitCacheLimits` y `GetJitCacheLimits` controlan los techos de código nativo y de carga útil retenida completa. Los valores predeterminados son 8 MiB y 32 MiB; cero no permite ninguna retención de ese recurso. `GetJitCacheStats` devuelve los intentos acumulados de compilación, los bytes retenidos estabilizados y el indicador de límite de recursos alcanzado para el contexto de caché actual. No es un contador en vivo ni de pico de memoria del proceso. Estos métodos opcionales requieren `VeroScriptCapabilities.SessionJitCache` y lanzan `NotSupportedException` cuando un tiempo de ejecución compatible desplegado por separado carece de ello. La inicialización retenida utiliza la VM. Las llamadas elegibles de la misma generación pueden reutilizar código compilado. `GetReloadStatus()` lee la instantánea nativa de operación y generación en el hilo creador cuando `VeroScriptCapabilities.ReloadStatus` está disponible.

## Operaciones de sesión

La sesión administrada admite `LoadSource`, `LoadFile`, `LoadPackage`, `Reload`, `ReloadPackage`, `BuildPackageFile`, `Run`, diagnósticos, entrada, comprobaciones de existencia de funciones y métodos, `CallFunction`, `CallMethod`, `CallMethodBypassingInterceptor`, `Construct`, acceso a campos/globales y `ApplyClassDefaults`. La forma de omisión salta únicamente el interceptor de entrada; las llamadas anidadas realizadas por el cuerpo invocado siguen siendo interceptables.

La integración del host incluye el registro de funciones, anotaciones, tipos/miembros del host, protocolos, alias de tipo, tipos genéricos del host, interceptores de instancia, controladores de mutación y serializadores externos. El JSON de reflexión y de enlaces son salidas de inspección. `VeroScriptValue` también expone operaciones de secuencia/mapa/conjunto/canal, y `VeroScriptCallable` retiene e invoca una función bajo su política configurada de hilo propietario y ciclo de vida débil de `this`.

## Diagnósticos y ciclo de vida administrado

`GetDiagnostics`, `GetDiagnosticArguments` y `FormatDiagnostic` conservan el identificador de mensaje estructurado, la etiqueta de archivo, las coordenadas de origen y los argumentos de sustitución. `VeroScriptRunResult` informa del éxito de la ejecución, el estado de salida, el código de salida y el recuento de diagnósticos; los llamadores no deben sustituir el resultado por un mensaje impreso. Los valores prestados expiran con su `BorrowScope`, las excepciones de callbacks se capturan y se vuelven a lanzar tras la enumeración nativa, y los búferes nativos se copian antes de liberar su concesión.

## Mapeo de estadísticas JIT

La instantánea administrada `VeroScriptJitStats` preserva la separación entre rutas rápidas escalares, tipos de entrada de trampolín y llamadas nativas anidadas directas. `DirectNativeCalls` no es un recuento de compilación y no debe combinarse con `ScalarNativeFastPathCalls`. Estos valores describen la instantánea de la última ejecución; no cambian el backend solicitado ni establecen un nuevo contrato de ABI/versión. Las entradas no admitidas o protegidas siguen recurriendo a la VM. `CostModelVmFallbacks` es el subconjunto de `Fallbacks` seleccionado porque se prevé que una ruta compilada válida cueste más que la VM. `NativeTypedLoopExecutions` cuenta invocaciones de kernels, incluidas las que terminan tras un fallo en tiempo de ejecución visible en el código fuente; no es un recuento de éxitos. Comprueba `VeroScriptJitBackendCapabilities.NativeCode` y `VeroScriptJitBackendCapabilities.NativeTypedLoops`, respectivamente; ninguna de las dos capacidades puede inferirse a partir de `HostPlatform`. `VeroScriptJitCacheStats` tiene un ciclo de vida distinto: describe el contexto reutilizable acumulativo y estabilizado, y se restablece cuando la política, los límites, el backend, el módulo o el estado relevante de observabilidad del host invalidan ese contexto.

Consulta [Sesiones y tiempo de ejecución de C# — Selección explícita de JIT](../../User/es-ES/session.md#jit-backend-capabilities).

Consulta [Sesiones y tiempo de ejecución de C# — Selección explícita de JIT](../../User/es-ES/session.md#diagnostic-translation).

## Liberación de invocables retenidos

Consulta [Sesiones y tiempo de ejecución de C# — Liberación de invocables retenidos](../../User/es-ES/session.md#callable-disposal).

Marca las llamadas nativas que pueden ejecutar callbacks administrados con `NativeLifetime(..., mayInvokeCallbacks: true)`, incluidas las llamadas que liberan valores y desencadenan limpieza en scripts. Tras un cierre correcto, difiere la liberación de las raíces de callbacks hasta que regrese la llamada más externa de ese tipo en ese hilo. Consulta [Liberación de la sesión](../../User/es-ES/session.md#session-disposal).

<a id="managed-marshalling-maintenance"></a>

Las llamadas nativas mantienen vivos a los propietarios administrados de valores y paquetes hasta que concluyen la ejecución y la copia de vistas nativas. Las operaciones bloqueantes de canal y los visitantes de mapas/conjuntos retienen a su receptor, y las listas de argumentos o elementos retienen cada contenedor de valor producido por su indexador hasta que finaliza el uso nativo. Esto evita la finalización prematura por el recolector de basura; siguen aplicándose las reglas explícitas de liberación y de ámbito de callback. Las comprobaciones de regresión fuerzan la recolección de basura durante recepciones nativas, visitantes y marshaling de listas bajo demanda, usando ejecución optimizada en .NET 8/9 y consumidores de paquetes NativeAOT.

El marshaling nativo de argumentos y elementos retiene una instantánea de los contenedores de valores exactos que proporcionaron los identificadores. Si un indexador de lista o un callback administrado reemplaza una ranura del arreglo de entrada, el contenedor original permanece vivo hasta que termina el uso nativo y la escritura de vuelta `ref`/`out` actualiza ese contenedor original. Las pruebas de regresión fuerzan la recolección de basura tras el reemplazo durante la construcción de mapas, llamadas directas a funciones e invocación de invocables retenidos.

[Android e iOS / MAUI](../../User/es-ES/mobile.md): `VeroScriptCSharp`, `__Internal`, `AndroidNativeLibrary`, `NativeReference`, `ForceLoad`, `ReferenceNativeSymbol`, `VeroScriptMobileResources`, `MobileContracts.csproj`, `test_mobile_sdk.py`.

El empaquetado con soporte móvil utiliza este mismo proyecto y la misma identidad de paquete: `VeroScriptIncludeMobile=true` incluye los destinos de escritorio .NET 8/9 y ambos destinos móviles .NET 10 para Android/iOS con el SDK nativo verificado.

<!-- docs-navigation -->

---

[Documentación para desarrolladores](index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/es-ES/index.md)

Idioma: [en-US](../en-US/runtime-and-interop.md) · [de-DE](../de-DE/runtime-and-interop.md) · [es-ES](runtime-and-interop.md) · [fr-FR](../fr-FR/runtime-and-interop.md) · [it-IT](../it-IT/runtime-and-interop.md) · [ja-JP](../ja-JP/runtime-and-interop.md) · [ko-KR](../ko-KR/runtime-and-interop.md) · [pt-BR](../pt-BR/runtime-and-interop.md) · [ru-RU](../ru-RU/runtime-and-interop.md) · [zh-CN](../zh-CN/runtime-and-interop.md) · [zh-TW](../zh-TW/runtime-and-interop.md)
