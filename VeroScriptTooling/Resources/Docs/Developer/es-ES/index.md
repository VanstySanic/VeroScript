# Documentación técnica de VeroScript Tooling

`VeroScriptTooling` es la capa pública de análisis, servicio de lenguaje, espacio de trabajo e integración de depurador compartida por los hosts de CLI, IDE, LSP y DAP. Estas páginas describen contratos para desarrolladores y límites de implementación. No son instrucciones de uso de editor ni de línea de comandos.

## Puntos de entrada públicos

Los servicios públicos de consulta en C++ son `VeroScriptAnalyzer`, `VeroScriptCallHelp`, `VeroScriptComplete`, `VeroScriptHover`, `VeroScriptNavigation`, `VeroScriptOutline`, `VeroScriptFindReferences`, `VeroScriptDocumentHighlight`, `VeroScriptRename`, `VeroScriptFormat` y `VeroScriptWorkspaceSymbols`.

Los puntos de entrada de estado y protocolo son `VeroScriptWorkspace`, `VeroScriptLspStdio` y `VeroScriptDebugger`. La integración de depuración se expone mediante `VeroScriptDebugSession`, `VeroScriptDapAdapter`, `VeroScriptDapStdio` y `VeroScriptDapTcp`. `VeroScriptToolingTypes` y `VeroScriptDapTypes` definen las estructuras de datos compartidas de resultados, opciones, protocolo y depurador.

Entre los tipos públicos importantes de resultados y opciones se incluyen `FTextPosition`, `FTextRange`, `FDiagnostic`, `FTextEdit`, `FDocumentOverlay`, `FWorkspaceOptions`, `FAnalyzeOptions`, `FCompletionResult`, `FHoverResult`, `FReferencesResult`, `FRenameResult` y `FWorkspaceSymbolsResult`. Los campos exactos y los valores predeterminados se definen en los encabezados públicos; esta documentación explica los contratos entre servicios que los rodean.

## Capas

El núcleo del lenguaje es propietario del análisis sintáctico, el análisis semántico, la carga de módulos, los diagnósticos, los metadatos de tiempo de ejecución y la semántica del depurador. `VeroScriptTooling` consume esos contratos públicos y no debe inspeccionar el estado privado del compilador ni de la VM a través de la capa de incrustación en C++.

`VeroScriptWorkspace` es propietario de las superposiciones de documentos, el contexto de proyecto y módulos, la resolución de código fuente e importaciones, el contexto del preprocesador, los catálogos de enlaces y el estado entre archivos. Los servicios de características consultan un código fuente, un archivo o un estado de espacio de trabajo explícito. No acceden al estado global del IDE y no escriben archivos de usuario.

Los adaptadores LSP y DAP serializan resultados estructurados de herramientas. Son propietarios del entramado, la correlación de solicitudes, el anuncio de capacidades, la cancelación, los errores de protocolo y el orden de eventos; no deben reimplementar el análisis sintáctico, la resolución, el formateo, la evaluación de bytecode, la semántica de puntos de interrupción ni el ciclo de vida de los objetos del depurador.

## Coordenadas de código fuente y ediciones

La API pública de consulta en C++ utiliza los tipos públicos de posición de texto y rango. Las posiciones de consulta son coordenadas de código fuente basadas en uno. El adaptador LSP las convierte hacia y desde las posiciones UTF-16 basadas en cero del protocolo. Los hosts no deben realizar una segunda conversión de coordenadas independiente.

Los resultados y las ediciones están vinculados a la identidad del documento y al estado del código fuente utilizados para producirlos. Un host aplica valores `FTextEdit` solo después de comprobar que el documento sigue siendo la misma versión o superposición. La capa de herramientas nunca aplica ediciones por sí misma.

## Localización y diagnósticos

Los diagnósticos son registros estructurados con identificadores estables, ubicaciones de código fuente, gravedad y argumentos de sustitución. El sistema de catálogos compartido localiza el mensaje mostrado y recurre al inglés cuando un idioma o mensaje no está disponible. Los identificadores de diagnóstico, argumentos, métodos de protocolo, campos JSON, etiquetas de idioma, rutas, valores URI, nombres de símbolos y fragmentos de código fuente son datos técnicos y no deben traducirse.

El valor `initialize.locale` de LSP es una preferencia BCP 47. El proceso conserva el catálogo seleccionado por el entorno cuando esa preferencia no es compatible. Las descripciones de espacios de nombres estándar sensibles a la configuración regional siguen la misma regla de respaldo. Los identificadores, tipos, miembros, firmas y claves de documentación de los catálogos de enlaces siguen siendo identificadores exactos; los catálogos de enlaces no son recursos traducidos.

## Páginas detalladas

- [Arquitectura y protocolos de herramientas](architecture-and-protocols.md)
- [Espacio de trabajo, LSP y DAP](workspace-and-debug.md)
- [Reglas de pruebas y extensión de herramientas](testing-and-extension.md)

## Sesión de depuración y superficie DAP

`VeroScriptDebugSession` es la superficie de depurador síncrona neutral al protocolo. `LoadSource` y `LoadFile` aceptan `FDebugLoadOptions`, incluidas las rutas de importación, definiciones, superposiciones de código fuente, un `IHostBindingCatalog` opcional, importaciones implícitas y las políticas de importación circular y acceso a nivel de proyecto. Los puntos de interrupción se identifican mediante una etiqueta de archivo y una línea basada en uno, con una condición opcional.

La sesión expone modos de ejecución, el backend de ejecución solicitado, la profundidad máxima de llamadas, la política JIT y la última instantánea de `FJitStats`. Mientras está detenida, los hosts pueden inspeccionar valores `FDebugStackFrame` y `FDebugVariable`, evaluar expresiones y escribir variables locales o hijos. `FDebugRunResult` mantiene la salida tipo stdout y la salida de error separadas de los diagnósticos estructurados; el éxito y el código de salida del script son independientes.

`VeroScriptDapAdapter` es un adaptador en proceso con formato DAP. No es propietario de la codificación JSON, el entramado de mensajes ni el transporte. El ciclo de vida es `Initialize` -> `Launch` o `Attach` -> `SetBreakpoints` -> `ConfigurationDone`. Esta última se ejecuta de forma síncrona y emite la secuencia de eventos stopped, output, exited y terminated a través del controlador de eventos. Las llamadas para continuar, avanzar paso a paso, pila, ámbitos, variables, evaluar y establecer variables son válidas desde una devolución de llamada de evento stopped. `Attach` utiliza la misma semántica de carga que `Launch`; no es una conexión a una VM en mitad de la ejecución, y un depurador conectado fuerza el backend efectivo a `Vm`.

Los enlaces activos en proceso se proporcionan mediante `FDapLaunchArgs::Bindings`. Un proceso externo al host utiliza datos de catálogo en lugar de tomar prestado ese puntero. Las capacidades y los nombres de eventos DAP se copian exactamente de `FDapCapabilities` y `EDapEventKind`; no se localizan.

## Fuente de verdad

Cuando cambie el comportamiento, actualice conjuntamente el encabezado público relevante en `Public/`, la implementación correspondiente en `Private/`, las pruebas focalizadas de características/LSP/DAP y estas páginas técnicas. Revise las formas de resultados, coordenadas de código fuente, versiones de documentos, invalidación del espacio de trabajo, capacidades de protocolo, diagnósticos, localización, cancelación e integración del depurador en cada cambio de contrato público.

<!-- docs-navigation -->

---

[Documentación para desarrolladores](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/es-ES/index.md)

Idioma: [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
