# Documentación técnica de VeroScript C#

Este directorio contiene la documentación para desarrolladores compartida por el grupo del lenguaje C#. Está vinculada al código fuente de C#, al encabezado de Interop, a los objetivos de CMake y a las pruebas administradas. No es un tutorial para usuarios finales ni un duplicado de la documentación XML de la API pública.

## Propiedad de los módulos

El grupo incluye los siguientes módulos:

- `VeroScriptCSharp` es la superficie de tiempo de ejecución para .NET 8/9 compatible con NativeAOT. Expone sesiones, valores, paquetes, callbacks, enlaces del host, contenedores, reflexión y serialización externa sobre `VeroScriptInterop`. También incluye perfiles de importación opcionales para Android/iOS, integración con MAUI y comprobaciones móviles.
- `VeroScriptCSharpAot` proporciona la superficie del emisor orientada a código fuente C# y NativeAOT, y depende directamente del núcleo del lenguaje.
- `VeroScriptCSharpBindGen` lee las declaraciones de C# admitidas y emite metadatos de Binding Catalog junto con código generado orientado al registro.
- `VeroScriptCSharpFrontend` proporciona el modelo semántico compartido de declaraciones para las herramientas de C# en tiempo de compilación.
- `VeroScriptCSharpTranspiler` convierte la semántica de C# admitida en VeroScript.

El adaptador administrado debe usar la ABI C estable. No debe incluir encabezados privados de C++ ni reproducir el comportamiento del compilador o del tiempo de ejecución en código administrado.

## Reglas de ABI y ciclo de vida

Los identificadores de Interop son objetos opacos con propiedad explícita. Cada concesión, búfer, paquete, invocable, registro de callback y operación de sesión debe seguir las reglas de ciclo de vida declaradas en `VeroScriptInterop.h` y reflejadas por los contenedores administrados. No expongas un puntero, una cadena prestada ni un contexto de callback más allá de su ciclo de vida documentado. Las operaciones de liberación (`Dispose`) deben ser deterministas y seguras en el hilo exigido por el contrato subyacente.

La capa de C# es responsable de realizar el marshaling de valores UTF-8/UTF-16, búferes nativos, códigos de estado, diagnósticos y excepciones de callbacks sin alterar su significado. Un contenedor puede mejorar la ergonomía en código administrado, pero no debe traducir un error de la ABI en éxito ni descartar silenciosamente una operación fallida.

## Límite entre el frontend y el generador

El frontend analiza declaraciones sin ejecutar código de usuario. BindGen consume el modelo del frontend y emite metadatos; no crea thunks de invocación nativos. Las firmas, los patrones de propiedad, los argumentos predeterminados y las formas de herencia no admitidos deben fallar con diagnósticos de código fuente antes de reemplazar la salida generada.

La superficie AOT es una ruta de reducción independiente. Su contrato de lenguaje aceptado y de salida debe documentarse a partir de su emisor y sus pruebas, no inferirse del contenedor de tiempo de ejecución.

## Reglas de compatibilidad

La superficie pública de C# se rige por el contrato de API verificado y las pruebas de verificación de paquetes. Los cambios en tipos públicos, diseños de marshaling, valores de enumeración, convenciones de llamada de callbacks, metadatos de paquetes o marcos de destino requieren la correspondiente revisión de compatibilidad. Los valores de versión, identificadores de ABI, claves JSON, opciones de CLI e identificadores de C# son tokens técnicos y nunca se traducen.

## Detalles del tiempo de ejecución administrado

`VeroScriptRuntime` es la puerta de compatibilidad a nivel de proceso. Expone la versión de ABI notificada, la versión semántica del tiempo de ejecución, la plataforma del host, los bits de capacidades, el idioma actual, el JSON de idiomas disponibles y las operaciones de carga/fusión de catálogos. `EnsureCompatible()` debe ejecutarse antes de usar una sesión; la versión del paquete y la versión de la ABI son contratos distintos y no deben compararse como un único valor.

`VeroScriptSession` posee el identificador de sesión nativo y las raíces administradas de callbacks y objetos del host asociadas a él. Los valores pueden ser identificadores propietarios o vistas prestadas. Los valores prestados solo son válidos dentro de su ámbito de préstamo y no deben almacenarse, liberarse ni pasarse a una operación una vez finalizado el ámbito. La enumeración de contenedores captura las excepciones de callbacks y las notifica después de que la enumeración nativa haya regresado; ninguna excepción administrada debe cruzar sin control la frontera del callback no administrado.

`VeroScriptCallable` registra su hilo creador cuando se usa el modo de hilo propietario. La liberación durante una invocación activa se difiere hasta que la invocación suelte el identificador nativo. Esta es una garantía de ciclo de vida, no un permiso para invocar desde otro hilo un invocable restringido al hilo creador. `VeroScriptPackage` posee un identificador de paquete nativo, expone metadatos y bytes firmados canónicos, y realiza el seguimiento de si su módulo compilado sigue disponible para cargarse en una sesión.

## Detalles de enlaces y código generado

Los enlaces administrados del host conservan la documentación de declaraciones, anotaciones, parámetros de tipo, metadatos de parámetros, tipos subyacentes de enumeraciones, indicadores de métodos const/mutables, operadores, protocolos de clonación/igualdad/hash, fábricas de subclases y callbacks de tipos genéricos del host. El modelo de registro generado consiste en metadatos más callbacks; no convierte por sí solo un catálogo en una tabla nativa de punteros a función.

## Páginas detalladas

- [Tiempo de ejecución de C# e Interop](runtime-and-interop.md)
- [Enlaces, paquetes y compatibilidad de C#](bindings-and-packages.md)
- [Cadena de herramientas y contrato de paquetes de C#](toolchain-and-packaging.md)

## Contrato de ejecución administrada

`VeroScriptConfiguration` contiene superposiciones de código fuente, ajustes de importación y caché, profundidad de llamada, `MaxInstructions`, `TimeoutMilliseconds`, habilitación del control de ejecución, política de capacidades, capacidades de script permitidas y `VeroScriptExecutionBackend`. Los límites de instrucciones y de tiempo de espera en cero significan ejecución ilimitada. `RequestCancellation` es el punto de entrada de cancelación cooperativa y es la única operación de sesión diseñada para llamarse desde un hilo no propietario; la sesión nativa debe permanecer viva hasta que regrese.

`VeroScriptJitPolicy` y `GetLastJitStats` exponen la política de compilación adaptativa y la instantánea de la ejecución más reciente. Las llamadas a funciones ordinarias elegibles reutilizan código compilado entre estados de VM nuevos de forma predeterminada. `SetJitCacheLimits` y `GetJitCacheStats` exponen recursos retenidos acotados y estadísticas acumulativas de contexto cuando se anuncia `SessionJitCache`. Las entradas no admitidas por el JIT recurren a la VM. Un depurador conectado fuerza la ejecución en la VM. La inicialización retenida también usa la VM, mientras que las llamadas elegibles pueden reutilizar código dentro de la misma generación.

La superficie administrada también expone canales a través de `VeroScriptValue`, invocables retenidos, interceptación de llamadas de instancia, callbacks de mutación, fábricas de tipos genéricos del host, serializadores externos, enumeración de referencias, JSON de reflexión y JSON de enlaces. Estos contenedores preservan las reglas de ámbito de callback y propiedad de Interop; no hacen que los valores prestados ni los invocables exclusivos del hilo creador sean seguros para retenerse o invocarse en hilos arbitrarios.

## Fuente de verdad

Usa los archivos en `VeroScriptCSharp/`, los proyectos del frontend y BindGen, el encabezado público de Interop, la configuración de CMake y las pruebas administradas como fuente de verdad. Actualiza esta documentación en el mismo cambio que cualquier modificación de ABI, propiedad, concurrencia, código generado o contrato de paquete.

El empaquetado con soporte móvil utiliza este mismo proyecto y la misma identidad de paquete: `VeroScriptIncludeMobile=true` incluye los destinos de escritorio .NET 8/9 y ambos destinos móviles .NET 10 para Android/iOS con el SDK nativo verificado.

[CSharp en Android e iOS](mobile.md)

<!-- docs-navigation -->

---

[Documentación para desarrolladores](index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/es-ES/index.md)

Idioma: [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
