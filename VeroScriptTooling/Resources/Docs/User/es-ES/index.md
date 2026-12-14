# Módulo Tooling

`VeroScriptTooling` es la capa pública de análisis alrededor del núcleo del lenguaje VeroScript. Resulta útil para integraciones de editores, servidores de lenguaje, comprobación estática y depuradores. No reemplaza la API de incrustación en tiempo de ejecución.

## Superficie de consulta

La superficie pública en C++ está organizada en torno a estas operaciones:

| Superficie | Propósito |
| --- | --- |
| Analizador | Analiza sintáctica y semánticamente código fuente o archivos y devuelve diagnósticos estructurados. |
| Formateador | Produce un reemplazo completo de código fuente formateado. El formateo es léxico y no expande macros. |
| Autocompletado y ayuda de llamada | Autocompletado contextual, candidatos de sobrecarga agrupados, ayuda de firma, implementaciones generadas de métodos heredados/de interfaz, metadatos del host, elementos integrados flexibles y entradas del preprocesador. |
| Información flotante y navegación | Declaraciones resueltas, comentarios de documentación, definiciones y rangos sensibles a espacios de nombres. |
| Esquema y tokens semánticos | Símbolos de documento y resaltado basado en declaraciones, incluidos símbolos de espacios de nombres, macros, anotaciones y host. |
| Referencias y resaltados | Referencias entre archivos, información de lectura/escritura y resaltados de documento. Se excluyen las ramas inactivas del preprocesador. |
| Renombrado | Validación, rango exacto de preparación y ediciones de texto en el espacio de trabajo. Se admiten espacios de nombres de usuario; los espacios de nombres de la biblioteca estándar son de solo lectura. |
| Espacio de trabajo | Superposiciones de búferes abiertos, análisis multidocumento, resolución de importaciones y búsqueda de símbolos del espacio de trabajo. |
| Transporte LSP | `VeroScriptLspStdio::Run` proporciona JSON-RPC sobre stdio, incluida resolución de autocompletado, navegación de tipos, rangos de selección, enlaces de documento, deltas de tokens semánticos, formateo de rango, acciones de código de formateo, cancelación e invalidación del espacio de trabajo. |
| Transporte DAP | Las superficies de sesión de depuración y adaptador proporcionan depuración en editores mediante DAP. |

Los elementos de autocompletado de métodos generados establecen `FCompletionItem::bOverrideMember`; `bImplementsInterfaceMember` es `true` cuando un método generado satisface un requisito puro de interfaz; las sobrescrituras de métodos virtuales con implementación predeterminada se clasifican como sobrescrituras heredadas. `Documentation` utiliza la configuración regional activa de herramientas. `InsertText` contiene el esqueleto del método generado, y `bInsertTextSnippet` indica sus marcadores de posición de fragmento. Los candidatos de sobrecarga que comparten un nombre aparecen como un único elemento con cada firma en una línea de detalle separada. El LSP envía los candidatos generados como ediciones de texto explícitas y utiliza texto de método sin formato cuando el cliente no admite fragmentos.

Todas las posiciones de código fuente devueltas por la API de consulta en C++ están basadas en uno. Las superposiciones de documentos abiertos tienen prioridad sobre los archivos en disco, de modo que una consulta del espacio de trabajo ve importaciones no guardadas. `FWorkspaceOptions` transporta rutas de importación, raíces de búsqueda de la biblioteca estándar, definiciones, macros predefinidas, importaciones implícitas, acceso a nivel de proyecto y metadatos opcionales de enlaces del host. Tanto `FAnalyzeOptions` como `FWorkspaceOptions` también exponen `IncrementalCacheDirectory` (para habilitar el almacenamiento incremental local en disco `VSIC v3`) y `MaxParallelCompileThreads` (`0` usa la política acotada predeterminada del núcleo, `1` fuerza la compilación en un solo hilo).

`FWorkspaceSymbolsOptions.WorkspaceRoots` suministra raíces para la indexación de símbolos de archivos cerrados y está deliberadamente separado de `ImportPaths`: indexar un proyecto no convierte cada directorio indexado en una ruta de importación implícita. Los límites `MaxWorkspaceFiles` y `MaxWorkspaceFileBytes` protegen los escaneos de espacios de trabajo grandes o no confiables. `ShouldCancel` se comprueba de forma cooperativa durante un escaneo prolongado; un resultado cancelado establece `FWorkspaceSymbolsResult::bCancelled` y no debe publicarse ni almacenarse en caché como un índice nuevo. La recopilación de símbolos del espacio de trabajo elimina identidades de declaración duplicadas, de modo que la misma declaración observada mediante múltiples importaciones se devuelve una sola vez.

`VeroScriptWorkspace::ImplementationDocument` encuentra tipos derivados, sobrescrituras coincidentes de interfaces o miembros virtuales y cuerpos de funciones/métodos definidos por separado o generados por anotaciones. La navegación a declaración sigue apuntando a la declaración. `SourceImplementation` es propietario del nombre de archivo del cuerpo y almacena su posición física; un nombre de archivo vacío significa que no se vinculó ningún cuerpo separado. La búsqueda directa de implementación para funciones libres y métodos no virtuales no escanea el espacio de trabajo.

Los hosts nativos de incrustación pueden suministrar `AnnotationProcessing` en las opciones de espacio de trabajo/consulta, `FLspStdioRunOptions` y `FDapStdioRunOptions`/`FDapLaunchArgs`. Utilice el mismo registro de procesadores congelado que en la compilación. Las fábricas LSP y los lectores de dependencias deben ser seguros para trabajadores concurrentes de protocolo/análisis. El contenido y la existencia de las dependencias registradas se comprueban antes de reutilizar la caché semántica; los resultados de procesadores con `Cacheable=false` se devuelven normalmente pero no se almacenan en caché.

Las declaraciones generadas conservan su identidad virtual para las consultas y se rechaza su renombrado. `GeneratedOrigin` identifica la anotación física generadora; las ubicaciones estándar de definición/implementación y símbolos del espacio de trabajo de LSP utilizan este origen. Los miembros generados siguen disponibles para autocompletado y ayuda de firma, pero se omiten del esquema de un documento físico. La navegación no vuelve a ejecutar un procesador para obtener el origen.

La depuración de programas captura el código generado durante la carga. Las fuentes de pila generadas llevan un `sourceReference`; DAP `source` devuelve el texto capturado inmutable. `TryGetGeneratedSource` proporciona el mismo texto de solo lectura a hosts nativos de depuración. Un host de dominio en línea puede implementar el método opcional de dominio utilizando los documentos generados de su programa preparado, siguiendo las reglas de hilos para consultas en pausa del dominio.

`FormatRangeDocument` formatea una selección a través de líneas físicas completas y devuelve el rango de reemplazo; no reescribe solo un token parcial ni un fragmento de línea. La sobrecarga que acepta `FWorkspaceSymbolsOptions` aplica los mismos límites de espacio de trabajo y sonda de cancelación a la búsqueda de implementación; cuando se cancela, se establece `FNavigationResult::bCancelled` y no deben publicarse definiciones parciales. `FormatDocument` y `FormatRangeDocument` tienen sobrecargas que aceptan un ancho de sangría y una preferencia de espacios o tabulaciones. Un ancho de cero mantiene el valor predeterminado del espacio de trabajo de cuatro espacios; `bInsertSpaces=false` emite una tabulación por nivel. El formateador sin estado acepta la misma opción de estilo. El punto de entrada sin estado `VeroScriptFormat::FormatRangeSource` proporciona el mismo contrato de rango de líneas físicas completas sin un espacio de trabajo abierto.

El formateador utiliza llaves estilo Allman para cuerpos de bloques. `else`, `else if`, `catch`, `finally` y el `while` final de `do…while` comienzan en nuevas líneas alineadas con la llave de cierre precedente. Los inicializadores de expresión conservan su sintaxis; el contenido de literales y las directivas del preprocesador se preservan sin expansión.

El formateo de rango no devuelve ediciones cuando un límite cae dentro de un comentario de bloque, una cadena sin formato o una directiva multilínea del preprocesador. Seleccione la directiva completa o el código ordinario siguiente para continuar formateando; el texto de macros y las continuaciones de línea permanecen sin cambios.

Tooling resuelve los identificadores a partir del programa analizado y del catálogo del host; no infiere tipos semánticos a partir del uso de mayúsculas y minúsculas. El árbol reservado `std` y los espacios de nombres de usuario son símbolos de espacio de nombres de primera clase. Esto mantiene coherentes el autocompletado, la información flotante, la navegación, las referencias, el renombrado, el esquema y los tokens semánticos mientras se edita una expresión cualificada.

Los elementos de autocompletado pueden usar la gramática de fragmentos LSP. Los elementos invocables pueden insertar marcadores de posición de parámetros y los elementos de tipo genérico pueden insertar marcadores de posición de argumentos de tipo. El adaptador LSP envía texto de inserción con formato de fragmento solo cuando el cliente anuncia `textDocument.completion.completionItem.snippetSupport`; de lo contrario, envía texto sin formato. El resultado también incluye prioridades de ordenación estables y un rango de reemplazo para que un editor pueda aplicar el elemento sin duplicar separadores de ámbito o genéricos ya escritos.

Los elementos de segmento de espacio de nombres difieren de los elementos de miembro: en sitios de expresión/sentencia, añaden `::` a `InsertText` cuando ningún separador sigue al rango de reemplazo. Si `::` ya sigue, o el autocompletado apunta a `using namespace`, solo se inserta la hoja.

Para un miembro de un espacio de nombres cualificado, `FCompletionItem::Label` e `InsertText` conservan el nombre de la hoja y cualquier fragmento existente, mientras que `LabelDescription` lleva el espacio de nombres cualificado por separado. En LSP esto es `labelDetails.description` estándar; el texto de fragmento se envía solo a clientes que anuncian `textDocument.completion.completionItem.snippetSupport`, utilizándose texto sin formato en caso contrario. El servidor puede enviar adicionalmente `$valencePresentation` para la etiqueta/declaración renderizada de Valence y rangos semánticos UTF-16; otros clientes LSP pueden ignorar esa extensión. Estos campos de presentación nunca cambian el filtrado, la ordenación ni el texto insertado.

El autocompletado clasifica la calidad de coincidencia textual antes que la prioridad contextual: coincidencia exacta, exacta sin distinción de mayúsculas/minúsculas, prefijo, límite de palabra o camel-case, contenida y luego subsecuencia. `FCompletionItem::MatchQuality` es la clave principal y `SortPriority` desempata, por lo que las integraciones deben preservar el orden de los resultados; `sortText` de LSP transporta el mismo orden completo. El LSP marca el primer elemento como `preselect` solo cuando su nivel exacto/exacto sin distinción de mayúsculas y minúsculas/prefijo es estrictamente mejor que el de cualquier otro elemento devuelto. Las palabras de tipos primitivos y contenedores son tipos integrados: las grafías primitivas permanecen como entradas `keyword` en autocompletado, información flotante y tokens semánticos, mientras que las grafías de contenedores son entradas `type`/alias de tipo. Ambas carecen de definición en código fuente y se rechaza su renombrado. Su texto descriptivo flotante sigue la configuración regional activa de herramientas; los identificadores de tipo y los campos de protocolo permanecen sin cambios.

El adaptador LSP también expone resolución de elementos de autocompletado, navegación de definición de tipo e implementación, rangos de selección de token/línea/documento, enlaces de documento de importación e inclusión, tokens semánticos completos y de delta mínima, formateo de documento completo, de rango expandido a líneas y al escribir, además de las acciones de código `source.formatDocument`, `source.organizeImports` segura para importaciones duplicadas y `refactor.rewrite` de métodos generados. Acepta cancelación y notificaciones de invalidación de carpetas del espacio de trabajo o archivos supervisados; la indexación de símbolos de espacio de trabajo de archivos cerrados se almacena en caché entre esos cambios. `VeroScriptLspStdio::Run` acepta `FLspStdioRunOptions`, incluido `DefaultWorkspaceRoots` para la indexación de archivos cerrados cuando el cliente no proporciona `workspaceFolders` ni `rootUri`; las raíces proporcionadas por el cliente reemplazan ese valor predeterminado.

El analizador y todas las consultas aceptan definiciones del preprocesador y superposiciones de código fuente. Los catálogos de enlaces añaden funciones del host, tipos, miembros, anotaciones, plantillas genéricas y documentación al mismo modelo de consulta. Un catálogo es solo metadatos; el host aún debe registrar el comportamiento correspondiente en tiempo de ejecución.

Para conocer el ciclo de vida a nivel de cable, capacidades, configuración, cancelación y métodos exactos de LSP, consulte [Protocolo de servidor de lenguaje](lsp.md). Para el transporte independiente del depurador, consulte [Depuración](debugging.md).

## Protocolo de adaptador de depuración

El proceso `veroscript-dap` admite DAP sobre entrada/salida estándar o TCP. La forma de CLI es:

```powershell
veroscript --debug hello.vs
veroscript --debug --dap-port=4711 hello.vs
```

`--dap-port` requiere `--debug` y un puerto de 1 a 65535. TCP se enlaza a `127.0.0.1` de forma predeterminada; `--dap-bind=<address>` cambia la dirección de enlace y requiere modo TCP. DAP `launch` o `attach` suministra el programa y los argumentos. La depuración utiliza la VM, por lo que su rendimiento no representa la ejecución mixta ni JIT.

El adaptador implementa puntos de interrupción de línea de código fuente mediante `setBreakpoints`. Los puntos de interrupción de excepción y de función no están implementados. Una solicitud `setExceptionBreakpoints` vacía tiene éxito solo como operación de limpieza para el protocolo de inicio estándar del cliente; los filtros de excepción no vacíos y todas las solicitudes `setFunctionBreakpoints` devuelven una respuesta DAP fallida. Un cliente no debe mostrar esas clases de puntos de interrupción como habilitadas.

Un punto de interrupción de código fuente establecido antes de `launch` o `attach` está pendiente y sin verificar. Después de cargar el código, el adaptador envía el evento estándar `breakpoint` con `reason: "changed"` y el mismo ID de DAP. Verifica solo una línea que pertenezca exactamente a una fuente compilada, permanezca activa tras el preprocesamiento y tenga una ubicación ejecutable; nunca recurre a coincidir por nombre base. Los clientes deben usar la línea física devuelta, que puede avanzar dentro de una función hasta la siguiente línea ejecutable. Consulte [Depuración](debugging.md) para las reglas completas de vinculación.

Para integraciones en proceso, `VeroScriptDapAdapter` sigue el ciclo de vida `Initialize` → `Launch` o `Attach` → `SetBreakpoints` → `ConfigurationDone`. La llamada en proceso `ConfigurationDone` se ejecuta de forma síncrona; los hosts de cable deben llamarla en un trabajador de ejecución para que el hilo de protocolo pueda seguir procesando `pause`, `terminate` y solicitudes en estado detenido. `Attach` carga un programa con el mismo cargador que `Launch`; no se conecta a una VM que ya esté ejecutándose. `Pause` y `Terminate` son controles cooperativos seguros para hilos, e `IsStopped()`/`IsRunning()` exponen el estado de ejecución actual.

`VeroScriptDapStdio::Run` acepta `FDapStdioRunOptions` para valores predeterminados como `DefaultProgram`, `DefaultScriptArgs`, `DefaultStdlibSearchPaths`, `DefaultEnvironment`, `DefaultWorkingDirectory` y `DefaultInput`. Un host de incrustación puede establecer `LiveBindings` para usar sus funciones de host registradas; el catálogo no propio debe permanecer válido durante toda la ejecución DAP. Sin enlaces activos, `bindingCatalogPaths` suministra metadatos/enlaces stub para análisis y lanzamiento.

`VeroScriptDapTcp::Run` acepta `FDapTcpRunOptions`. `MaxSessions=0` sigue aceptando clientes hasta que el host se detiene, `Port=0` selecciona un puerto efímero y lo informa mediante `OnListening`, y `BindAddress` debería ser normalmente `127.0.0.1`. `bAnnounceListen=false` desactiva el mensaje predeterminado de disponibilidad en el flujo de error. El host stdio devuelve `0` para una sesión limpia, `1` para un fallo de protocolo o E/S, y `2` cuando el cliente solicita la terminación del host.

### Sesiones de depuración agnósticas al protocolo

`VeroScriptDebugSession` es la capa reutilizable en C++ debajo del adaptador DAP. Utilícela cuando un host o un adaptador personalizado necesite carga, puntos de interrupción, devoluciones de llamada síncronas de detención, inspección y resultados de ejecución sin implementar el protocolo de cable DAP. `LoadSource` y `LoadFile` aceptan las mismas rutas de importación, definiciones, macros predefinidas, superposiciones de código fuente, catálogo de enlaces opcional, rutas de importación implícita, políticas de importación y raíces de biblioteca estándar utilizadas por la capa de espacio de trabajo.

`BindBreakpoint` es la ruta estricta de punto de interrupción de código fuente para un adaptador. Resuelve una línea física basada en uno contra exactamente una fuente compilada y devuelve `FBreakpointBinding`: un `Id` distinto de cero y la `Line` física real cuando se vincula, o un `Message` localizado cuando no puede vincularse. Una línea dentro de una función puede avanzar hasta la siguiente línea ejecutable; los llamadores deben utilizar la línea devuelta en lugar de asumir la solicitada.

Configure los argumentos por ejecución, el entorno, el directorio de trabajo, la entrada, la profundidad máxima de llamadas, el backend solicitado o la política JIT antes de `Run`. El `FDebugRunResult` devuelto contiene `bSuccess`, `Diagnostics` estructurados, `Output` y `ErrorOutput` separados, y `ExitCode`. El depurador sigue forzando el backend efectivo a `Vm`; el backend solicitado y la política JIT se conservan como configuración, y las estadísticas JIT registran principalmente la invalidación resultante.

`SetStopHandler` se ejecuta de forma síncrona mientras la ejecución está en pausa. El controlador puede usar `GetStackTrace`, `GetLocals`, `GetChildren`, `Evaluate`, `SetLocal` y `SetChild`, y luego seleccionar `Continue`, `StepIn`, `StepOver` o `StepOut` con `SetRunMode`. `RequestPause()` y `RequestCancel()` son controles cooperativos seguros para hilos para un host asíncrono. La configuración ordinaria de la sesión y las llamadas a `Run` deben permanecer en el hilo controlador; mantenga la sesión viva hasta que regrese una operación solicitada.

## Límite de biblioteca pública y localización

Utilice los encabezados públicos de herramientas distribuidos con el SDK. Los archivos exclusivos de implementación no forman parte de la superficie de integración compatible. El módulo de herramientas utiliza los mismos catálogos de localización que la CLI y el tiempo de ejecución. Los códigos de diagnóstico y los argumentos de mensaje permanecen estables en todos los idiomas de visualización; seleccionar un idioma cambia la presentación, no la semántica del script. Consulte [Localización de diagnósticos](../../../../../VeroScript/Resources/Docs/User/es-ES/localization.md).

## Cobertura actual de editor consciente de la sintaxis

El autocompletado, el esquema, la información flotante, la ayuda de firma y los tokens semánticos reconocen grupos de declaraciones del mismo tipo, `do`/`while`, cláusulas `for` clásicas con listas de expresiones y literales `char` de 8 bits con signo. Un inicializador se resuelve antes de introducir su propia declaración; un nombre que oculta otro o una variable local de lambda anidada no se filtra a un inicializador de declaración posterior ni a una expresión de paso de `for`. Una cadena sin formato multilínea recibe un token semántico de cadena por línea física, y el texto que se asemeja a un marcador de comentario dentro de ese literal nunca se clasifica como comentario.

## Observadores de análisis del espacio de trabajo

`VeroScriptWorkspace::AnalyzeAll(OnDocument)` llama a su observador de forma síncrona una vez por documento con una ruta prestada y un resultado de análisis. Copie los datos que deban sobrevivir a la devolución de llamada. El observador no debe abrir, cerrar ni mutar de otro modo documentos en ese espacio de trabajo mientras el análisis está iterando.

## Selección de VM para análisis incrustado y depuración

Los hosts directos de Tooling seleccionan un intérprete de forma explícita. Utilice `VeroScriptDebugSession::SetVmBackendFactory`/`SetVmBackendPath` antes de la ejecución, o suministre `VmBackendFactory`/`VmBackendPath` en `FDebugLoadOptions` o `FDapStdioRunOptions`. Una fábrica y una ruta son mutuamente excluyentes. La selección se congela cuando la ejecución se compromete; limpiar/recargar conserva el dominio y no permite reemplazos. Una selección fallida conserva el backend anterior. Un lanzador de Runtime coincidente suministra su backend de producto; enlazar solo Tooling no lo hace.

Las consultas que ejecutan extensiones de compilación en script utilizan las opciones `ScriptCompileExtensions`, incluidas `VmBackendFactory` o `VmBackendPath`, en las opciones de análisis/espacio de trabajo. Las cargas de depuración heredan su intérprete seleccionado a menos que se suministrara un backend explícito de extensión de compilación. El análisis sintáctico y el análisis ordinario sin ejecutar tales extensiones no necesitan VM. Mantenga vivo el backend seleccionado y sus recursos propietarios durante la operación del host.

<!-- docs-navigation -->

---

[Documentación de usuario](index.md) · [VeroScript](../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
