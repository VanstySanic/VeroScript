# Reglas de pruebas y extensión de herramientas

Esta página registra las reglas de compatibilidad para extender la capa de herramientas.

## Cobertura de características y protocolos

Cada característica pública necesita una prueba a nivel de resultado. Una característica que cruza un límite LSP o DAP también necesita cobertura de serialización y transporte. La superficie actual de pruebas LSP incluye entramado, correlación JSON-RPC, entrada malformada, inicialización, notificaciones de ciclo de vida, sincronización incremental, versiones de documentos, cancelación, diagnósticos, configuración, autocompletado, implementaciones generadas de miembros sobrescritos e interfaces, información flotante, navegación, símbolos, tokens semánticos, ayuda de firma, referencias, resaltados, renombrado, formateo, símbolos del espacio de trabajo, cierre, salida y errores de métodos no compatibles. La cobertura de autocompletado incluye clasificación por coincidencia textual, `sortText` y la regla conservadora de `preselect`. La cobertura de tokens semánticos incluye rangos de respaldo del analizador léxico, recuperación de búferes incompletos, palabras de tipos primitivos como `keyword` y palabras de tipos contenedor como `type`. Las pruebas de autocompletado también cubren la agrupación de sobrecargas por nombre visible y la generación de esqueletos de métodos compilables. Las pruebas de tipos integrados también cubren la información flotante localizada, la ausencia de definición en código fuente y el rechazo del renombrado.

La cobertura de autocompletado cualificado también debe demostrar que el `Label` y el `InsertText` de la hoja mantienen el contrato de inserción, que `LabelDescription` se serializa como `labelDetails.description` y que el `$valencePresentation` opcional tiene rangos de visualización UTF-16 correctos sin alterar el filtrado ni la ordenación.

La cobertura de segmentos de espacio de nombres debe verificar por separado que el autocompletado de expresiones/sentencias añade `::` solo cuando el rango de reemplazo no va seguido de un separador, y que los destinos de `using namespace` insertan únicamente el nombre de la hoja.

Las pruebas de espacio de trabajo cubren superposiciones, análisis de archivos importados, rutas de importación, definiciones y macros predefinidas, importaciones circulares, acceso a nivel de proyecto, catálogos de enlaces ordenados, definiciones de catálogo duplicadas, recarga de catálogos y limpieza de diagnósticos obsoletos. Las pruebas de localización verifican la paridad de claves de catálogo y marcadores de posición, el comportamiento de respaldo, los identificadores de diagnóstico estables, el texto de visualización localizado de los tipos integrados y la preservación de identificadores de protocolo y lenguaje no traducibles. La cobertura de localización también comprueba las descripciones generadas de autocompletado y los títulos de `refactor.rewrite`, incluidos sus marcadores de posición de firma.

Las pruebas deben descubrir los directorios de catálogos disponibles en tiempo de ejecución. No deben asumir un número fijo de configuraciones regionales.

## Límite de extensión

Añada primero la semántica del lenguaje al núcleo. Las herramientas deben consumir únicamente las API públicas de código fuente, AST, diagnósticos, metadatos de módulos y depurador. Una consulta de herramientas no debe omitir este límite para inspeccionar el estado privado del compilador o de la VM.

Para una nueva característica, actualice estos contratos conjuntamente:

1. tipos públicos de resultados y opciones, incluida la semántica de código fuente, rango, versión y fallo;
2. el servicio directo y su comportamiento en el espacio de trabajo;
3. serialización de protocolo y anuncio de capacidades, solo cuando el comportamiento sea seguro y completo;
4. localización solo para prosa genuinamente orientada al usuario; y
5. pruebas focalizadas de características, localización y transporte.

La superficie de capacidades LSP debe coincidir con los controladores seguros reales. Las operaciones no compatibles no deben describirse como disponibles, y un controlador no debe fabricar una edición ni una ubicación. El servidor actual anuncia resolución de autocompletado, definición de tipo, implementación, rangos de selección, enlaces de documento, tokens semánticos completos y delta, y formateo de documento, rango y al escribir. Sus tipos de acciones de código anunciados son `source.formatDocument`, `source.organizeImports` y `refactor.rewrite`; la organización de importaciones aparece cuando las importaciones duplicadas exactas se pueden eliminar de forma segura, mientras que las acciones de reescritura generan implementaciones elegibles de métodos heredados o de interfaz en una posición de cursor vacía dentro del cuerpo de un tipo. El formateo de rango expande una selección a líneas físicas completas y devuelve el rango de reemplazo real.

## Comportamiento ante fallos y recuperación

Los documentos malformados, la entrada incompleta, las solicitudes no válidas, la cancelación, las definiciones de catálogo duplicadas, las configuraciones regionales no compatibles y el estado obsoleto del espacio de trabajo son estados esperados. La recuperación debe mantener el host receptivo sin fabricar declaraciones, rangos, diagnósticos ni ediciones.

Un resultado de característica vacío es diferente de un fallo de protocolo o transporte. Un diagnóstico del lenguaje es diferente de un error de entramado o una solicitud JSON-RPC no válida. Preserve estas distinciones a través del servicio directo, el adaptador y el host.

Cuando la versión de un documento no sea más reciente que la versión rastreada, ignore el cambio. Cuando un documento quede limpio, publique una lista vacía de diagnósticos. Cuando un archivo importado desaparezca de un nuevo resultado de análisis, borre sus diagnósticos anteriores. Estos son requisitos de corrección.

## Lista de comprobación de revisión

Antes de publicar un cambio en las herramientas, confirme que:

- los encabezados públicos y las implementaciones coinciden en las formas de resultados y opciones;
- todos los rangos de código fuente y ediciones utilizan los contratos de coordenadas compartidos;
- se preservan la identidad del documento, el ciclo de vida de la superposición y las comprobaciones de versión;
- están cubiertos los diagnósticos importados y la limpieza de resultados obsoletos;
- cada capacidad anunciada tiene un controlador y una prueba reales;
- los mensajes localizados tienen cobertura y marcadores de posición sin cambios;
- la clasificación de autocompletado y el `sortText` de LSP coinciden, mientras que `preselect` nunca se fuerza para coincidencias empatadas o débiles;
- el texto flotante de tipos integrados tiene claves de catálogo en cada configuración regional, mientras que su identificador de tipo, la ausencia de definición y el rechazo de renombrado permanecen invariantes;
- las leyendas de tokens semánticos y los rangos de recuperación del analizador léxico están documentados y probados;
- los tokens de protocolo, identificadores, rutas y fragmentos de código fuente permanecen exactos; y
- las páginas correspondientes de Tooling y LSP orientadas al usuario describen el contrato.

## Cobertura de depuración y DAP

Las pruebas de depuración deben cubrir la carga de código fuente y archivos, superposiciones, puntos de interrupción condicionales, motivos de detención de entrada y paso a paso, salida frente a salida de error y la independencia del éxito respecto al código de salida del script. También deben cubrir variables locales, hijos, evaluación de expresiones, escrituras en variables locales/hijos, límites de profundidad de llamadas, instantáneas de política JIT y la regla de que una conexión de depurador selecciona `Vm`.

Las pruebas de puntos de interrupción deben cubrir ubicaciones de pausa en declaraciones/inicializadores multilínea, mapas de líneas del preprocesador, fallos inactivos y fuera de rango, importaciones que comparten un nombre base y la ausencia de coste en el presupuesto de instrucciones para los marcadores de pausa del compilador.

Las pruebas del adaptador DAP deben verificar el ciclo de vida de inicialización, lanzamiento/conexión, puntos de interrupción, finalización de configuración, detención, salida, finalización, terminación y desconexión. Los métodos de solicitud que solo son legales desde una devolución de llamada de detención deben probarse desde esa devolución de llamada. Durante una ejecución local, una desconexión reanuda la ejecución si está detenida. Cuando finaliza la ejecución, `ConfigurationDone` limpia la sesión antes de regresar. Los punteros de enlaces activos y los datos de catálogo serializados requieren pruebas separadas en proceso y fuera de proceso. También deben cubrir puntos de interrupción pendientes previos al lanzamiento, ID de DAP estables, líneas verificadas reubicadas, mensajes localizados de no verificación y eventos `breakpoint` posteriores a la carga con `reason: "changed"`.

Los nuevos adaptadores de protocolo deben consumir `VeroScriptDebugSession` y `VeroScriptDapAdapter` en lugar de duplicar la compilación, la inspección de la VM, la resolución de puntos de interrupción o la lógica de ciclo de vida de valores. Las pruebas de transporte deben verificar por separado JSON/entramado y no deben cambiar el contrato en proceso con formato DAP. La cobertura TCP ejercita adicionalmente el enlace IPv4, `Port == 0` y `OnListening`, `MaxSessions` secuencial, mapeo de terminación limpia y comportamiento de desconexión de clientes. La cobertura de solicitudes DAP incluye metadatos de inicialización, selección de configuración regional, argumentos de script, raíces de biblioteca estándar, directorio de trabajo, entorno acotado, entrada inicial y validación de límites de colecciones.

<!-- docs-navigation -->

---

[Documentación para desarrolladores](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/es-ES/index.md)

Idioma: [en-US](../en-US/testing-and-extension.md) · [de-DE](../de-DE/testing-and-extension.md) · [es-ES](testing-and-extension.md) · [fr-FR](../fr-FR/testing-and-extension.md) · [it-IT](../it-IT/testing-and-extension.md) · [ja-JP](../ja-JP/testing-and-extension.md) · [ko-KR](../ko-KR/testing-and-extension.md) · [pt-BR](../pt-BR/testing-and-extension.md) · [ru-RU](../ru-RU/testing-and-extension.md) · [zh-CN](../zh-CN/testing-and-extension.md) · [zh-TW](../zh-TW/testing-and-extension.md)
