# Arquitectura y protocolos de herramientas

`VeroScriptTooling` es la capa de servicio de lenguaje compartida por la línea de comandos, LSP, DAP y otros hosts. Consume los contratos públicos del núcleo del lenguaje y mantiene las consultas semánticas separadas del transporte de protocolo.

LSP y DAP comparten el valor JSON privado, el analizador sintáctico y el serializador en `Private/Internal/VeroScriptToolingJson.h` y `.cpp`. El escape de cadenas utiliza `Shared/Private/VeroScriptJsonString.h`. El entramado, la correlación de solicitudes, la planificación, la cancelación y los campos específicos de protocolo permanecen en sus adaptadores. Preserve el orden determinista de objetos, la conversión numérica, el límite de profundidad existente y el texto de error al modificar la implementación compartida.

## Flujo de datos por capas

La dirección de dependencia prevista es:

1. El núcleo del lenguaje es propietario del análisis sintáctico, el análisis semántico, la carga de módulos, los metadatos de tiempo de ejecución, los diagnósticos y la semántica del depurador.
2. `VeroScriptWorkspace` suministra el contexto del proyecto, superposiciones de documentos, resolución de código fuente e importaciones, contexto del preprocesador, catálogos de enlaces y estado entre archivos.
3. Los servicios públicos de características consultan un código fuente o un estado de espacio de trabajo y devuelven tipos estables de resultados de herramientas.
4. Los adaptadores LSP y DAP serializan esos resultados y se encargan de los aspectos de transporte.

Los servicios de características no leen el estado del editor ni escriben archivos fuente. Los adaptadores no reconstruyen resultados semánticos a partir de texto de protocolo cuando un servicio público ya proporciona el resultado.

## Familias de características públicas

`VeroScriptAnalyzer` proporciona diagnósticos sensibles al espacio de trabajo. Los diagnósticos conservan identificadores estables, gravedad, rangos de código fuente y argumentos de sustitución. Un análisis puede informar problemas en archivos importados; el adaptador LSP los agrupa por etiqueta de archivo y publica cada URI por separado, incluida una lista vacía cuando deben borrarse diagnósticos antiguos.

`VeroScriptOutline`, `VeroScriptNavigation`, `VeroScriptHover`, `VeroScriptCallHelp`, `VeroScriptComplete`, `VeroScriptFindReferences`, `VeroScriptDocumentHighlight`, `VeroScriptRename`, `VeroScriptFormat` y `VeroScriptWorkspaceSymbols` exponen estructura tolerante al análisis sintáctico, búsqueda semántica, autocompletado, llamadas, referencias, ediciones, formateo y búsquedas en el espacio de trabajo.

La capa de características trata los segmentos de espacio de nombres confirmados como espacios de nombres, incluidos los espacios de nombres de usuario anidados y el árbol estándar `std::`. Los catálogos de enlaces del host y los elementos integrados flexibles pueden participar en la búsqueda, el autocompletado, la información flotante y los símbolos del espacio de trabajo. Los símbolos exclusivos del host utilizan la ubicación virtual designada de enlaces de host cuando un resultado de protocolo requiere un URI.

El autocompletado agrupa las sobrecargas invocables con el mismo nombre visible en un solo elemento y lista cada firma orientada al código fuente en una línea de detalle separada. En un contexto de llamada, el elemento agrupado utiliza una parada de argumento vacía en lugar de adivinar parámetros de una sobrecarga. Una entrada invocable no sobrecargada o genérica puede incluir texto de inserción de fragmento cuando el cliente anuncia `textDocument.completion.completionItem.snippetSupport`; de lo contrario, el adaptador LSP envía inserciones en texto sin formato. En un contexto de llamada, el autocompletado invocable omite su fragmento cuando ya sigue un `(` de apertura al destino del autocompletado, incluso a través de espacios en blanco o comentarios, para evitar duplicar la sintaxis de llamada. El renombrado valida el destino antes de producir ediciones y vuelve a resolver cada referencia antes de cambiarla. Los espacios de nombres de la biblioteca estándar no se pueden renombrar. La recopilación de referencias deduplica las posiciones de tokens con un conjunto local a la solicitud y resuelve cada grafía de ruta existente una vez por escaneo. Las pasadas de referencias y renombrado utilizan `Internal/VeroScriptSourceQuerySession` para retener el programa analizado exacto del archivo actual para sus consultas puntuales. Este estado es local a la solicitud, comprueba dependencias en disco y no reutiliza programas recuperados ni dirigidos por procesadores. Las variables locales de bloque/invocables resueltas cuyas declaraciones pertenecen al código fuente actual no requieren escanear otros módulos abiertos con la misma grafía. El formateo devuelve ediciones de texto; la capa de herramientas nunca las aplica.

`FCompletionItem::MatchQuality` es la clave principal de ordenación textual; `SortPriority` solo desempata coincidencias de igual calidad. Los adaptadores de protocolo preservan este orden mediante `sortText` de LSP y establecen `preselect` únicamente para una coincidencia exacta, exacta sin distinción de mayúsculas/minúsculas o de prefijo inequívocamente mejor. Las palabras primitivas son entradas integradas `Keyword`, mientras que las palabras de contenedor son entradas `TypeAlias`/`type`. Ambas muestran detalles localizados, conservan identificadores de tipo estables, no tienen definición en código fuente y rechazan el renombrado.

El autocompletado de espacios de nombres cualificados mantiene la hoja en el `label` estándar de LSP y en el texto de inserción (`insertText` y, cuando existe un rango de reemplazo, `textEdit.newText`), incluido un fragmento invocable o de tipo genérico disponible cuando el cliente anuncia `textDocument.completion.completionItem.snippetSupport`; de lo contrario, envía el nombre de la hoja en texto sin formato. Envía el contenedor en `labelDetails.description`. Para Valence, el campo opcional `$valencePresentation` transporta el texto final de etiqueta/declaración y los rangos semánticos UTF-16; otros clientes LSP pueden ignorarlo. Los metadatos de presentación nunca cambian el filtrado, la ordenación ni la inserción.

El autocompletado de segmentos de espacio de nombres es distinto del autocompletado de miembros de espacio de nombres. En lugares de expresión o sentencia, un elemento de espacio de nombres mantiene su hoja en `label` y `filterText` y añade `::` a la inserción solo cuando ningún separador sigue ya al rango de reemplazo. Un destino de `using namespace` inserta solo la hoja. Cuando el cliente admite fragmentos, las funciones variádicas de formateo del host como `print` utilizan una parada de argumento vacía (`print(${0})`) en contextos de llamada, en lugar de marcadores de posición inferidos del detalle combinado de sobrecargas.

Para los tokens semánticos, el adaptador LSP combina los rangos resueltos con una línea base léxica para palabras de lenguaje/tipo, directivas, macros y literales/comentarios. La línea base permanece disponible para entradas incompletas y las superposiciones se eliminan antes de codificar el flujo LSP.

Las listas de inicializadores de constructores participan en el soporte de edición: el autocompletado ofrece bases directas no utilizadas y campos directos legalmente inicializables, mientras que la ayuda de firma resuelve un destino de campo a través de su tipo declarado y muestra las sobrecargas de constructor de ese tipo. Las entradas posteriores incompletas se recuperan sin tratar el inicializador como una sentencia ordinaria.

## Contrato del protocolo LSP

`VeroScriptLspStdio` es propietario del entramado `Content-Length`, la correlación JSON-RPC, el despacho de solicitudes, la cancelación, la publicación de diagnósticos y el estado del ciclo de vida. Las actualizaciones de configuración solo de protocolo (presupuestos, trazado y límites de resultados) conservan las instantáneas semánticas. Los ajustes de análisis las invalidan; los límites de descubrimiento del espacio de trabajo invalidan el índice de símbolos sin invalidar los programas analizados. Las solicitudes de características anunciadas son:

- `textDocument/completion`
- `completionItem/resolve`
- `textDocument/hover`
- `textDocument/definition`
- `textDocument/declaration` (la ubicación de declaración en VeroScript)
- `textDocument/typeDefinition`
- `textDocument/implementation`
- `textDocument/prepareTypeHierarchy`, `typeHierarchy/supertypes` y `typeHierarchy/subtypes`
- `textDocument/documentSymbol`
- `textDocument/selectionRange`
- `textDocument/documentLink`
- `textDocument/foldingRange`
- `textDocument/semanticTokens/full`
- `textDocument/semanticTokens/full/delta`
- `textDocument/signatureHelp`
- `textDocument/references`
- `textDocument/documentHighlight`
- `textDocument/prepareRename`
- `textDocument/rename`
- `textDocument/formatting`
- `textDocument/rangeFormatting` (la selección se expande a líneas físicas completas)
- `textDocument/onTypeFormatting`
- `textDocument/codeAction` (`source.formatDocument`, `source.organizeImports` y `refactor.rewrite`)
- `workspace/symbol` y `workspaceSymbol/resolve`

Las notificaciones de ciclo de vida y sincronización son `initialize`, `initialized`, `textDocument/didOpen`, `textDocument/didChange`, `textDocument/didSave`, `textDocument/didClose`, `shutdown` y `exit`. `workspace/didChangeConfiguration` actualiza la configuración del espacio de trabajo. El servidor también acepta notificaciones de carpetas del espacio de trabajo y archivos supervisados, además de `$/cancelRequest`, que devuelve `-32800` para una solicitud cancelada.

Los activadores de autocompletado son `.`, `:` y `@`; los activadores de ayuda de firma son `(` y `,`; se anuncia la preparación de renombrado. La resolución de autocompletado preserva la documentación suministrada y promueve el detalle de un elemento a Markdown solo cuando no hay documentación presente. Los rangos de selección se anidan desde el token hasta la línea y al documento, los enlaces de documento resuelven importaciones e inclusiones entre comillas, y el delta de tokens semánticos devuelve datos completos o una edición de reemplazo basada en el identificador de resultado anterior. `source.formatDocument` es la acción de formateo; el servidor también ofrece `source.organizeImports` cuando puede eliminar de forma segura importaciones duplicadas exactas. En una posición de cursor vacía dentro del cuerpo de una clase o estructura, `refactor.rewrite` ofrece implementaciones generadas para miembros virtuales heredados accesibles y métodos de interfaz elegibles, incluidos requisitos puros y valores predeterminados virtuales sobrescribibles. El formateo de rango admite selecciones parciales, las expande a líneas físicas completas y devuelve el rango de reemplazo real.

Las posiciones LSP están basadas en cero y utilizan desplazamientos de caracteres UTF-16. Los tipos de herramientas C++ utilizan posiciones de código fuente basadas en uno y columnas de bytes; el adaptador realiza la única conversión entre estos contratos. Se aceptan cambios incrementales y se ignora una versión de documento que no sea más reciente que la versión rastreada.

## Configuración y localización

El servidor lee los ajustes de `veroscript` desde `initializationOptions` y desde `workspace/didChangeConfiguration.settings`. Los ajustes incluyen rutas de importación e importación implícita, `stdlibPath`, definiciones, macros predefinidas, políticas de importación circular y acceso a nivel de proyecto, y `bindingCatalogPaths` ordenadas.

Los catálogos de enlaces se combinan en orden; las definiciones duplicadas se rechazan. Un catálogo modificado se recarga en la siguiente solicitud que no sea de ciclo de vida y se vuelven a analizar los documentos abiertos. Un catálogo describe símbolos y documentación del host; no registra devoluciones de llamada en tiempo de ejecución.

`initialize.locale` es una preferencia BCP 47. El proceso conserva el catálogo seleccionado por su entorno cuando la preferencia no es compatible, y los archivos o claves traducidos faltantes recurren a `en-US`. Los identificadores de diagnóstico, argumentos de mensaje, identificadores de enlace, nombres de tipos y miembros, campos de protocolo, URI, rutas y texto fuente no se traducen.

## Invariantes

Las implementaciones deben preservar:

- el contrato público de posición de código fuente y rango;
- la identidad del documento y la versión aceptada adjuntas a un resultado;
- la cancelación, la correlación de solicitudes y el orden en el cable;
- identificadores de diagnóstico estables y argumentos de sustitución;
- la distinción entre un resultado de característica vacío y un fallo de protocolo; y
- la regla de que las herramientas producen ediciones pero no las aplican.

Para la lista de métodos orientados al usuario, ejemplos de configuración y comportamiento del editor, consulte la [Referencia del servidor de lenguaje de VeroScript](../../User/es-ES/lsp.md).

## Límite de depuración y DAP

La capa de depuración tiene dos contratos. `VeroScriptDebugSession` es propietario de la compilación, puntos de interrupción, ejecución paso a paso, inspección de la VM, evaluación de expresiones, escrituras de variables, captura de salida y selección de JIT/backend. `VeroScriptDapAdapter` solo mapea esas operaciones a datos de solicitud y evento con formato DAP. No debe añadir JSON, entramado stdio, entramado TCP ni un segundo motor de puntos de interrupción o evaluación.

`VeroScriptDebugSession::BindBreakpoint` es propietario de la resolución de líneas físicas/mapa del preprocesador y registra solo etiquetas de código fuente compiladas exactas. Devuelve un resultado no registrado con texto de visualización localizado para una solicitud no válida o una solicitud no ejecutable sin ubicación elegible. El adaptador preserva el ID externo de DAP, informa la línea vinculada real y publica un evento `Breakpoint`/en cable `breakpoint` `changed` después de que se revincule un punto de interrupción previo al lanzamiento.

`FDapLaunchArgs` transporta código fuente o una ruta, superposiciones para depuración multiarchivo, información de enlaces, políticas de importación, detención en la entrada, profundidad de llamadas y el backend solicitado. También transporta argumentos de script, raíces de biblioteca estándar, anulaciones de entorno locales al lanzamiento, directorio de trabajo y stdin inicial. El adaptador resuelve el backend efectivo antes de cargar; la conexión del depurador utiliza `Vm` incluso cuando la solicitud seleccionó `Mixed` o `Jit`. `Initialize` informa la cadena de versión del motor, la plataforma host y la capacidad JIT, pero estos valores son campos independientes y no se reconstruyen como una versión de producto.

El ciclo de vida del adaptador es síncrono: `ConfigurationDone` es propietario de la ejecución hasta que regresa, y un evento stopped es el único punto válido para operaciones de continuación, paso a paso, pila, ámbito, variable y evaluación. `Disconnect` reanuda una ejecución activa y limpia la sesión después de que la ejecución regrese. Un transporte de cable debe emitir `initialized` después de la respuesta initialize, no desde el propio `VeroScriptDapAdapter::Initialize()`.

### Contrato de transporte DAP

El estado `bReadOnly` del depurador del núcleo pasa a través de `FDebugVariable` y `FDapVariable` a `presentationHint.attributes = ["readOnly"]` en variables DAP. Las cargas útiles de variantes inmutables anidadas conservan ese estado, incluidos los resultados de inspección. El depurador del núcleo sigue siendo responsable de rechazar ediciones a valores inmutables.

`VeroScriptDapStdio::Run` lee y escribe JSON estándar de DAP con entramado `Content-Length` sobre flujos proporcionados por el llamador. `FDapStdioRunOptions` suministra enlaces predeterminados, rutas de catálogo, argumentos de script, rutas de biblioteca estándar, entorno, directorio de trabajo y entrada inicial. Los enlaces activos tienen prioridad sobre las rutas de catálogo; los stubs de catálogo son suficientes para la compilación y el análisis, pero las llamadas nativas requieren un registro de enlaces activo. Los enlaces activos se toman prestados y deben sobrevivir a `Run`.

El adaptador stdio acepta `program` o `source` en línea, un `fileLabel` opcional, `workspace`, `cwd` o `workingDirectory`, `stopOnEntry`, `args`, `input`, `env` o `environment`, `stdlibSearchPaths` o `stdlibPath`, rutas de importación, definiciones, rutas de catálogo de enlaces, políticas de importación circular y acceso al proyecto, `backend` y `maxCallDepth`. Los argumentos de script se pasan a `main(string[] args)` sin añadir la ruta del script. La entrada del protocolo DAP no se expone como stdin del script; `input` es el contenido inicial del flujo. Las anulaciones de entorno se aplican solo durante la ejecución y se restauran después. Los valores de solicitud se resuelven contra el espacio de trabajo cuando corresponde.

El adaptador valida la entrada de protocolo y las colecciones acotadas antes de la ejecución: hasta 4096 argumentos de script, 2048 rutas de importación, importación implícita o biblioteca estándar, y 1024 entradas de entorno. El JSON no válido, los nombres de backend no válidos o los valores de profundidad de llamadas no válidos se convierten en diagnósticos de protocolo localizados. `Initialize` devuelve el nombre del adaptador, la versión simbólica, la plataforma, la capacidad JIT y las banderas de capacidad; estos campos orientados a la máquina y los nombres de métodos de protocolo no se localizan.

`VeroScriptDapTcp::Run` reutiliza el mismo entramado DAP sobre IPv4 y atiende clientes secuencialmente. `FDapTcpRunOptions::BindAddress` tiene como valor predeterminado `127.0.0.1`; una dirección vacía o `0.0.0.0` escucha en todas las interfaces, por lo que loopback es el valor predeterminado seguro recomendado. `Port == 0` solicita un puerto efímero, que se informa a través de `OnListening` después de que el socket esté listo. `MaxSessions == 1` atiende a un cliente; `0` significa sesiones ilimitadas, y los valores negativos se normalizan a uno. Una desconexión de conexión no terminante cierra el cliente y permite la siguiente sesión. Una solicitud de terminación detiene limpiamente el bucle de escucha; TCP mapea el resultado de terminación del host DAP a un retorno exitoso del servidor, mientras que otros fallos de escucha, aceptación o sesión siguen siendo distintos de cero.

## Contrato de espacio de trabajo y solicitudes LSP

`VeroScriptLspStdio::Run` es un servidor JSON-RPC con entramado `Content-Length`. El servidor actual mantiene el análisis de documentos en un trabajador para que los mensajes de cancelación puedan observarse mientras se ejecuta una solicitud. Es un servicio LSP sobre el espacio de trabajo de herramientas, no un segundo compilador ni un modelo de código fuente separado.

### Inicialización y raíces del espacio de trabajo

El cliente puede seleccionar un catálogo BCP 47 con `initialize.locale`. Una etiqueta no compatible deja sin cambios el catálogo seleccionado por el proceso o el host. `initializeOptions` puede contener un objeto `veroscript` con los ajustes enumerados a continuación.

El descubrimiento del espacio de trabajo tiene un orden de precedencia deliberado:

- `workspaceFolders`, cuando está presente como matriz, controla las raíces incluso cuando está vacía; los URI de carpeta utilizables se convierten en las raíces de indexación de archivos cerrados, y una matriz vacía significa sin raíces.
- `rootUri` es el respaldo solo cuando `workspaceFolders` no se suministra como matriz.
- `FLspStdioRunOptions::DefaultWorkspaceRoots` se utiliza solo cuando la inicialización no suministra ni `workspaceFolders` ni `rootUri`.

Las raíces del espacio de trabajo son raíces de indexación, no rutas de importación. Se escanean recursivamente solo en busca de archivos `.vs`; se omiten los directorios `.git`, `.verocache`, `build`, `dist`, `Binaries` e `Intermediate`. Los documentos abiertos y las superposiciones de código fuente explícitas tienen prioridad sobre un archivo leído desde una raíz. `workspace/didChangeWorkspaceFolders` actualiza las raíces, y `workspace/didChangeWatchedFiles` invalida el índice de archivos cerrados y vuelve a analizar los documentos abiertos.

El servidor anuncia sincronización de apertura/cierre, cambios de texto incrementales y notificaciones de guardado con el texto del documento incluido. Durante la edición conserva la última instantánea estructuralmente utilizable para consultas de símbolos de documentos abiertos, de modo que un búfer temporalmente incompleto no borre innecesariamente todos los datos de navegación. El búfer activo sigue siendo autoritativo para los diagnósticos y las solicitudes que requieren el código fuente actual.

### Superficie LSP anunciada

La respuesta `initialize` anuncia la siguiente superficie de protocolo estable:

- Autocompletado y `completionItem/resolve`, con caracteres activadores `.`, `:` y `@`.
- Información flotante, definición, declaración, definición de tipo, implementación y operaciones de preparación/consulta de jerarquía de tipos.
- `documentSymbol`, `selectionRange`, `foldingRange`, `documentLink`, tokens semánticos completos y delta de tokens semánticos. Los tokens semánticos de rango no se anuncian.
- Ayuda de firma, referencias, resaltados de documento, `prepareRename` y renombrado.
- Formateo de documento completo, formateo de rango y formateo al escribir. El formateo al escribir se activa con `;`, `}` o un salto de línea.
- `workspace/symbol` y `workspaceSymbol/resolve`.
- Acciones de código fuente para `source.formatDocument`, `source.organizeImports` y `refactor.rewrite`, incluido `codeAction/resolve`.

La búsqueda de implementación es intencionadamente diferente de la navegación ordinaria: devuelve declaraciones concretas derivadas o sobrescritas y no redirige una solicitud de implementación a la definición original. Los resultados de símbolos del espacio de trabajo pueden incluir documentos abiertos, archivos cerrados bajo las raíces configuradas y símbolos flexibles/de host cuando las opciones de catálogo pertinentes estén habilitadas.

### Cancelación de solicitudes y salvaguardas

El servidor acepta `$/cancelRequest` mientras se procesa otra solicitud. La recopilación prolongada de símbolos del espacio de trabajo también recibe una sonda de cancelación cooperativa. Una solicitud cancelada o agotada por tiempo devuelve el error de cancelación de LSP y no debe publicar ni almacenar en caché un índice parcial de símbolos del espacio de trabajo.

Las salvaguardas predeterminadas del servidor son:

- 2000 ms de plazo para solicitudes interactivas; 5000 ms de plazo para análisis semántico.
- 512 elementos de autocompletado por respuesta.
- 2000 símbolos del espacio de trabajo por respuesta.
- 5000 ubicaciones de referencia por respuesta.
- 10 000 archivos de espacio de trabajo indexados.
- 2 MiB de tamaño máximo de código fuente para un archivo de espacio de trabajo indexado.

Los ajustes correspondientes de `veroscript` son `lspRequestTimeoutMs`, `lspAnalysisTimeoutMs`, `maxCompletionItems`, `maxWorkspaceSymbolResults`, `maxReferenceResults`, `maxWorkspaceFiles` y `maxWorkspaceFileBytes`. Los valores se ajustan a rangos seguros definidos por el servidor. Las opciones de símbolos del espacio de trabajo pueden reducir los límites de recursos del espacio de trabajo para una consulta C++, pero no pueden omitir los límites configurados en `VeroScriptWorkspace`.

### Formateo y acciones de código fuente

`VeroScriptFormat` es léxico. `FFormatOptions` usa por defecto cuatro espacios por nivel de sangría; establezca `bInsertSpaces=false` para emitir una tabulación por nivel. El formateo LSP respeta los campos `options.insertSpaces` y `options.tabSize` de la solicitud: `insertSpaces=false` emite una tabulación por nivel; de lo contrario, `tabSize` establece los espacios por nivel, con un máximo de 16 y un valor predeterminado de cuatro cuando falta o no es válido. Se aceptan definiciones y macros predefinidas para llamadores que formatean y luego vuelven a analizar, pero el formateo en sí no expande macros.

El formateo de rango expande una selección a líneas físicas completas y devuelve el rango de reemplazo real en `FRangeFormatResult`. Esto evita que un fragmento dentro de un token o línea produzca una edición parcial no válida. Un formateo fallido devuelve una edición LSP vacía en lugar de reemplazar el documento con un resultado no confiable.

Las acciones de código fuente anunciadas son deliberadamente conservadoras. Formatear documento devuelve una edición de documento completo cuando el formateo tiene éxito. Organizar importaciones elimina solo líneas de importación duplicadas con el mismo texto léxico; cuando hay delimitadores de comentarios de bloque presentes, rechaza editar porque la coincidencia orientada a líneas no puede distinguir de forma segura código de texto comentado. `codeAction/resolve` devuelve la acción ya materializada sin cambiar su carga útil de edición.

### Contrato de espacio de trabajo en C++

`VeroScriptWorkspace::WorkspaceSymbols` combina búferes abiertos, superposiciones explícitas y archivos cerrados bajo `WorkspaceRoots`. `MaxWorkspaceFiles` y `MaxWorkspaceFileBytes` se aplican al descubrimiento de archivos cerrados; no son límites de resolución de importaciones. `FWorkspaceSymbolsOptions::ShouldCancel` se toma prestado para una invocación de consulta y nunca se retiene. Una consulta cancelada establece `bCancelled`; la misma regla se aplica cuando `ImplementationDocument` delega en una consulta de símbolos del espacio de trabajo cancelada. Los llamadores deben tratar sus símbolos o implementaciones como incompletos y no deben almacenarlos en caché ni publicarlos.

La caché de símbolos del espacio de trabajo se utiliza solo para la consulta predeterminada sin personalizar y se invalida ante cambios de documento o configuración. Las opciones específicas de consulta, superposiciones explícitas, raíces, límites y sondas de cancelación no se incorporan a ese resultado almacenado en caché.

## Comentarios de documentación en el código fuente

Las consultas de autocompletado adjuntan documentación procedente de comentarios contiguos `//`/`///` o `/* ... */` inmediatamente anteriores a macros del preprocesador definidas en código fuente; la documentación de autocompletado del host procede de los metadatos de enlace. `completionItem/resolve` preserva la documentación suministrada y utiliza `detail` como Markdown solo cuando falta la documentación. La información flotante extrae comentarios contiguos antes de declaraciones de código fuente y formatea las etiquetas `@param name text`, `@return text` y `@returns text` con etiquetas del catálogo de idioma activo; las etiquetas desconocidas permanecen en el cuerpo del comentario. Esta es una convención de presentación de herramientas y no cambia el manejo de comentarios del compilador.

## Planificación de tokens semánticos

Los tokens semánticos utilizan un trabajador de análisis separado. El trabajador de protocolo ordenado es propietario de las actualizaciones de documentos, el estado de las solicitudes y la salida; los trabajos de análisis son propietarios de copias de búferes/opciones/enlaces y publican instantáneas inmutables de análisis/tokens solo después de validar versiones y dependencias. Las solicitudes completas/delta de la misma versión reutilizan flujos completos. La información flotante, la definición y el autocompletado reutilizan instantáneas analizadas válidas; las instantáneas de coloreado recuperadas no se utilizan como AST originales para consultas puntuales. Las sondas de cancelación/plazo alcanzan el análisis léxico, el preprocesamiento, el análisis sintáctico, las importaciones, el recorrido de símbolos y la codificación. La cancelación en cola despierta al trabajador de protocolo; los trabajos expirados salen de la cola sin esperar al análisis activo. Los valores predeterminados son 2000 ms para solicitudes interactivas y 5000 ms para análisis semántico. `lspAnalysisTimeoutMs` separa el presupuesto de análisis y `lspTraceAnalysis` habilita el perfilado. Consulte los [presupuestos de solicitudes](../../User/es-ES/lsp.md).

### Contratos de devoluciones de llamada, caché y ciclo de vida

`FSemanticTokensOptions::ShouldCancel` y `RecordStage` se toman prestados solo para la invocación síncrona de consulta y se ejecutan en su hilo de análisis. Las capturas deben permanecer válidas hasta que la llamada regrese. La cancelación devuelve `bCancelled` sin tokens; los resultados incompletos no deben publicarse ni almacenarse en caché. Se ignoran las excepciones del observador de perfilado. `FSemanticTokensResult::Snapshot` es propietario del programa y del almacenamiento de código fuente, pero es estado interno opaco de herramientas, no una API externa compatible de caché o reutilización.

La reutilización requiere que coincidan el contenido/versión del documento, la configuración y las dependencias. Las marcas de disco se capturan antes de leer fuentes/paquetes importados y se vuelven a comprobar antes de publicar o reutilizar; las marcas no válidas impiden la reutilización. Los cambios de superposición también invalidan las importaciones afectadas. Cerrar y volver a abrir un URI borra su estado analizado/de tokens y los ID de resultado antiguos incluso cuando la nueva versión del documento reinicia desde un número menor. Los cambios de configuración de análisis invalidan los trabajos en curso. Las etiquetas de código fuente iguales evitan canonicalizaciones redundantes del sistema de archivos; las etiquetas desiguales siguen usando comparación de rutas canónicas.

`VeroScriptLspResponsivenessTest.py` ejercita el proceso stdio real: reutilización completa/delta, información flotante durante el análisis, cancelación, plazos, ediciones de dependencias, cambios de configuración y cierre/reapertura. Las pruebas de analizador léxico y espacio de trabajo cubren el reintento tras cancelación y cambios en disco entre la carga y la construcción de la instantánea. Mantenga estas regresiones con las pruebas propias de Tooling/núcleo.

En Darwin, `Private/Internal/VeroScriptLspThread.h` crea los trabajadores de protocolo y semánticos con pilas pthread de 8 MiB. Otras plataformas utilizan `std::thread`. Preserve el comportamiento de unión/propiedad; la pila de trabajador más grande no aumenta los límites del analizador sintáctico ni de análisis. La salida JSON en punto flotante utiliza el asistente privado de formateo compartido descrito en [Conversión decimal del núcleo](../../../../../VeroScript/Resources/Docs/Developer/es-ES/architecture-and-pipeline.md#floating-formatting-support).

## Compartición de consultas preparadas y reutilización incremental

`FPreparedQuerySession` (indexada por `vs-pqs-v3`) coordina la compartición de preparaciones en curso y completadas, la reutilización de instantáneas entre archivos, la validación preparada sin bloqueos (`CORE-04`) y el análisis sintáctico seguro ante cancelación de declaraciones generadas entre trabajadores LSP. Antes de reutilizar cualquier programa o instantánea de tokens en caché, las dependencias en disco se verifican tanto por metadatos como por resumen de contenido, de modo que las reescrituras de igual tamaño e igual hora de modificación invaliden los resultados dependientes. Cuando se configura un directorio de caché incremental (`CORE-11`), `FCompileReuseSession` reutiliza pruebas a nivel de miembro (`FSymbolProofIndex`, `CompileInputProofVersion = 3`) y fragmentos de módulo `VSIC v3`, recurriendo silenciosamente a la compilación en memoria en caso de discrepancia, corrupción, advertencias, procesadores con `Cacheable = false` o directorios sin permisos de escritura.

<!-- docs-navigation -->

---

[Documentación para desarrolladores](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/es-ES/index.md)

Idioma: [en-US](../en-US/architecture-and-protocols.md) · [de-DE](../de-DE/architecture-and-protocols.md) · [es-ES](architecture-and-protocols.md) · [fr-FR](../fr-FR/architecture-and-protocols.md) · [it-IT](../it-IT/architecture-and-protocols.md) · [ja-JP](../ja-JP/architecture-and-protocols.md) · [ko-KR](../ko-KR/architecture-and-protocols.md) · [pt-BR](../pt-BR/architecture-and-protocols.md) · [ru-RU](../ru-RU/architecture-and-protocols.md) · [zh-CN](../zh-CN/architecture-and-protocols.md) · [zh-TW](../zh-TW/architecture-and-protocols.md)
