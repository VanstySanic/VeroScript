# Servidor de lenguaje de VeroScript

`veroscript-lsp` es el servidor de lenguaje de VeroScript. Se comunica mediante entrada y salida estándar utilizando mensajes JSON-RPC entramados con `Content-Length`. Un editor u otro cliente LSP debe iniciar el ejecutable del servidor de lenguaje de la misma distribución de VeroScript que el proyecto.

El servidor utiliza directamente el compilador y el motor de herramientas. Por lo tanto, comparte las reglas del lenguaje, las importaciones, el estado del preprocesador, los metadatos de enlaces del host y el catálogo de diagnósticos con la herramienta de línea de comandos. Un editor debe pasar la misma configuración de proyecto a ambos procesos en lugar de implementar un segundo analizador sintáctico.

La información flotante devuelve Markdown estructurado: un encabezado de símbolo, firmas de VeroScript en bloques cercados con sobrecargas en líneas separadas, documentación y una ubicación de definición. Los resúmenes flotantes nativos de Tooling y de la CLI siguen siendo texto sin formato.

## Ciclo de vida y transporte

El orden normal de solicitudes es:

1. enviar `initialize`;
2. esperar la respuesta y enviar `initialized`;
3. enviar mensajes de documentos, espacio de trabajo y características de lenguaje;
4. enviar `shutdown` y esperar su respuesta; y
5. enviar la notificación `exit`.

La notificación `exit` cancela el análisis semántico en cola y activo, de modo que el cierre del proceso no espera al plazo de análisis.

El servidor acepta mensajes JSON-RPC desde el cable mientras se ejecuta una solicitud. El trabajador de protocolo aplica las actualizaciones de documentos en orden de cable. Un cliente puede enviar `$/cancelRequest` para una solicitud pendiente. Una solicitud cancelada devuelve el código de error JSON-RPC `-32800`. Los escaneos de símbolos de espacio de trabajo cerrado comprueban la cancelación de forma cooperativa al enumerar archivos y entre análisis de archivos individuales. Las solicitudes también tienen un plazo acotado en el servidor, de modo que una consulta obsoleta del editor no puede mantener vivo indefinidamente un escaneo grande del espacio de trabajo. La cola de entrada está acotada y aplica contrapresión en lugar de crecer sin límite.

Si el cliente anuncia registro dinámico para `workspace/didChangeWatchedFiles`, el servidor envía `client/registerCapability` después de `initialized` y solicita supervisores para `**/*.vs` y `**/*.[vV][sS][lL][iI][bB]`. Los clientes sin soporte de registro dinámico pueden configurar esos patrones por sí mismos y enviar notificaciones `workspace/didChangeWatchedFiles` explícitamente.

`Content-Length` se mide en bytes UTF-8. Los encabezados y el cuerpo están separados por una línea CRLF vacía. Los errores de protocolo o JSON malformado se informan en el flujo de error del proceso. Un `exit` enviado sin un `shutdown` exitoso produce un resultado de proceso distinto de cero.

Los URI de archivo siguen las reglas estándar de URI de archivo de LSP. Un URI UNC como `file://server/share/module.vs` sigue siendo una ruta de red y realiza el viaje de ida y vuelta sin perder sus componentes de host o recurso compartido.

## Análisis semántico y presupuestos de solicitudes

Las actualizaciones de documentos se aplican en orden de recepción. El análisis de tokens semánticos se ejecuta en un trabajador separado con instantáneas propias de documentos y enlaces, lo que permite que la información flotante y el autocompletado respondan mientras se ejecuta el coloreado. Las instantáneas analizadas válidas y los flujos completos de tokens se reutilizan para documentos sin cambios. Los cambios en documentos o dependencias invalidan los resultados afectados; los cambios de configuración de análisis, archivos supervisados y enlaces desencadenan un nuevo análisis. Cambiar solo los presupuestos de solicitudes, el trazado o los límites de resultados conserva las instantáneas semánticas existentes; los límites de descubrimiento del espacio de trabajo actualizan la búsqueda de símbolos sin borrar los programas analizados. Antes de reutilizar un resultado en caché, las dependencias en disco se verifican tanto por metadatos de archivo como por resumen de contenido, de modo que reescribir una dependencia de disco no abierta con el mismo tamaño de archivo y hora de modificación sigue invalidando los resultados afectados de `definition`, `references` y `rename`. El análisis sustituido devuelve `-32801` y no puede publicar tokens obsoletos.

<a id="installed-gui-diagnostics"></a>

Para proyectos con análisis de GUI instalada habilitado, los diagnósticos de documentos se ejecutan en segundo plano. Una vez validada una preparación, el servidor puede reutilizarla al cambiar entre documentos usados recientemente para responder tokens semánticos, ir a definición, información flotante, autocompletado y ayuda de firma. Los cambios en el documento, sus entradas o el entorno de paquetes pueden invalidar la preparación y desencadenar un nuevo análisis.

En proyectos grandes, el análisis en frío o ediciones intensivas aún pueden exceder el presupuesto predeterminado de tokens semánticos; si una solicitud de resaltado semántico agota su tiempo (`-32001`), vuelva a intentarlo una vez que finalice el análisis en segundo plano para la versión actual del documento. Las solicitudes de la misma versión comparten instantáneas semánticas exactas con aislamiento estricto de generación, de modo que el trabajo cancelado o sustituido no puede filtrar resultados obsoletos (`TOOL-01`). Las solicitudes de renombrado (`textDocument/rename`) validan los enlaces semánticos posteriores al renombrado, rechazan renombrados en conflicto y preservan los bordes de sobrescritura de métodos virtuales para que renombrar nunca rompa una sobrescritura existente ni introduzca accidentalmente un nuevo despacho de sobrescritura (`TOOL-03`). Las ediciones del espacio de trabajo utilizan `documentChanges` versionados, y las solicitudes `codeAction/resolve` obsoletas o los destinos modificados en disco se rechazan de forma segura. La cuota `maxWorkspaceFiles` cuenta solo archivos cerrados en disco y no penaliza los búferes abiertos del editor.

Cerrar y volver a abrir el mismo URI inicia un nuevo ciclo de vida del documento: los ID de resultado de tokens semánticos antiguos se descartan incluso si el número de versión se reinicia. Una solicitud delta con un ID antiguo recibe datos completos de tokens; utilice el nuevo `resultId` devuelto para solicitudes posteriores.

Los presupuestos comienzan cuando el trabajador de protocolo despacha una solicitud. El tiempo en cola del análisis semántico cuenta para su presupuesto; el tiempo en la cola de entrada no. El trabajo cancelado devuelve `-32800`, el trabajo expirado devuelve `-32001`. Las solicitudes expiradas en cola se liberan sin esperar a un análisis activo. Por compatibilidad, establecer solo `lspRequestTimeoutMs` también establece el presupuesto de análisis; establezca `lspAnalysisTimeoutMs` explícitamente para separarlos. El trazado informa los tiempos de `lex`, `preprocess`, `parse`, resolución de importaciones (`imports`), `symbols`, `queries`, `encoding` y cola de análisis. `load` incluye sus etapas anidadas de análisis sintáctico/preprocesamiento/importaciones; los tiempos no deben sumarse como costes exclusivos.

Los tiempos de espera del cliente también deben contemplar la espera en la cola de protocolo y el trabajo de actualización de documentos/diagnósticos. Estos presupuestos cooperativos de análisis no garantizan un tiempo máximo de respuesta de extremo a extremo.

## Inicialización y configuración

`initialize.locale` es una preferencia de idioma BCP 47 para diagnósticos y otro texto mostrado producido por las herramientas. Establézcala antes de abrir documentos. El servidor de lenguaje aplica el objeto `veroscript` en `initializationOptions` y acepta el mismo objeto en `workspace/didChangeConfiguration.settings`:

```json
{
	"locale": "en-US",
	"initializationOptions": {
		"veroscript": {
			"importPaths": ["src", "shared"],
			"stdlibPath": "stdlib",
			"defines": ["FEATURE_SCORE=1"],
			"implicitImportPaths": [],
			"allowCircularImports": true,
			"allowProjectWideAccess": false,
			"lspTraceAnalysis": false,
			"maxCompletionItems": 512,
			"maxWorkspaceSymbolResults": 2000,
			"maxReferenceResults": 5000,
			"maxWorkspaceFiles": 10000,
			"maxWorkspaceFileBytes": 2097152,
			"bindingCatalogPaths": ["bindings/core.json", "bindings/game.json"],
			"predefinedMacros": [
				{
					"name": "FEATURE",
					"parameters": ["value"],
					"variadic": false,
					"body": "value",
					"sourceName": "host"
				}
			]
		}
	}
}
```

| Ajuste | Tipo | Significado |
| --- | --- | --- |
| `importPaths` | matriz de cadenas | Raíces adicionales de búsqueda de módulos. |
| `stdlibPath` | cadena | Raíz de búsqueda de la biblioteca estándar. Un valor vacío borra la raíz personalizada. |
| `defines` | matriz de cadenas | Definiciones de preprocesador tipo objeto, como `FEATURE_SCORE=1`. |
| `implicitImportPaths` | matriz de cadenas | Archivos disponibles para cada fuente analizada, sujetos a las reglas normales de visibilidad. |
| `allowCircularImports` | booleano | Si se aceptan dependencias circulares de módulos. |
| `allowProjectWideAccess` | booleano | Si las declaraciones no exportadas pueden compartirse a nivel de proyecto. |
| `lspRequestTimeoutMs` | entero | Plazo de solicitud interactiva en milisegundos (50–30000), por defecto 2000. |
| `lspAnalysisTimeoutMs` | entero | Presupuesto de análisis semántico completo/delta en milisegundos (50–30000), por defecto 5000. Si se establece explícitamente cualquiera de los dos tiempos de espera, los diagnósticos en segundo plano para proyectos que usan paquetes instalados también usan el presupuesto de análisis efectivo. Sin ninguna anulación, un nuevo servidor usa un presupuesto de diagnóstico separado de 60000 ms. |
| `lspTraceAnalysis` | booleano | Emitir tiempos de análisis mediante `window/logMessage`, por defecto `false`. |
| `maxCompletionItems` | entero | Número máximo de entradas de autocompletado devueltas en una lista (32–5000); una lista truncada se marca como incompleta. |
| `maxWorkspaceSymbolResults` | entero | Número máximo de símbolos devueltos por una solicitud `workspace/symbol` (64–20000). |
| `maxReferenceResults` | entero | Número máximo de ubicaciones devueltas por una solicitud de referencias (64–50000). |
| `maxWorkspaceFiles` | entero | Número máximo de archivos `.vs` cerrados indexados bajo las raíces del espacio de trabajo LSP (1–100000). |
| `maxWorkspaceFileBytes` | entero | Límite de tamaño por archivo para la indexación de espacio de trabajo cerrado (1024–67108864 bytes). |
| `bindingCatalogPaths` | matriz de cadenas | Archivos ordenados de catálogos de enlaces del host. Los catálogos se combinan y las definiciones duplicadas se rechazan. |
| `predefinedMacros` | matriz de objetos | Macros de función estilo host con `name`, `parameters`, `variadic`, `body` y `sourceName` opcional. |

Las rutas y definiciones de macros deben coincidir con la invocación CLI utilizada para el mismo proyecto. `bindingCatalogPaths` se comprueba cuando se inicia el servidor y nuevamente cuando cambian los archivos. Un catálogo modificado se recarga y se vuelven a analizar todos los documentos abiertos; un catálogo no registra devoluciones de llamada en tiempo de ejecución por sí mismo.

La respuesta `initialize` también contiene `serverInfo` con el nombre del servidor, la versión generada del producto, la plataforma del host y la capacidad JIT. Estos campos describen la distribución en ejecución; los clientes pueden mostrarlos, pero no deben codificar de forma fija una versión concreta ni inferir semántica del lenguaje a partir de la plataforma o el valor JIT.

## Capacidades anunciadas

El servidor anuncia las siguientes capacidades LSP:

| Capacidad | Contrato |
| --- | --- |
| Sincronización de texto | Notificaciones de apertura/cierre, cambios incrementales y notificaciones de guardado con texto. |
| Autocompletado | Caracteres activadores `.`, `:` y `@`; los elementos de autocompletado incluyen documentación resuelta cuando está disponible. La resolución la preserva y promueve `detail` a Markdown solo cuando falta documentación. |
| Información flotante | Detalle de símbolo resuelto y documentación contigua de código fuente o del host. Las etiquetas `@param` y `@return(s)` del código fuente usan etiquetas localizadas. |
| Definición y declaración | Las solicitudes de definición y declaración se resuelven en ubicaciones de declaración de VeroScript. |
| Definición de tipo | Navega a una declaración coincidente de clase, estructura, interfaz, enumeración o alias de tipo, con recuperación para búferes incompletos. |
| Implementación | Encuentra tipos derivados concretos y sobrescrituras coincidentes de interfaz/virtuales; no redirige implementación a definición. |
| Símbolos de documento | Símbolos anidados, incluidos espacios de nombres de usuario y estándar. |
| Rangos de selección | Rangos padre de token, línea y documento completo. |
| Enlaces de documento | Resuelve destinos entre comillas de `import` y `#include` mediante rutas de búsqueda de módulos y documentos abiertos. |
| Rangos de plegado | Rangos de plegado seguros para el analizador léxico de bloques, comentarios contiguos y grupos de importaciones. |
| Tokens semánticos | Tokens completos y actualizaciones delta completas; no se anuncian solicitudes de rango. |
| Ayuda de firma | Caracteres activadores `(` y `,`. |
| Referencias y resaltados | Referencias del espacio de trabajo más resaltados de documento conscientes de lectura/escritura. |
| Renombrado | Se admite `prepareRename` antes de `rename`. |
| Formateo | Formateo de documento completo, formateo de rango expandido a líneas y formateo local al escribir tras `;`, `}` o salto de línea. |
| Acciones de código | `source.formatDocument`, eliminación segura de importaciones duplicadas `source.organizeImports` y `refactor.rewrite` para implementaciones de métodos generadas; se admite `codeAction/resolve`. |
| Símbolos del espacio de trabajo | Coincidencia sin distinción de mayúsculas y minúsculas en búferes abiertos, raíces del espacio de trabajo configuradas y símbolos disponibles del host/flexibles. |

## Superficie de métodos del protocolo

El servidor acepta estos mensajes de ciclo de vida y sincronización:

- `initialize`, `initialized`, `shutdown` y `exit`;
- `textDocument/didOpen`, `textDocument/didChange`, `textDocument/didSave` y `textDocument/didClose`;
- `workspace/didChangeConfiguration`, `workspace/didChangeWorkspaceFolders` y `workspace/didChangeWatchedFiles`; y
- `$/cancelRequest` para cancelar una solicitud pendiente.

Los métodos de solicitud de características son:

- `textDocument/completion` y `completionItem/resolve`;
- `textDocument/hover`, `textDocument/definition`, `textDocument/declaration`, `textDocument/typeDefinition` y `textDocument/implementation`;
- `textDocument/prepareTypeHierarchy`, `typeHierarchy/supertypes` y `typeHierarchy/subtypes`;
- `textDocument/documentSymbol`, `textDocument/selectionRange`, `textDocument/documentLink` y `textDocument/foldingRange`;
- `textDocument/semanticTokens/full` y `textDocument/semanticTokens/full/delta`;
- `textDocument/signatureHelp`, `textDocument/references` y `textDocument/documentHighlight`;
- `textDocument/prepareRename` y `textDocument/rename`;
- `textDocument/formatting`, `textDocument/rangeFormatting`, `textDocument/onTypeFormatting`, `textDocument/codeAction` y `codeAction/resolve`; y
- `workspace/symbol` y `workspaceSymbol/resolve`.

## Sincronización de documentos

El servidor utiliza sincronización incremental LSP (`textDocumentSync.change = 2`). Cada cambio se aplica a la superposición actual en memoria en el orden enviado por el cliente. El servidor acepta cambios de texto completo así como cambios con rango. Las posiciones de línea y carácter de LSP están basadas en cero y utilizan unidades de código UTF-16.

Las versiones de documento son monótonas dentro de cada ciclo de vida abierto de un URI. Un `didChange` cuya versión no sea más reciente que la última versión aceptada se ignora, lo que evita que mensajes retrasados del editor reemplacen texto más reciente. `didSave` puede incluir el texto completo y actualiza la superposición antes de publicar diagnósticos. `didClose` elimina la superposición y borra los diagnósticos publicados previamente para ese URI.

Los búferes abiertos anulan los archivos en disco durante la resolución de importaciones. Esto significa que un módulo importado puede analizarse según su contenido actual en el editor incluso antes de guardarlo.

`initialize.workspaceFolders` (o `rootUri`) establece raíces explícitas de índice de archivos cerrados. `workspace/didChangeConfiguration` aplica la nueva configuración del espacio de trabajo y vuelve a analizar los documentos abiertos. `workspace/didChangeWorkspaceFolders` añade y elimina esas raíces antes de volver a analizar los documentos abiertos. Una notificación `workspace/didChangeWatchedFiles` invalida el índice de símbolos del espacio de trabajo y vuelve a analizar los documentos abiertos para que los cambios en disco sean visibles.

## Diagnósticos y características de lenguaje

Después de `didOpen`, un `didChange` aceptado, `didSave` o un cambio de configuración del espacio de trabajo, el servidor publica `textDocument/publishDiagnostics`. Los diagnósticos se agrupan por archivo fuente, incluidos los archivos importados informados por el analizador. Cuando un archivo queda limpio, el servidor publica una matriz vacía de diagnósticos para que desaparezcan los marcadores obsoletos del editor. Cada diagnóstico incluye su gravedad LSP, mensaje, código estable cuando está disponible y `source: "veroscript"`.

Los resultados de consulta siguen el modelo del lenguaje en lugar del uso de mayúsculas y minúsculas de los identificadores:

- El autocompletado agrupa las sobrecargas invocables con el mismo nombre visible en un solo elemento y lista cada firma orientada al código fuente en una línea de detalle separada. En un contexto de llamada, un elemento invocable sobrecargado utiliza una parada de argumento vacía, como `Select(${0})`, en lugar de adivinar los parámetros de qué sobrecarga insertar. Un elemento invocable no sobrecargado puede incluir un fragmento LSP como `Helper(${1:count}, ${2:name})`; los autocompletados de tipos genéricos pueden incluir fragmentos como `HostPair<${1}, ${2}>`. Si `<` sigue al rango de reemplazo, con espacios o tabulaciones opcionales, el servidor omite el fragmento genérico e inserta solo el nombre del tipo, evitando un segundo `<`. El autocompletado invocable omite su fragmento cuando ya sigue un `(` de apertura al destino, evitando sintaxis de llamada duplicada. El texto de fragmento se envía solo cuando el cliente anuncia `textDocument.completion.completionItem.snippetSupport`; de lo contrario, la inserción recurre a texto sin formato. Con soporte de fragmentos, las funciones variádicas de formateo del host utilizan una parada de argumento vacía en contextos de llamada, por ejemplo `print(${0})`, en lugar de marcadores de posición derivados del detalle combinado de sobrecargas. Sin soporte de fragmentos, solo se inserta el nombre de la función. Los catálogos del host y los elementos integrados flexibles participan en el autocompletado.
- En una posición válida vacía o con prefijo de identificador dentro del cuerpo de una clase o estructura, el autocompletado puede generar declaraciones para miembros virtuales heredados accesibles que no sean finales y no hayan sido implementados aún, además de métodos de interfaz elegibles, incluidos requisitos no implementados y valores predeterminados virtuales sobrescribibles. Las firmas genéricas se especializan para el tipo derivado. Aceptar un candidato inserta un esqueleto de método con un cuerpo editable `throw 0;`; las implementaciones de interfaces puras no añaden `override`. En una posición de cursor vacía, los mismos candidatos están disponibles como acciones de código `refactor.rewrite`. Los clientes sin soporte de fragmentos reciben texto de método sin formato.
- Un autocompletado procedente de un espacio de nombres cualificado conserva su nombre de hoja en `label` y utiliza un fragmento invocable o de tipo genérico disponible en `insertText` (y `textEdit.newText` cuando está presente) cuando el cliente anuncia soporte; de lo contrario, inserta el nombre de la hoja como texto sin formato. Su contenedor está en `labelDetails.description` estándar. Los metadatos opcionales `$valencePresentation` proporcionan a Valence el texto renderizado de etiqueta/declaración y rangos semánticos UTF-16; otros clientes LSP pueden ignorarlos. Nunca cambian el filtrado, el orden de clasificación ni el texto insertado.
- El autocompletado de segmentos de espacio de nombres mantiene la hoja en `label` y `filterText`. En un sitio de expresión o sentencia, aceptar un espacio de nombres inserta `::` a menos que un separador ya siga al rango de reemplazo; los destinos de `using namespace` insertan solo la hoja.
- El autocompletado ordena la calidad de coincidencia textual antes que la prioridad contextual: coincidencia exacta, exacta sin distinción de mayúsculas/minúsculas, prefijo, límite de palabra/camel-case, contenida y luego subsecuencia. Su `sortText` transporta ese orden completo. El primer elemento se marca como `preselect` solo cuando su nivel exacto, exacto sin distinción de mayúsculas/minúsculas o de prefijo es estrictamente mejor que el de cualquier otro elemento devuelto.
- Las palabras primitivas y de contenedores son tipos integrados. Una grafía primitiva permanece como `keyword` en autocompletado, información flotante y tokens semánticos; una grafía de contenedor es `type`/alias de tipo. Ambas proporcionan detalles flotantes localizados, carecen de definición en código fuente y no pueden renombrarse.
- `completionItem/resolve` conserva el elemento de autocompletado original y preserva la documentación suministrada. Si falta documentación pero `detail` está presente, la resolución expone `detail` como documentación Markdown.
- La información flotante lee comentarios contiguos anteriores a declaraciones de código fuente. Los elementos de autocompletado para macros del preprocesador definidas en código fuente pueden incluir su comentario precedente; la documentación de autocompletado del host procede de los metadatos de enlace. La información flotante formatea las etiquetas de código fuente `@param`, `@return` y `@returns` con etiquetas localizadas.
- La información flotante, definición, definición de tipo, referencias, renombrado y tokens semánticos tratan cada segmento de espacio de nombres confirmado como un espacio de nombres. Esto incluye espacios de nombres de usuario anidados y el árbol reservado `std::`. La entrada incompleta se maneja como un estado del editor; la información flotante puede usar la última instantánea estructuralmente utilizable cuando el token actual no ha cambiado.
- `textDocument/declaration` es compatible con la búsqueda de definición porque VeroScript no tiene un destino separado de declaración adelantada en este protocolo.
- `textDocument/implementation` devuelve tipos derivados y sobrescrituras coincidentes de interfaz o miembros virtuales; solo califican miembros virtuales no finales, sobrescritos o abstractos con firmas de parámetros y `const` coincidentes. Las coincidencias de nombres de tipo ambiguas se omiten, y la solicitud no se disfraza de búsqueda de definición.
- `textDocument/prepareRename` valida el símbolo y devuelve su rango exacto y marcador de posición. Los espacios de nombres de usuario pueden renombrarse junto con sus usos cualificados. Los espacios de nombres de la biblioteca estándar son de solo lectura y devuelven un error de renombrado.
- La búsqueda de definición de tipo prefiere la navegación semántica y puede recuperar una declaración de tipo coincidente desde un esquema tolerante al análisis sintáctico o una cabecera de declaración incompleta.
- Los rangos de selección se anidan desde el token bajo el cursor hasta su línea y luego hasta el documento completo.
- Los enlaces de documento reconocen rutas de módulo entre comillas después de `import` o `#include` (incluido un prefijo `export` opcional). Utilizan el resolutor de módulos del núcleo, incluido el directorio actual, las rutas de búsqueda configuradas, las raíces de biblioteca estándar y los documentos abiertos sin guardar. Los destinos no resueltos mantienen un enlace local.
- El delta de tokens semánticos devuelve una carga útil de datos completa cuando el resultado anterior es desconocido u obsoleto. Cuando el identificador de resultado coincide, devuelve la edición contigua más pequeña del flujo de enteros (o una lista de ediciones vacía) y un nuevo identificador de resultado.
- La leyenda completa de tokens semánticos es `namespace`, `type`, `class`, `enum`, `interface`, `struct`, `variable`, `property`, `enumMember`, `function`, `method`, `macro`, `keyword`, `decorator`, `decoratorArgument`, `constant`, `label`, `string`, `number`, `comment` y `preprocessor`. Una línea base léxica también clasifica palabras de lenguaje/tipo, encabezados de directivas y nombres de macros. Cubre cada línea física válida sin superponer rangos LSP, y permanece disponible mientras el análisis de declaraciones se recupera de entradas incompletas.
- El autocompletado y la navegación de miembros siguen las reglas estrictas de `.` / `::`: `obj.` ofrece miembros de instancia y miembros estáticos accesibles desde instancia; `Type::` ofrece miembros estáticos, tipos anidados, valores de enumeración y métodos cualificados elegibles; `obj.Ancestor::` ofrece métodos de instancia de ancestros directamente invocables; y `Super::` ofrece campos y métodos accesibles de la base inmediata. El autocompletado, la información flotante, la ayuda de firma, el esquema, la definición, las referencias y el renombrado también reconocen declaraciones `concept`, abreviaturas `template<Concept T>`, cláusulas finales `requires (...)` y firmas de referencia `const` de dos niveles (`T&`, `T const&`, `const T&`, `const T const&`).
- El formateo de rango expande de forma segura una selección a líneas físicas completas y preserva la sangría del bloque envolvente. El formateo preserva el espaciado literal de tokens para argumentos de macros que participan en la conversión a cadena con `#` (`TOOL-02`). El formateo de documento completo, de rango y al escribir respeta `insertSpaces`: `insertSpaces=false` emite una tabulación por nivel; de lo contrario, `tabSize` establece los espacios por nivel, con un máximo de 16 y un valor predeterminado de cuatro cuando falta o no es válido. El formateo al escribir aplica la misma edición local segura por línea tras `;`, `}` o salto de línea.
- Una solicitud de acción de código devuelve `source.formatDocument` a menos que `context.only` la excluya. También devuelve `source.organizeImports` solo cuando las líneas de importación duplicadas exactas pueden identificarse y eliminarse de forma segura; esa acción elimina únicamente esos duplicados.
- En una posición de cursor vacía dentro del cuerpo de una clase o estructura, una solicitud de acción de código también puede devolver acciones `refactor.rewrite` para las mismas implementaciones de métodos generadas ofrecidas por el autocompletado. `context.only` puede filtrar estas acciones por `refactor` o `refactor.rewrite`.
- Las consultas de símbolos del espacio de trabajo no distinguen entre mayúsculas y minúsculas y se dividen por espacios en blanco. Coinciden con nombres de símbolos, nombres cualificados, contenedores, detalles y etiquetas de archivo; se aceptan tanto `::` como el separador heredado `.`. Las coincidencias exactas y de prefijo se clasifican por delante de las coincidencias difusas de subsecuencia. Cada elemento lleva un `data.veroscriptSymbolId` estable; `workspaceSymbol/resolve` actualiza sus campos de detalle y contenedor y conserva el elemento original cuando el ID es desconocido.
- Los símbolos de documento y los símbolos del espacio de trabajo exponen contenedores de espacio de nombres. La misma identidad de declaración se devuelve una sola vez incluso si se observa a través de múltiples rutas importadas. Las entradas de catálogo del host sin archivo fuente utilizan el URI `veroscript:host-bindings` y un rango cero.

Cuando una solicitud no tiene resultado aplicable, el servidor devuelve el resultado LSP nulo o vacío apropiado para ese método. Los métodos no compatibles devuelven JSON-RPC `-32601`; los parámetros malformados devuelven `-32602` cuando el método requiere un documento o posición específicos.

## Localización

El servidor utiliza la misma política de localización que la CLI y el tiempo de ejecución. El idioma en `initialize.locale` cambia la presentación de diagnósticos y herramientas, no la semántica del script ni la resolución de símbolos. Los ID/códigos de mensaje siguen siendo el límite estable de integración; los clientes no deben ramificar según texto de mensajes traducidos. Los archivos o claves traducidos faltantes recurren al catálogo `en-US`.

## Referencias relacionadas

- [Módulo Tooling](index.md) para la superficie de consulta y espacio de trabajo en C++.
- [Referencia de la CLI](../../../../../VeroScriptCli/Resources/Docs/User/es-ES/index.md) para opciones de compilación, argumentos de script y comandos de paquetes.
- [Enlaces del host y catálogos de enlaces](../../../../../Extensions/Language/Cpp/Resources/Docs/User/es-ES/bindings.md) para campos de catálogo, validación y registro en tiempo de ejecución.
- [Depuración](debugging.md) para el transporte DAP independiente.

## Fuentes de módulos proporcionadas por el host

El servidor de lenguaje independiente de Runtime utiliza los paquetes instalados para cada archivo abierto. Busca el proyecto más cercano dentro de la carpeta del espacio de trabajo contenedora. Si el archivo pertenece a varias carpetas, utiliza la carpeta más específica. Los archivos fuera del espacio de trabajo, incluidos los archivos abiertos con una lista vacía de carpetas de espacio de trabajo, inician el descubrimiento desde su propio directorio. Cuando no se selecciona ningún proyecto, el servidor puede usar el entorno de componente actual de Runtime o SDK.

Para un proyecto por encima del límite del espacio de trabajo, establezca `initializationOptions.veroscript.packageEnvironmentPath` en su directorio. Las rutas relativas parten del directorio de lanzamiento del servidor. Establezca `packageComponentRoot` en `true` para seleccionar en su lugar un componente verificado de Runtime o SDK. Un host que suministra un entorno de módulos resuelto a través de la API de Tooling conserva ese entorno para su conexión.

El análisis de paquetes utiliza módulos públicos instalados y catálogos de enlaces y vuelve a leer el entorno tras cambios de estado de paquetes. Ejecute el gestor de paquetes explícitamente para instalar dependencias o recuperar una transacción pendiente. El servidor registra el proyecto afectado y el código de diagnóstico del gestor de paquetes cuando su entorno no puede utilizarse.

Las fuentes en disco utilizan URI de archivo. Los clientes que admiten fuentes de módulos dinámicas establecen `capabilities.experimental.veroscriptModuleEnvironment.dynamicModuleSources` en `true` durante la inicialización. Si el servidor anuncia la misma capacidad, pase el URI `veroscript-module:` completo devuelto en el campo `uri` de una solicitud `veroscript/moduleSource`. El URI identifica el proyecto, la generación instalada y la instantánea de compilación. La respuesta suministra texto de solo lectura y repite la identidad correspondiente. Si la instantánea ha expirado, el servidor devuelve `-32801` para que el cliente pueda pedir al usuario que navegue de nuevo. Los entornos fijos proporcionados por el host siguen anunciando su huella de inicialización y devuelven `null` para fuentes no disponibles.

Para una declaración de tipo ordinaria en una biblioteca compilada, el servidor puede abrir el texto preprocesado retenido en una vista de solo lectura. La respuesta `veroscript/moduleSource` para esta vista incluye `sourceView: "preprocessed"`. El servidor omite ubicaciones cuando no puede verificar el texto fuente ni las coordenadas correspondientes.

<a id="rename-line-endings"></a>

## Finales de línea para renombrado

Tanto `textDocument/prepareRename` como `textDocument/rename` rechazan un CR aislado. Si un documento afectado por el renombrado contiene uno, el servidor no devuelve ediciones. Convierta los documentos afectados a LF o CRLF y vuelva a intentarlo.

<!-- docs-navigation -->

---

[Documentación de usuario](index.md) · [VeroScript](../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../en-US/lsp.md) · [de-DE](../de-DE/lsp.md) · [es-ES](lsp.md) · [fr-FR](../fr-FR/lsp.md) · [it-IT](../it-IT/lsp.md) · [ja-JP](../ja-JP/lsp.md) · [ko-KR](../ko-KR/lsp.md) · [pt-BR](../pt-BR/lsp.md) · [ru-RU](../ru-RU/lsp.md) · [zh-CN](../zh-CN/lsp.md) · [zh-TW](../zh-TW/lsp.md)
