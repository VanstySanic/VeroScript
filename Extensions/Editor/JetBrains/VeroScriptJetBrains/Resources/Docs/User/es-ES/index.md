# VeroScript — JetBrains

## Instalación

Instala el ZIP del complemento mediante Settings → Plugins → Install Plugin from Disk. Usa el mismo ZIP para IntelliJ IDEA o Rider desde 2026.1.2 hasta la rama 2026.2. El IDE debe proporcionar compatibilidad con IntelliJ Platform LSP. Para edición, Run, Check y depuración local, extrae un Runtime coincidente y selecciona su raíz en Settings → Languages & Frameworks → VeroScript. La raíz contiene `veroscript`, `veroscript-lsp`, `veroscript-dap`, `stdlib/` y `localization/`. El Runtime personal del proyecto anula el predeterminado de la aplicación; cuando ambos están vacíos, la detección usa `PATH`. El coloreado básico funciona sin Runtime. Reinicia el servidor de lenguaje tras sustituir sus binarios.

La detección automática omite instalaciones anteriores o incompletas en `PATH` y usa el primer Runtime completo con la versión requerida. Un Runtime seleccionado explícitamente permanece configurado. Si su versión es incompatible, abre la configuración de VeroScript para elegir una instalación coincidente.

Conserva el Runtime extraído completo, incluido `Vm/` y sus bibliotecas nativas,
al actualizarlo o moverlo. Las herramientas proporcionan la VM predeterminada sin ajustes adicionales del IDE.

## Configuración

Las opciones semánticas del proyecto aceptan un objeto JSON validado. Los campos admitidos son `importPaths`, `implicitImportPaths`, `stdlibPath` o `stdlibSearchPaths`, `bindingCatalogPaths`, `defines`, `predefinedMacros`, `allowCircularImports`, `allowProjectWideAccess`, `lspTraceAnalysis`, `lspRequestTimeoutMs`, `lspAnalysisTimeoutMs`, `maxCompletionItems`, `maxWorkspaceSymbolResults`, `maxReferenceResults`, `maxWorkspaceFiles` y `maxWorkspaceFileBytes`. Los catálogos de enlaces describen símbolos; el host debe registrar callbacks ejecutables. La semántica compartida se almacena en `.idea/veroscript.xml`; las rutas del Runtime son personales. El idioma de las herramientas usa una etiqueta BCP 47; vacío sigue la configuración regional del IDE. Los recursos de interfaz cubren todos los idiomas de documentación.

## Edición

Cuando un comentario `//` termina en barra invertida inmediatamente antes de LF o CRLF, la siguiente línea física sigue siendo un comentario. El resaltado local y el Enter de bloques vacíos siguen la misma regla, incluido VS en línea en marcado GUI. Los espacios o tabuladores tras la barra invertida impiden la continuación.

Hover separa la categoría del símbolo de su nombre; los tipos integrados primitivos y contenedores tienen un único encabezado de categoría. Los alias de tipo definidos en código fuente conservan su categoría y declaración. Las firmas, sobrecargas, documentación, ejemplos y ubicaciones de definición siguen procediendo del Runtime y conservan su contenido.

**Move opening braces of empty blocks to a new line on Enter** está habilitado de forma predeterminada en la configuración de VeroScript. Con el cursor dentro de una declaración o bloque de control vacío en la misma línea, Enter mueve la llave de apertura a su propia línea y coloca el cursor en una línea sangrada dentro. Los comentarios, cadenas, selecciones, múltiples cursores y encabezados ambiguos o continuados usan el Enter ordinario. Este ajuste no reinicia LSP; el formateo completo/por rango sigue usando el estilo del servidor.

Los diagnósticos siguen siendo resultados del Runtime. `void t(){}` es una función completa válida; `void t` está incompleta y requiere `()`. Los diagnósticos de edición se conservan y desaparecen cuando el servidor acepta el código fuente completado.

Abre el proyecto en tu IDE y selecciona el Runtime coincidente. Su servidor de lenguaje descubre paquetes instalados del proyecto, incluidas dependencias GUI. La navegación a un código fuente virtual de paquete abre una instantánea de solo lectura. Si el paquete cambia o el servidor de lenguaje se reinicia, vuelve a navegar desde el código fuente del proyecto.

## Rutas

Las rutas del proyecto usan la raíz del proyecto. El directorio de trabajo usa esa raíz; las rutas de programa, entrada y anulaciones de ejecución, incluido JIT, usan el directorio de trabajo resuelto. Las rutas heredadas del proyecto conservan su base original. `$PROJECT_DIR$` identifica siempre la raíz del proyecto. Las opciones de ejecución omitidas heredan la configuración del proyecto; las listas explícitas, incluidas las listas vacías, las sustituyen para el lanzamiento. Las anulaciones de ejecución no cambian la configuración de LSP.

## Ejecutar y comprobar

Haz clic derecho en un archivo `.vs` guardado o crea una configuración de ejecución de VeroScript. Cualquier código fuente puede ser un punto de entrada, incluidas sentencias de nivel superior sin `main`. El modo `run` ejecuta; `check` compila sin argumentos de programa; `attach` conecta usando Debug. Los argumentos usan el entrecomillado estándar del IDE (`""` es un argumento vacío); el entorno es un objeto JSON de cadenas. La entrada normal se transmite como bytes; la entrada de depuración es texto UTF-8 preparado. Las operaciones locales guardan primero los documentos. Current File usa el ajuste propio de la barra de herramientas de Rider; habilita `run.current.file.item.in.run.configurations.combobox` en Registry si está oculto.

Las acciones contextuales aceptan archivos locales guardados y seleccionan Run/Check independientemente de una
plantilla de conexión. Check limpia argumentos de script, entrada y rutas JIT heredados;
se conservan las opciones compatibles de directorio de trabajo, entorno y compilador.

Con la herencia del entorno padre deshabilitada en Linux o macOS, establece un `XDG_CACHE_HOME` o `HOME` absoluto en el entorno de la configuración si el Runtime requiere un directorio de caché de paquetes.

## Depuración local y JIT

Run ordinario ofrece `vm`, `mixed` y `jit`. El campo de archivo/directorio JIT fija opcionalmente un módulo compatible. Dejarlo vacío omite la anulación de ruta de CLI y hereda la selección del entorno de módulos: una elección de backend sin establecer usa auto de forma predeterminada. Si JIT está deshabilitado o no existe ningún candidato automático utilizable, mixed usa VM y jit forzado falla antes de la ejecución. Check y Debug local no usan módulo JIT; attach requiere una ruta de módulo vacía. Debug siempre usa VM. La pausa de entrada es `inherit`/`true`/`false`; profundidad 0 conserva los valores predeterminados. El presupuesto de inicio es de 1 a 3600 segundos, 30 por defecto. Debug admite puntos de interrupción de línea/condicionales, pausa, ejecución paso a paso, pila/ámbitos, variables paginadas, evaluación y asignación. Los marcos expiran al reanudar. El hover automático evalúa únicamente rutas de nombres; usa la evaluación explícita para otras expresiones. Las ediciones de puntos de interrupción en modo programa durante la ejecución esperan a la siguiente pausa.

Las variables se muestran en lotes de como máximo 100 hijos. La expansión también funciona con hosts que proporcionan listas completas sin conteo de hijos. Continuar la ejecución invalida las páginas pendientes.

Las variables marcadas como de solo lectura por el depurador no ofrecen edición. La edición de otras variables sigue dependiendo de las capacidades del host y del contexto de depuración.

## Conexión a programa

Program attach conecta a un host DAP TCP, no a un PID arbitrario ni a una VM en ejecución. Inicia un host con `veroscript --debug --dap-port=4711 script.vs`; selecciona attach/program, dirección y puerto. Un programa vacío hereda la entrada del host. Deja vacíos directorio de trabajo, entrada y entorno; el host elige backend y profundidad. Solo se envían anulaciones semánticas explícitas. Los argumentos no vacíos anulan; la opción override-empty limpia los argumentos del host. Algunas listas semánticas vacías heredan valores predeterminados del host y no pueden limpiarlos.

La conexión a programa y a dominio recorta los espacios en blanco circundantes del host y rechaza espacios en blanco incrustados o caracteres de control.

## Conexión a dominio

Domain attach selecciona attach/domain y un ID de dominio esperado opcional. No se requiere Runtime local ni archivo actual. Deja vacías las anulaciones de lanzamiento: entorno `{}`, entrada `inherit`, profundidad 0, backend mixed y herencia de entorno padre habilitada. El punto de conexión debe anunciar `veroscriptSupportsDomainAttach`; los puntos de conexión no compatibles fallan sin cargar un programa. Esta conexión abarca llamadas sucesivas del host. Las capacidades del host gobiernan pausa, ejecución paso a paso, evaluación, condiciones y asignación. La identidad y las revisiones aparecen en la consola; las revisiones son opacas, sin comparación de código fuente ni sincronización automática con LSP. Las rutas físicas de código fuente deben ser accesibles localmente; no se proporciona mapeo de rutas. Las referencias de código fuente del adaptador se muestran como instantáneas de solo lectura. El presupuesto de conexión TCP es de 5 segundos y la inicialización de 10 segundos; domain attach usa el presupuesto de inicio. La desconexión envía `terminateDebuggee=false`; la cancelación y la propiedad del proceso permanecen en el host. La pérdida de conexión finaliza la sesión sin reconexión.

## Solución de problemas

Usa el estado del servicio de lenguaje, la consola de depuración y los registros del IDE para diagnosticar fallos. Instala juntas las herramientas del Runtime coincidentes. Usa un proyecto local en IntelliJ IDEA o Rider con herramientas del Runtime coincidentes. Las comprobaciones de compatibilidad del complemento, las pruebas nativas de transporte del Runtime y la depuración de hosts de aplicación son comprobaciones independientes. Remote Development y lanzar WSL desde Windows requieren validación por separado.

```json
{"importPaths":["src"],"defines":["FEATURE=1"],"bindingCatalogPaths":["bindings/catalog.json"]}
```

[LSP](../../../../../../../../VeroScriptTooling/Resources/Docs/User/es-ES/lsp.md)

[DAP](../../../../../../../../VeroScriptTooling/Resources/Docs/User/es-ES/debugging.md)

## Memoria gestionada

Con herramientas actuales coincidentes del Runtime, el autocompletado, hover y coloreado semántico de `std::memory` proceden de LSP. En una sesión de depuración pausada, expande un búfer o vista en Variables o Watches para inspeccionar `[byte_length]`, el `[object_id]` del búfer y las direcciones disponibles. Las entradas de inspección son de solo lectura; las direcciones son observaciones temporales. El complemento no proporciona lecturas ni escrituras arbitrarias de memoria. Las referencias de variables expiran al reanudar; vuelve a expandir la detención actual.

[std::memory](../../../../../../../../VeroScript/Resources/Docs/User/es-ES/standard-library/memory.md)

## Extensiones de compilación y fuentes generadas

Las herramientas actuales admiten macros públicas (`#export define`, `export import`) y extensiones de compilación de código fuente (`import compiler "extension.vs";`). Usa herramientas CLI/LSP/DAP coincidentes y las mismas rutas de importación. Los métodos generados y los módulos virtuales con un `sourceReference` de DAP se abren como instantáneas de depuración de solo lectura. Estas instantáneas no son fuentes de proyecto: Run, Check, puntos de interrupción y sincronización LSP están deshabilitados para ellas. Un fallo al recuperar código fuente se informa sin finalizar la sesión pausada. Los registros nativos de procesamiento del host y los entornos de módulos siguen siendo configuración del host; el complemento no los expone como campos JSON semánticos adicionales.

## Depuración de host preparado

Selecciona `preparedLaunch` o `preparedProgramAttach` y usa **Debug**. Introduce la dirección/puerto DAP del host y el `ownerId` y `programId` exactos proporcionados por el host. Estos ID opacos se conservan, incluidos los espacios circundantes. No se requiere Runtime local ni archivo fuente. Mantén el modo de conexión `program`, ID de dominio vacío y las anulaciones de ejecución en sus valores predeterminados: programa, argumentos, directorio de trabajo, entrada y ruta JIT vacíos; entorno/semántica `{}`; entrada `inherit`, profundidad 0, backend mixed y herencia de entorno padre habilitada. El host elige código fuente, entrada, importaciones, entorno y ajustes de ejecución.

El punto de conexión debe anunciar explícitamente la capacidad booleana correspondiente: `veroscriptSupportsPreparedLaunch: true` o `veroscriptSupportsPreparedProgramAttach: true`. Otra capacidad no autoriza la operación. La falta de compatibilidad o una discrepancia de identidad falla sin recurrir a la carga ordinaria de programas. La cancelación y la desconexión conservan el host y el programa preparado (`terminateDebuggee=false`); la pérdida de conexión finaliza la sesión del IDE sin reconexión. Las capacidades de operación del host y el manejo de código fuente siguen la conexión a dominio. Las notificaciones de actividad de corrutinas no mueven el marco seleccionado ni sustituyen eventos ordinarios de detención/continuación.

<!-- docs-navigation -->

---

[Documentación para usuarios](../../../../../../../../Resources/Docs/User/es-ES/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
