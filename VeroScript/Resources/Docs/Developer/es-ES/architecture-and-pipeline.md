# Arquitectura del núcleo y canalización de compilación

[Backends de VM reemplazables](vm-backends.md)

El bytecode utiliza el identificador fijo `VSBC` y un formato versionado de forma independiente. Recompile los artefactos de compilaciones de desarrollo anteriores con herramientas coincidentes.

El núcleo es propietario de la implementación del lenguaje y constituye la raíz de dependencias para los adaptadores nativos. Sus áreas públicas abarcan analizador léxico, analizador sintáctico, AST, preprocesador, compilador, bytecode, VM, generación de código, JIT, carga de módulos, paquetes, depuración, enlaces con el host, reflexión, serialización, concurrencia, mutación y selección de configuración regional.

## Canalización

La implementación resuelve archivos de origen, superposiciones, importaciones y entradas de paquetes; tokeniza y preprocesa conservando las ubicaciones de origen; analiza sintácticamente el AST público; realiza análisis semántico y comprobaciones de tipos, genéricos y visibilidad; emite bytecode y metadatos de depuración; enlaza la información de módulos y paquetes; y finalmente ejecuta a través de la VM o de una política JIT seleccionada.

Cada etapa devuelve diagnósticos estructurados. Un consumidor no debe inferir el éxito a partir de un mensaje de flujo ni de un objeto de bytecode parcialmente rellenado.

`VeroScriptCompile::InspectFile` e `InspectSource` utilizan el mismo cargador y la misma preparación que la compilación. El modo predeterminado `Declarations` se detiene tras el enlace de declaraciones, los procesadores de compilación y la evaluación de constantes requerida. `GetDeclarations()` expone las declaraciones preparadas. `FullCompile` continúa hacia la validación de cuerpos de función y la generación de bytecode utilizando el mismo programa preparado. Ambos modos devuelven diagnósticos, rutas de módulos cargados y mapas de líneas del preprocesador. `bTrackInputSnapshot` registra los archivos físicos leídos y los candidatos de importación. Compare el plan de compilación y las opciones de compilación antes de usar `InputSnapshot->AreInputsCurrent()` para decidir si reutilizar un resultado.

## Grafo de módulos y entradas del cargador

`VeroScriptModuleLoader` resuelve el módulo principal, las importaciones ordinarias, las importaciones implícitas, los módulos de la biblioteca estándar y los grafos de módulos de paquetes/plantillas antes de fusionar el programa. Las rutas de importación y las raíces de biblioteca estándar se normalizan y se eliminan duplicados. Las superposiciones de origen sustituyen las lecturas de disco por ruta normalizada, lo que permite a un editor o a un host web compilar un grafo en memoria sin escribir archivos.

Las definiciones `-D` del preprocesador y las macros predefinidas estructuradas se normalizan antes de afectar a la huella digital del código fuente. Los nombres de tipos del host se suministran antes del análisis sintáctico para que declaraciones como `Counter c = Counter(1);` se clasifiquen con el catálogo de enlaces con el host. Las políticas de importaciones circulares y de acceso de todo el proyecto son ajustes explícitos del cargador, no estado global oculto del compilador.

Cuando se introduce una raíz de biblioteca estándar o un recurso de módulo, el cargador puede fusionar un árbol hermano `localization/`. La fusión de configuraciones regionales se indexa por identificadores canónicos de catálogo y conserva el respaldo `en-US`; por lo tanto, un paquete de recursos debe desplegar conjuntamente sus directorios de biblioteca estándar y localización.

## Límite público/privado

`Public/` contiene encabezados soportados. `Private/` contiene compilador, analizador sintáctico, VM, JIT y estructuras de datos internas. Las pruebas de encabezados públicos garantizan que los encabezados instalados no dependan de archivos privados ausentes. Las herramientas externas y los adaptadores utilizan contratos públicos. Los destinos del árbol de código fuente que necesiten el AST del compilador o componentes internos del tiempo de ejecución deben recibir una ruta de inclusión privada explícitamente en CMake y se tratan como dependencias amigas revisadas, nunca como consumidores del SDK.

## Declaraciones estáticas, genéricos y capturas

Los campos estáticos se registran como variables globales propiedad del módulo y se inicializan durante la inicialización del módulo. Un acceso estático puede utilizar un receptor de tipo o un receptor de objeto evaluado; este último sigue evaluando el receptor por sus efectos secundarios antes de leer la variable global de respaldo. Las instanciaciones de tipos genéricos sustituyen el tipo del campo y registran su almacenamiento estático de forma independiente.

El compilador registra las capturas de lambda y los límites genéricos en el AST y transporta sus ubicaciones de origen a los diagnósticos del bytecode. Las restricciones de tipo estático, la validez de capturas, los límites de argumentos de tipo y las reglas de herencia son semántica del compilador. Un frontend, emisor AOT o consumidor de herramientas debe utilizar la identidad de declaración registrada y no reconstruir estas reglas a partir de nombres mostrados.

## Control de análisis con ámbito y metadatos de dependencias

`FAnalysisControlScope` es propietario de las devoluciones de llamada de cancelación y perfilado para el análisis síncrono en el hilo llamador. Los ámbitos anidados restauran el control anterior; las capturas de las devoluciones de llamada deben permanecer válidas durante todo el ámbito, y cada `FAnalysisStage` debe terminar antes que su ámbito de control. `CheckAnalysisCancellation()` lanza `FAnalysisCancelled` cuando el predicado devuelve `true`. Esto es independiente de los diagnósticos sintácticos y no cancela la ejecución de la VM. Un analizador léxico cancelado puede volver a tokenizar sin retener un flujo parcial.

`FAnalysisStage` informa los milisegundos transcurridos en ese mismo hilo; su nombre debe sobrevivir a la etapa. Las excepciones del observador se ignoran para que no puedan sustituir excepciones de cancelación o del analizador sintáctico durante el desenrollado. Los tiempos de etapas anidadas se solapan y no deben sumarse como trabajo independiente.

`VeroScriptModuleLoader::GetLoadedFileStamps()` expone la hora de modificación y el tamaño capturados antes de las lecturas físicas de código fuente o paquetes. Las entradas en memoria y las superposiciones no tienen marca de disco. La referencia devuelta es válida hasta la siguiente carga o la destrucción del cargador. Los consumidores de caché rechazan `bValid == false` y vuelven a comprobar los metadatos del disco antes de reutilizar un AST, incluidos cambios ocurridos durante el análisis sintáctico. Estas marcas son comprobaciones de metadatos, no hashes de bytes; las versiones de documento, opciones y superposiciones requieren su propia invalidación.

## Longitudes e índices

Las longitudes de colecciones y los índices lineales utilizan `int64`. El almacenamiento nativo permanece como `size_t`; las conversiones comprueban tanto el rango del script como el rango de la plataforma antes de estrechar. Los contenedores de C# conservan los límites del CLR. La marca mágica de diseño del bytecode es `0x43425356` (`VSBC`) para esta semántica. El bytecode en caché anterior con resultados de longitud de 32 bits debe recompilarse desde el código fuente. Recompile los hosts C++ y las salidas AOT generadas frente a los encabezados y la biblioteca estándar actualizados.

## Selección de backend

<a id="core-vm-ownership"></a>

Core es propietario de los programas, valores, marcos lógicos, operaciones del lenguaje, gobernanza y despacho. El intérprete completo de bytecode pertenece a `VeroScriptBytecodeVm` en `Modules/Execution/VeroScriptBytecodeVm`. Su identificador de backend es `vs-bytecode`; el nombre de su paquete es `vs-bytecode-vm`. Pure Core no selecciona implícitamente ni una VM ni un JIT. Runtime ensambla explícitamente la biblioteca dinámica oficial en `Vm/`; los productos estáticos Interop, Web y móvil inyectan explícitamente su VM. JIT: `Modules/Execution/VeroScriptAsmJit`; Core: `Private/JitSupport`.

## Macros públicas

Consulte [Preprocesador — Macros públicas](../../User/es-ES/language-basics/preprocessor.md#exported-macro-contract).

`VSBC` también añade la tabla validada de macros públicas. Las cachés de origen y las bibliotecas `.vslib` la conservan; `.vsapp` escribe una tabla vacía. Recompile los paquetes binarios anteriores así como las cachés de bytecode. El preprocesamiento de módulos se pausa en las rutas de importación emitidas y se reanuda cuando la interfaz de destino está lista; la preparación de módulos utiliza una pila acotada en el montón.

## Procesamiento de anotaciones en tiempo de compilación

Un registro congelado de procesadores nativos se pasa mediante `FCompileOptions.AnnotationProcessing`, Engine/Session de C++, Tooling o `FCodegenOptions`. Un `@Name` sin argumentos equivale a `@Name()`; se conservan indicadores ordenados, argumentos escalares con nombre y grupos anidados. Las anotaciones desconocidas permanecen como metadatos. Una etapa de declaraciones enlaza las definiciones de origen antes de añadir cuerpos de métodos y métodos auxiliares; después se aplican las comprobaciones ordinarias, el despacho virtual y la sustitución genérica. Las definiciones entre archivos requieren que estén cargados tanto el módulo de declaración como el de implementación. Los miembros generados y las plantillas abiertas sobreviven a la exportación de paquetes sin el procesador productor. Tooling expone `GeneratedDocuments` de solo lectura; las herramientas integradoras deben mostrar estos documentos virtuales. Los procesadores nativos los registra el host, no los cargan automáticamente las herramientas independientes. C# y Python adjuntan un identificador de servicio nativo a través de Interop. `VSBC` incluye anotaciones estructuradas y operaciones generadas; recompile cachés y paquetes binarios anteriores. El ejemplo de integración nativa se encuentra en `VeroScript/Resources/Examples/AnnotationProcessing`.

La regresión de CLI cubre dos bibliotecas con especializaciones de atributos compiladas y salida de aplicación depurada.

## Sobrecargas del host

Consulte [Enlaces con el host y catálogos de enlaces — Sobrecargas del host](../../../../../Extensions/Language/Cpp/Resources/Docs/User/es-ES/bindings.md#host-overload-resolution).

## Servicios compartidos de plantillas

`VeroScriptTemplate.h` es propietario del esquema ordenado de parámetros de tipo y valor, constantes tipadas exactas, evaluación pura acotada, codificación de argumentos e instantáneas de declaración e instancia. Las especializaciones propiedad del compilador dejan intactos los AST de entrada. Los valores predeterminados se enlazan en su contexto de declaración. Las claves de instancia incluyen argumentos envolventes y propios; VM, JIT y Core AOT ejecutan el bytecode concreto y los diseños resultantes.

`ModuleMeta::EnumerateTemplateDeclarations` devuelve instantáneas propias de declaraciones abiertas sin ejecutar cuerpos. Las instantáneas de funciones y tipos llevan `TemplateInstance`, separando los argumentos propios de los envolventes. Los argumentos de tipo utilizan nombres de tipo canónicos; los argumentos de valor utilizan codificaciones exactas `@value:` decodificadas por `DecodeTemplateArgument` tras eliminar ese prefijo. Los valores nunca pasan por `double`. Las cadenas y esquemas de instantánea viven con su propietario devuelto; las vistas de devolución de llamada de procesamiento solo son válidas durante la devolución de llamada.

Las vistas de procesamiento nativo exponen `TemplateParameters`; `declaration_info.template_parameters` en script expone los mismos tipos ordenados, valores predeterminados e indicadores envolventes. Las bibliotecas conservan los métodos abiertos incluso sobre propietarios exportados ordinarios, junto con las dependencias privadas requeridas y los registros de reproducción. La carga de aplicaciones cerradas no ejecuta procesadores. Los cambios invalidan las identidades internas de diseño y compilación. Recompile los consumidores de código fuente/AST frente a encabezados y bibliotecas Core coincidentes. Los exportadores de código fuente independientes diagnostican plantillas de método/valor y referencias no soportadas antes de emitir salida; Core AOT utiliza las instancias concretas seleccionadas.

`FTemplateCallTypeQuery` en `VeroScriptTemplateQuery.h` consulta firmas en un programa inmutable preparado utilizando la inferencia, los valores predeterminados y la selección de sobrecargas de Core. No compila cuerpos ni ejecuta procesadores ni llamadas nativas. Los llamadores filtran la visibilidad y el acceso. La grafía de tipo devuelta sirve para búsqueda, no para visualización ni identidad serializada. El programa y los enlaces deben sobrevivir a la consulta; cada consulta pertenece a un hilo de análisis y propaga la cancelación.

## Límites de optimización en tiempo de ejecución

Los planes de llamada entera acotados requieren ejecución sin depuración, recarga en caliente ni gobernanza, y conservan los límites de profundidad de llamada. Los argumentos y capturas por valor deben ser `int`. Las comprobaciones fallidas de campos enteros no confirman escrituras y regresan a la VM ordinaria, conservando los efectos parciales ante errores. Los observadores de mutación desactivan los planes de campos. Los planes no cruzan generaciones de módulo ni de programa; las cachés de módulos prestados se borran en los límites de ejecución. Los hashes de `BigInt` se almacenan en caché atómicamente bajo demanda en cargas útiles inmutables; las copias numéricas siguen creando envoltorios distintos y conservan las rutas de protocolo personalizadas.

Las bases del host de `FScriptObject` utilizan `GetHostBase()`/`SetHostBase()`. Los objetos ordinarios no asignan ningún registro auxiliar de host o construcción por copia, y los registros copiados se desvinculan antes de la mutación. Recompile los consumidores del SDK de C++ y los backends JIT frente a encabezados e identidad de Core coincidentes; la ABI de C no cambia.

La identidad de tipo de objeto utiliza `FScriptObject::GetTypeName()`/`SetTypeName()`. Los nombres comparten almacenamiento inmutable a través de una caché de nombres acotada y permanecen válidos tras liberar la VM o el módulo. Una referencia prestada de nombre expira cuando ese objeto cambia su nombre de tipo; cambiar el nombre invalida su pista de diseño en tiempo de ejecución. Las cachés de firmas invocables conservan esquemas inmutables a través de reentradas y validan el módulo, la generación y la firma activos; las comprobaciones de argumentos, referencias y retorno siguen siendo autoritativas.

## Valores predeterminados de campos y preparación de dependencias estáticas

`RegisterStaticMethodDeclarations` publica firmas invocables antes de los diseños ordinarios de campos. Los `struct`/`class`/`interface` genéricos cerrados registran almacenamiento estático y publican sus descriptores de propietario y declaraciones de métodos antes de que `CompileOwnFieldDefaults` enlace los valores predeterminados por instancia. Conserve el espacio de nombres, contexto de acceso, sustituciones de tipo/valor y metadatos de campo; vuelva a adquirir descriptores por índice tras devoluciones de llamada que puedan hacer crecer las tablas. La búsqueda de tipo propio en el analizador sintáctico utiliza identidades léxicas de declaración mientras conserva argumentos envolventes explícitos, cualificación raíz y enlaces de valor.

`FStaticInitializationDeferral` impide que el código de inicialización de módulo entre en un búfer de campo por instancia. `bStaticFieldInitializationStarted` separa el diseño temprano de la fase de inicialización estática; `PendingGenericStaticFieldInits` mantiene pendientes a los propietarios hasta que se requieran. `FlushPendingGenericStaticFieldInitializers(RequiredType)` elimina solo el propietario solicitado y conserva el orden no relacionado. El código del inicializador se emite una sola vez por variable global de respaldo, en lugar de incrustarse en cada valor predeterminado de instancia o emitirse de nuevo en cada lectura estática en tiempo de ejecución.

`Private/Compiler/VeroScriptStaticInitializationDependencies.cpp` prepara las dependencias a partir del bytecode del inicializador separado y reducido. `PrepareStaticInitializationDependencies` sigue llamadas/constructores seleccionados, valores predeterminados de campos, copias y destrucción local; rastrea la procedencia de invocables, capturas y escrituras por referencia con revisiones de estado. Los cierres almacenados, asignaciones retenidas, campos anulables y contenedores vacíos no deben adquirir dependencias de destrucción o ejecución simplemente por sus tipos declarados. Los destinos de devolución de llamada desconocidos no constituyen un grafo exhaustivo de llamadas en tiempo de ejecución, y los efectos secundarios de devoluciones de llamada nativas no se ejecutan mediante este análisis.

Compile la expresión consumidora en un búfer temporal, prepare sus dependencias y luego añádala con posiciones de depuración y rangos de inicialización global coincidentes. Mantenga la inicialización genérica requerida fuera de ramas de cortocircuito y búferes por campo. El análisis comprueba la cancelación, toma instantáneas de descriptores antes de la preparación recursiva y utiliza guardas de actividad y revisión en lugar de ejecutar código de negocio. Conserve el orden normal de inicialización no relacionada; no asuma resolución arbitraria de dependencias cíclicas.

Revise valores predeterminados de campos que invoquen declaraciones estáticas posteriores, tipos propios anidados, alias, acceso `const`/referencia, constructores seleccionados, escrituras de invocables/referencias, ciclos de vida de copia/destructor y propietarios no relacionados. Valide por separado las rutas Core VM, JIT seleccionado y Core AOT; la exportación independiente de código fuente es un contrato distinto. Los escenarios fuente están en `Private/Tests/VeroScriptStaticMemberTests.cpp`, el conjunto diferencial de backends y el conjunto C++ Core AOT. Su presencia no constituye un resultado de prueba.

## Implementación de conversión decimal

`Shared/Private/VeroScriptFloatParsing.h` comparte `FromCharsDecimal` entre el analizador sintáctico y los servicios de texto escalar. Detecta el soporte flotante de `std::from_chars`; el respaldo convierte directamente al ancho de destino, acota el prefijo significativo con un dígito pegajoso, utiliza una configuración regional numérica C y redondeo al más cercano, y restaura el estado del llamador. Los números subnormales distintos de cero son válidos; una entrada distinta de cero que redondea a cero informa fallo de rango sin asignar la salida. `ParserDetail::ParseFloatLiteral` conserva por separado la excepción de subdesbordamiento de `double` representable para literales `f`. Mantenga separados los casos de punto medio, cero negativo, mantisa larga, configuración regional y preservación en caso de fallo; la presencia de pruebas fuente no equivale a aceptación de plataforma.

El JSON del catálogo de enlaces de Core y el JSON de LSP/DAP de Tooling también utilizan esta conversión. `vs_use_shared_private_headers` suministra rutas de inclusión privadas; el encabezado compartido no es API pública del SDK.

`Shared/Private/VeroScriptJsonString.h` proporciona escape de cadenas JSON para catálogos de enlaces, Interop y herramientas nativas de lenguaje sin dependencia del tiempo de ejecución de Core. La operación de adición escribe el contenido de la cadena sin comillas externas ni validación UTF-8; los llamadores conservan su estilo existente de escape de caracteres de control y suministran entradas sin solapamiento. Esta entrada privada de compilación debe acompañar a las distribuciones de código fuente y participar en la huella digital de implementación de cada consumidor.

<a id="floating-formatting-support"></a>

`Shared/Private/VeroScriptFloatFormatting.h` suministra `ToCharsDecimal` y `ToCharsGeneral` a la serialización de macros de paquetes, i18n de aplicaciones, JSON de Tooling, Json y controles numéricos de GUI. Utilice la sobrecarga flotante de `std::to_chars` cuando esté disponible; la ruta de compatibilidad utiliza una configuración regional numérica C, conserva el ancho original `float`/`double` para la selección de ida y vuelta y restaura `errno` y el estado de redondeo del llamador. Se trata de soporte privado de implementación, no de una API pública del SDK. Inclúyalo en las huellas digitales de compilación de Core/target-AOT, enlaces Json y GUI y en las distribuciones de código fuente; valide el respaldo por separado de `charconv` de la biblioteca estándar.

## CFG de asignación definitiva y `const` de dos niveles

`Private/Compiler/VeroScriptLocalDefiniteAssignment.cpp` ejecuta análisis completo del grafo de flujo de control (CFG) para variables locales mutables diferidas con tipo explícito. El CFG modela aristas de lanzamiento de operadores sobrecargados, controladores `catch` tipados en orden de declaración, rutas anidadas de inicialización `try`/`finally` y cadenas `goto` hacia atrás. La primera asignación completa a una variable local `struct` diferida se reduce como construcción; las asignaciones posteriores utilizan operadores de asignación. Las regresiones residen en `Private/Tests/VeroScriptLocalDefiniteAssignmentTests.cpp`.

`Private/Compiler/VeroScriptCompilerTypeSystem.cpp` separa el `const` de destino frente al `const` de ranura en identificadores simples de clase/interfaz (`const C`, `C const`, `const C const`) de los tipos envoltorio por valor (`shared<T>`, `handle<T>`, `weak<T>`, `optional<T>`), donde el `const` externo bloquea la ranura del envoltorio y el `const` interno califica la carga útil. `readonly<T>` se conserva en `Private/VeroScriptParser.cpp` únicamente para emitir un diagnóstico de migración.

## Reutilización incremental, compilación paralela y caché en disco `VSIC v3`

- **Prueba de tres fases y grafo de dependencias a nivel de miembro (`CORE-03..10`)**: `FCompileReuseSession` rastrea `Types`, `Members` y `Bodies` (`CompileInputProofVersion = 3`) junto con `FSymbolProofIndex` (con claves de memoria `vs-prep-v2`, `vs-pqs-v3` y dominio de prueba de símbolos `proof:v3`), que separa los miembros que afectan al diseño de los métodos no virtuales sin referencias, rastrea sobrecargas entre módulos, argumentos predeterminados y anotaciones de reflexión, y reproduce funciones reubicables en límites de módulo mediante `BytecodeRemap::RemapCode`.
- **Campos finales solo de adición en `FCompileOptions`**: `MaxParallelCompileThreads`, `IncrementalCacheDirectory` e `IncrementalCacheMaxBytes` (predeterminado 64 MiB) se añaden estrictamente al final de `FCompileOptions` con valores predeterminados, preservando la inicialización agregada y la ABI C Interop `0x102`.
- **Compilación paralela controlada (`CORE-09`)**: `FCompileThreadArena` y `ResolveEffectiveCompileThreads` (`0` selecciona el límite automático `<= min(75% cores, 8)`; `1` selecciona el modo monohilo explícito; WebAssembly siempre es monohilo) paralelizan el análisis léxico/sintáctico independiente de varios archivos, el precálculo de pruebas y la optimización de bytecode por función conservando un bytecode y un orden de diagnósticos 100 % deterministas.
- **Caché persistente en disco (`CORE-11`)**: Los fragmentos por módulo `mod_<sha256_24>.vsic` (`Magic="VSIC"`, `FormatVersion=3`, `VEROSCRIPT_CORE_IMPLEMENTATION_ID`, resumen SHA-256 de carga útil, `FRelocatableFunctionRecord` sin punteros con `ProofFormatVersion`, `ProgramSurfaceDigest` y `ParameterScopeDigest`, escrituras atómicas con renombrado temporal y desalojo por `mtime`) invalidan los fragmentos heredados `VSIC v1`/`v2` y recurren silenciosamente a la compilación en memoria en caso de discrepancia de contrato/versión, corrupción, procesadores con `Cacheable=false`, advertencias o directorios sin permisos de escritura. No altera el bytecode congelado `VSBC`, `.vsapp`/`.vslib` ni la ABI C Interop `0x102`.
- **Cuerpos diferidos en modo `Declarations` (`CORE-12`)**: `EDeclarationInspectionMode::Declarations` omite la emisión de cuerpos de funciones no esenciales sin reducir los diagnósticos estáticos o de asignación definitiva de `FullCompile`.

## Límites de ruta rápida de AsmJit (`JIT-01`)

Se aplica únicamente en destinos compilados con `Modules/Execution/VeroScriptAsmJit`. Amplía las rutas rápidas de despacho polimórfico dinámico con argumentos escalares (`int`/`uint`/`int64`/`uint64`/`float`/`double`), introduce `FDirectI32TransformMethodCache` indexado por tipo en tiempo de ejecución y elimina comprobaciones redundantes de límites/tipo y reducciones módulo en accesos indirectos repetidos a arreglos con el mismo índice, preservando íntegramente la semántica de asignación, excepciones, gobernanza y recarga en caliente.

<!-- docs-navigation -->

---

[Documentación para desarrolladores](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/es-ES/index.md)

Idioma: [en-US](../en-US/architecture-and-pipeline.md) · [de-DE](../de-DE/architecture-and-pipeline.md) · [es-ES](architecture-and-pipeline.md) · [fr-FR](../fr-FR/architecture-and-pipeline.md) · [it-IT](../it-IT/architecture-and-pipeline.md) · [ja-JP](../ja-JP/architecture-and-pipeline.md) · [ko-KR](../ko-KR/architecture-and-pipeline.md) · [pt-BR](../pt-BR/architecture-and-pipeline.md) · [ru-RU](../ru-RU/architecture-and-pipeline.md) · [zh-CN](../zh-CN/architecture-and-pipeline.md) · [zh-TW](../zh-TW/architecture-and-pipeline.md)
