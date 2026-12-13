# Documentación técnica de VeroScript C++

Este directorio documenta los módulos de C++ como material de desarrollo vinculado al código fuente.
Describe contratos implementados por las cabeceras públicas, los objetivos de CMake,
las pruebas y los artefactos generados. No es una guía de usuario y no debe reformular
nombres de API, opciones de línea de comandos, claves JSON, diagnósticos ni ejemplos de código de forma
traducida.

## Propiedad de módulos

El grupo C++ contiene cinco módulos:

- `VeroScriptCpp` es la superficie de alto nivel de integración y sesión en C++ sobre el
  núcleo del lenguaje.
- `VeroScriptCppAot` emite un programa VeroScript validado en compilación como un paquete
  de código fuente C++. El paquete mantiene una única unidad de traducción para que la instanciación
  de plantillas, el enlazado interno y el orden de inicialización permanezcan explícitos.
- `VeroScriptCppFrontend` analiza el subconjunto de C++17 admitido en el AST estable
  consumido por las herramientas de código fuente.
- `VeroScriptCppBindGen` convierte declaraciones de C++ representables en un
  catálogo de bindings. El catálogo contiene metadatos; no es un thunk de invocación
  nativo.
- `VeroScriptCppTranspiler` desciende el subconjunto de C++17 admitido que preserva la semántica
  a código fuente VeroScript y valida la salida generada con el compilador real.

El núcleo independiente del lenguaje es `VeroScript/`. Los módulos de C++ pueden depender del
núcleo, pero el núcleo no debe depender de las herramientas de C++. El frontend es compartido por
BindGen y Transpiler; esos consumidores aplican políticas semánticas distintas tras el
análisis.

## Límite semántico

Las herramientas de C++ aceptan intencionadamente un subconjunto acotado en lugar de pretender
ser un compilador general de C++. Las construcciones no admitidas de propiedad, enlace, punteros, plantillas,
preprocesador y flujo de control deben producir diagnósticos. Un cambio
que aproxime silenciosamente una de estas construcciones constituye una regresión de ABI o de
corrección del código fuente.

El frontend preserva nombres cualificados, alias, atributos, rangos de declaración,
constructores, destructores, declaraciones `friend`, plantillas de parámetros de tipo
y definiciones fuera de clase en el mismo archivo cuando el AST puede representarlas.
BindGen puede retener metadatos estructurados que Transpiler debe rechazar cuando
VeroScript no tiene una construcción fuente equivalente. Son políticas independientes y
no deben fusionarse por conveniencia.

## Reglas de salida y transacciones

Las herramientas multientrada analizan y combinan el conjunto completo de entradas antes de sustituir cualquier
salida. Los catálogos, referencias de API, mapas de código fuente y manifiestos deben sustituirse
de forma atómica como un único resultado lógico. Los nombres base duplicados reciben desambiguación
determinista derivada de la ruta. Un fallo de análisis, combinación, validación o compilación
final de VeroScript no debe dejar un árbol de salida parcial.

Las referencias de API generadas son artefactos de documentación. Nunca deben
compilarse como fuentes de implementación, y el catálogo de bindings JSON sigue siendo la
entrada legible por máquina para el compilador y las herramientas de IDE.

## Concurrencia y contratos de host

Los hosts de integración y AOT deben mantener vivo el estado de los callbacks durante toda la ejecución y
deben sincronizar el estado al que puedan acceder hilos worker. Las variables globales de script
y los campos estáticos de clase están aislados por worker nativo; `channel<T>` es la
capacidad explícita sincronizada entre workers. Los callbacks nativos, interceptores,
observadores de mutación y símbolos de host AOT alcanzables pueden ejecutarse de forma concurrente.

## Contrato de motor y sesión

`VeroScriptEngine` proporciona puntos de entrada sin estado `CheckSource`, `CheckFile`, `RunSource`
y `RunFile`. Las comprobaciones y ejecuciones de archivos pueden usar una caché de bytecode;
las etiquetas de código fuente, flujos de entrada/salida/error, política de importaciones circulares y
política de acceso a nivel de proyecto son entradas explícitas.

`VeroScriptSession` es la superficie con estado. La configuración, flujos de entrada,
registro nativo/de host, carga, compilación, confirmación, recarga, limpieza
y operaciones que modifican la ejecución se rechazan mientras hay una ejecución en curso.
`LoadFile` establece la ruta de recarga respaldada por archivo; los módulos solo en memoria no pueden
recargarse por ruta. `Reload`, `ReloadCompiledModule` y `ReloadPackage` preparan
y validan un reemplazo antes de confirmarlo. El tipo de paquete y la forma del punto de entrada
deben coincidir, y un paquete de recarga también debe coincidir con el tipo de módulo cargado.

`Run(ERunMode::Eval)` ejecuta la inicialización del módulo sin llamar a `main`.
Las globales entre llamadas persisten únicamente con `SetHotReloadEnabled(true)`;
`Clear()` elimina el estado cargado, las estadísticas JIT de la última invocación y el código
JIT de sesión reutilizable. `SetJitPolicy` se aplica a ejecuciones posteriores. Las invocaciones de sesión elegibles pueden reutilizar código compilado entre VMs nuevas, mientras que
`SetJitCacheLimits` y `GetJitCacheStats` exponen recursos retenidos acotados y
compilación acumulada para la generación/configuración actual. Las llamadas de host, interceptores de instancia,
callbacks de mutación, acceso a campos/globales, construcción de objetos, retención/invocación
de invocables, serialización externa y reflexión son operaciones de sesión independientes
y deben mantener sus reglas documentadas de inactividad y tiempo de vida.

## Salidas públicas de AOT de C++ y herramientas

La API AOT devuelve o bien una única cadena `.cpp` generada o bien un
`FCppAotSourceBundle` que contiene archivos fuente relativos y un manifiesto. BindGen
devuelve un catálogo combinado, referencias de API opcionales y manifiestos de proyecto.
Transpiler devuelve código fuente generado y mapas de código fuente, mientras que el modo proyecto
devuelve adicionalmente un registro de archivo por entrada y un manifiesto. El escritor de salida compartido
es atómico; los archivos de salida no se sustituyen tras un fallo de análisis, combinación,
descenso, validación o colisión de rutas.

El AST del frontend registra rangos de código fuente, atributos de declaración, alias,
plantillas, enlace C, calificadores de almacenamiento/semánticos, cuerpos y definiciones fuera de clase.
`FTypeMapOptions` controla explícitamente punteros de host sin procesar, referencias rvalue,
tipos de host conocidos, tipos de enumeración conocidos, parámetros de tipo conocidos y
alias conocidos.

## Páginas detalladas

- [Arquitectura del grupo C++](architecture.md)
- [Integración y sesión en C++](session.md)
- [Frontend de C++, BindGen y Transpiler](frontend-and-tools.md)
- [Emisor AOT de C++](aot.md)
- [Contrato de compilación y pruebas de C++](build-and-tests.md)

## Gobernanza de ejecución y observabilidad de sesión

`VeroScriptSession` expone `SetExecutionLimits`, `SetExecutionControl`,
`RequestCancel` y `SetCapabilities` además del
`EExecutionBackend` solicitado. Los límites usan cero para campos ilimitados, la cancelación es
cooperativa y las restricciones de capacidades se aplican mediante la ruta VM para que el código JIT
no pueda eludirlas. `SetJitPolicy` y `GetLastJitStats` exponen el
contrato de compilación adaptativa sin convertir las estadísticas en un valor de versión.
La reutilización de invocaciones elegibles sigue la generación y la configuración de ejecución actuales.

La superficie de llamadas de sesión incluye llamadas a funciones libres y de instancia, invocación
de constructores, acceso a campos/globales, retención/invocación de invocables, enumeración de reflexión,
serialización externa y `CallMethodBypassingInterceptor`.
Esa omisión afecta únicamente a la entrada seleccionada; las llamadas anidadas realizadas por el cuerpo siguen
el despacho normal del interceptor. `RequestCancel` puede emitirse mientras una ejecución está
activa, pero el estado de los callbacks del host sigue siendo responsabilidad de sincronización del host.

## Fuente de verdad

Las cabeceras públicas bajo `Public/`, la implementación bajo el árbol `Private*` de cada módulo,
el archivo CMake del módulo y las pruebas específicas son la fuente de verdad.
Este documento debe actualizarse en el mismo cambio que cualquier contrato público,
formato de salida, regla del subconjunto admitido, regla de propiedad o garantía de
concurrencia. Los identificadores, rutas, nombres de objetivos, diagnósticos y valores de versión se
copian exactamente del código fuente y nunca se localizan.

## Reutilización JIT de sesión

La elegibilidad de reutilización de código de sesión, la ejecución gobernada, los límites de retención y la contabilidad se mantienen en [Session de C++](session.md#session-jit-cache).

## Cuotas de bytes retenidos

Un valor cero en `MaxNativeBytes` o `MaxRetainedPayloadBytes` no permite ningún byte retenido de esa categoría; estos límites de bytes difieren de los presupuestos de política ilimitados cuando son cero.

## Cancelación y entrega al host

Consulta [Integración y sesión en C++ — Cancelación y entrega al host](session.md#session-control-and-streams).

Las sesiones que comparten el mismo token `FExecutionControl` comparten su estado de cancelación.
Finaliza los llamadores de cancelación previos antes de `Reset()` y su reutilización, para que una
solicitud antigua no pueda cancelar la siguiente ejecución que reutilice el token.

<!-- docs-navigation -->

---

[Documentación de desarrollo](index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/es-ES/index.md)

Idioma: [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
