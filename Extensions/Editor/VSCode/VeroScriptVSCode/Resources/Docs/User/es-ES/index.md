# VeroScript para VS Code

En una ventana de escritorio local de confianza de VS Code 1.148.0 sin ninguna carpeta ni terminal abierta, **Run File** y **Check File** te piden abrir la carpeta del script si el directorio de trabajo de la tarea difiere de tu directorio personal. Elige **Open Script Folder**, vuelve a abrir el script en la nueva ventana y reintenta el comando. Con un terminal ya abierto, VS Code decide si puede reutilizarlo. Si VS Code sigue negándose a iniciar un terminal nuevo, abre la carpeta del script y vuelve a intentarlo. La conexión a dominio no utiliza un terminal.

## Inicio rápido

Instala el VSIX local en VS Code de escritorio 1.106.0+. Extrae un Runtime coincidente para el host de extensión, ejecuta **VeroScript: Select Runtime** y selecciona la raíz que contiene los tres programas, stdlib y localization.

Cuando la ruta del Runtime no está establecida, la extensión usa la primera instalación completa en PATH que informe la versión de la extensión. Run, Check, LSP, Debug y el complemento GUI comparten esta selección. Un Runtime no disponible o incompatible se informa con su ruta y versión detectada cuando está disponible. Usa **Select Runtime** para elegir una instalación coincidente; el ajuste existente permanece intacto hasta que la selección tenga éxito.

Guarda un archivo .vs y usa **Run File**, **Check File** o **Debug File**. El coloreado básico y los fragmentos funcionan sin Runtime. Las sesiones WSL/SSH/contenedor necesitan un Runtime dentro de ese host.

## Configuración del proyecto

Un espacio de trabajo de confianza puede seleccionar un servidor de lenguaje stdio proporcionado por el host mediante `veroscript.lsp.executablePath`. La ruta del ejecutable usa las reglas compartidas de rutas siguientes. `veroscript.lsp.arguments` pasa cada elemento de la matriz como un argumento literal, incluidos espacios o una cadena vacía. Este modo conserva los valores predeterminados de compilación del host para los ajustes que dejes sin establecer. Una ruta de ejecutable vacía selecciona el servidor de lenguaje del Runtime. Los cambios en el ejecutable o sus argumentos reinician el servidor de lenguaje. El servidor personalizado hereda el entorno del host de extensión y dispone de diez segundos para inicializarse. Al usar el servidor del Runtime, la extensión envía valores de tiempo de espera solo para los ajustes que configures explícitamente. Un servidor personalizado recibe un presupuesto predeterminado de 2000 ms por solicitud y 5000 ms para análisis, salvo que los anules.

Aceptar un autocompletado de espacio de nombres abre sus miembros, incluidos espacios de nombres anidados, salvo que editor.suggestOnTriggerCharacters esté deshabilitado. VeroScript establece editor.wordBasedSuggestions en off de forma predeterminada; anúlalo en la configuración `[veroscript]` para habilitar palabras textuales. Las plantillas integradas coinciden con los prefijos escritos y usan comprobaciones léxicas conservadoras: importaciones y puntos de entrada en el ámbito de archivo, declaraciones en ámbitos de declaración admitidos y bucles en fronteras de sentencias. Las plantillas se suprimen en comentarios, cadenas y expresiones sin terminar; los fragmentos de usuario siguen gestionados por VS Code. Los campos nativos de filtrado y ordenación se conservan, mientras VS Code también empareja el prefijo escrito.

Las firmas en hover usan bloques de código VeroScript y separan sobrecargas, descripciones y ubicaciones de definición. Los detalles de autocompletado resueltos evitan firmas duplicadas y conservan documentación, enlaces y ejemplos. Los colores siguen el tema de VS Code; los parámetros activos en la ayuda de firmas siguen controlados por el servidor nativo.

Configura veroscript.importPaths, implicitImportPaths, defines, predefinedMacros y bindingCatalogPaths en la configuración de VS Code. Las rutas relativas usan la raíz del espacio de trabajo propietario o el directorio fuente. Los ajustes compartidos aceptan workspaceFolder y variables de entorno; el programa de tarea también acepta el archivo actual. Los contextos de variables ausentes informan errores.

Cada raíz, incluidas las raíces anidadas, es propietaria de un servidor de lenguaje independiente. Los archivos externos tienen contextos independientes. Usa **Show Output** para ver errores y **Restart Language Server** tras sustituir binarios del Runtime.

Los archivos no guardados en directorios configurados de importación/stdlib y las importaciones implícitas explícitas se sincronizan con los servidores que hacen referencia a ellos, con proveedores del editor y diagnósticos propiedad de su contexto original. El Runtime actualiza los diagnósticos para el archivo editado; un archivo diferente que lo referencia actualiza sus diagnósticos al volver a analizarse, por ejemplo tras editarlo o guardarlo.

## Ejecutar y depurar

Los comandos de ejecución y comprobación ofrecen guardar las fuentes abiertas participantes antes de iniciar. Las tareas directas obedecen task.saveBeforeRun. Las tareas usan ejecución nativa de procesos y devuelven los códigos de salida reales. Las matrices y env de tarea sustituyen valores heredados.

F5 lanza DAP nativo de VM; usa stopOnEntry, args e input según sea necesario. La Consola de depuración evalúa expresiones. Usa Run File para ejecutar sin depurar. La entrada estándar inicial se suministra mediante input; la entrada estándar interactiva está disponible mediante tareas de ejecución normales.

La conexión en modo programa usa program, host y port para un host DAP TCP existente. No requiere Runtime local ni inyecta ajustes de lanzamiento, cwd ni env. Carga un programa en el host en lugar de conectarse a una VM/PID en ejecución. Las rutas deben ser válidas en ambos lados. No se admiten puntos de interrupción de función/excepción/registro/conteo de impactos, ejecución inversa, inlay hints ni CodeLens.

Usa **VeroScript: Attach to Host** desde la Paleta de comandos o el menú del Explorador de un archivo .vs. Usa el script guardado seleccionado/activo, o ofrece un selector de archivos, y después solicita dirección y puerto (127.0.0.1:4711 por defecto). Cancelar cualquiera de las entradas no inicia ninguna sesión. Comprueba si hay fuentes participantes sin guardar y se detiene al entrar. Introduce direcciones IPv6 sin corchetes. La generación de configuración con F5 y el autocompletado de launch.json también ofrecen una plantilla de conexión; guarda una configuración para archivos de entrada fijos, argumentos u opciones explícitas de compilación.

Conéctate a un punto de conexión DAP TCP compatible proporcionado por la aplicación host. Usa sus `bindingCatalogPaths`, importaciones, macros y versión de biblioteca estándar coincidentes para la edición. Los metadatos de símbolos no hacen ejecutables las API del host en un Runtime local. Establece anulaciones explícitas de compilación en `launch.json` cuando sea necesario y guarda por tu cuenta las dependencias fuera de las rutas configuradas de fuente/importación. Las direcciones se resuelven en el host de extensión, incluidas las sesiones remotas. Usa el depurador nativo para código nativo; este complemento depura scripts.

### Depurar un programa de host preparado

Elige **VeroScript: Launch Prepared Program** o **VeroScript: Attach to Prepared Program** al añadir una configuración a `launch.json`. Usa `host`, `port`, `ownerId` y `programId` del punto de conexión DAP preparado. Copia ambos ID exactamente. Usa `request: "launch"` con `launchMode: "prepared"` para iniciar la entrada preparada, o `request: "attach"` con `attachMode: "program"` para depurar el programa seleccionado.

El punto de conexión debe anunciar la capacidad seleccionada. Proporciona el programa, entrada, argumentos, rutas y ajustes de ejecución. Estas configuraciones no necesitan Runtime local ni archivo de entrada. Desconectar libera el depurador y deja el programa host bajo control del host.

### Conexión a dominio activo

Usa **VeroScript: Attach to Domain** o la plantilla de dominio de launch.json. Establece request en attach y attachMode en domain, con host/port y un domainId esperado opcional. Un domainId vacío u omitido usa el dominio del punto de conexión. No se requiere archivo abierto ni Runtime local. Este modo no guarda, carga ni reinicia scripts y rechaza program, anulaciones de compilación/ejecución y debugServer. Las llamadas del host pueden finalizar y volver a iniciarse en una misma conexión. Cuando el host finaliza la sesión de depuración, el complemento completa la desconexión sin solicitar la cancelación del script.

El punto de conexión del host debe admitir conexión a dominio activo; en caso contrario la conexión falla sin cargar un programa. El plazo inicial de conexión e inicialización es de 10 segundos. Comprueba la identidad del host/dominio y las revisiones de fuente/enlaces en la salida. Las revisiones son opacas: compara tus fuentes y metadatos de API manualmente, ya que no hay comparación automática ni sincronización LSP. La desconexión deja la ejecución y la cancelación bajo control del host. La pérdida de conexión finaliza la sesión de depuración sin reconexión automática. La conexión a dominio no puede asumir una VM que ya esté ejecutando código JIT.

La pausa, la ejecución paso a paso, la evaluación de expresiones, los puntos de interrupción condicionales y la edición de variables dependen de las funciones admitidas por el host. Las solicitudes no compatibles informan un error. Los puntos de interrupción ordinarios siguen disponibles. Stop/disconnect finaliza la conexión de depuración; pide a la aplicación host que cancele la ejecución del script cuando sea necesario.

## Módulo JIT opcional

El Runtime y los backends JIT se distribuyen por separado. veroscript.run.jitBackendPath fija opcionalmente un archivo o directorio de biblioteca compatible para ejecuciones normales. Dejarlo vacío omite la anulación de ruta de CLI y hereda la selección del entorno de módulos: una elección de backend sin establecer usa auto por defecto. Si JIT está deshabilitado o no existe ningún candidato automático utilizable, mixed usa VM y jit forzado falla antes de la ejecución. Un jitBackendPath de tarea anula el ajuste; vacío lo limpia. Las rutas relativas de módulo usan el directorio del espacio de trabajo/fuente propietario, independientemente de cwd, y admiten variables de ruta de ejecución. Check, LSP y la depuración local de VM no cargan este módulo; launch/attach rechazan jitBackendPath. Un dominio activo usa la selección de backend de su host. Se aplican el descubrimiento nativo de directorios y las comprobaciones de ABI; jitCapability de LSP/DAP describe el contrato de servicio del núcleo, no un backend instalado.

## Tipos de memoria e inspección de depuración

Con un Runtime compatible, las herramientas nativas proporcionan autocompletado, hover y ayuda de firmas para tipos de `std::memory` y llamadas genéricas. La vista Variables expande hijos de inspección para búferes y vistas. Estos hijos son de solo lectura y sus referencias expiran tras reanudar o avanzar paso a paso. Los metadatos de memoria del host se reenvían sin cambios; no se admiten solicitudes arbitrarias de lectura/escritura de memoria ni un editor de memoria dedicado.

## Herramientas actuales del lenguaje y fuentes de módulo

Las cadenas sin procesar `r"..."` pueden abarcar varias líneas; las barras invertidas son literales y la primera comilla siguiente cierra la cadena. El coloreado y el filtrado de plantillas siguen estas reglas sin Runtime. Los cambios en bibliotecas `.vslib`, incluidas extensiones en mayúsculas, se reenvían al servidor de lenguaje.

Cuando el servidor anuncia un entorno de módulos y su método de código fuente, la navegación abre documentos `veroscript-module:` como instantáneas de código fuente de solo lectura. Las rutas nativas idénticas en distintos espacios de trabajo permanecen separadas. Si el servidor se reinicia o cambia su instantánea de compilación, vuelve a navegar desde el archivo fuente propietario; las vistas antiguas conservan su texto anterior. Estas vistas proporcionan visualización de código fuente y coloreado sintáctico; no habilitan edición ni añaden consultas de lenguaje dentro de la instantánea.

El servidor de lenguaje del Runtime coincidente descubre el entorno de paquetes instalado para cada script. Abre la carpeta que contiene `veroscript-project.json` e instala y habilita los paquetes que declara el proyecto. Para analizar contra un entorno seleccionado explícitamente, establece `veroscript.lsp.environmentPath` en su directorio. Los cambios en paquetes actualizan el análisis y el servidor de lenguaje informa los errores de paquetes en **VeroScript: Show Output**. El análisis lee el entorno instalado y nunca instala paquetes. Los procesadores nativos específicos de aplicación y las capacidades DAP del host siguen dependiendo del host. `bindingCatalogPaths` proporciona metadatos de declaración adicionales.

Los nombres de anotaciones siguen la definición del host o la política `caseSensitive` del catálogo; solo la coincidencia ASCII de nombres puede ignorar mayúsculas y minúsculas. El complemento conserva los nombres canónicos y las etiquetas nativas de parámetros de firma, mientras que los nombres de argumentos siguen distinguiendo mayúsculas de minúsculas. Actualizar un archivo `bindingCatalogPaths` existente recarga sus metadatos sin reiniciar el servidor. Organize Imports aplica las ediciones precisas del servidor y conserva comentarios, cadenas sin procesar, ramas inactivas y finales de línea existentes.

## Disposición de llaves y hover de tipos

Dentro de una declaración o bloque de control vacío, Enter mueve una llave de apertura en línea a su propia línea y sangra el cursor. Esto también funciona al escribir `void a{}`. Las llaves existentes en líneas separadas, comentarios, cadenas e inicializadores ambiguos usan el Enter ordinario. Se conservan la sangría de VS Code, los finales de línea, deshacer y múltiples cursores coincidentes; los contextos de cursores mixtos usan el Enter ordinario. Las sugerencias, fragmentos y sugerencias en línea mantienen sus enlaces de Enter. Deshabilita `veroscript.bracesOnNewLine` para conservar el Enter ordinario en todas partes. Este comportamiento local de edición no necesita Runtime y no cambia la política de formateo de documentos. El hover de tipos integrados combina la categoría localizada y el nombre del tipo en un único título, preservando la descripción.

El interruptor está activado por defecto y puede cambiarse en la configuración de Usuario o Espacio de trabajo. Los encabezados continuados y las líneas de inicializador de constructor usan el Enter ordinario para preservar su sangría de declaración.

Los archivos de VeroScript proporcionan un icono V compacto para temas claros y oscuros en pestañas y el Explorador. El tema de iconos de archivo seleccionado controla su visibilidad y puede proporcionar su propio icono; la extensión no cambia tu tema.

Los tipos integrados primitivos y contenedores (como int y array) usan el mismo encabezado compacto de tipo. La documentación de autocompletado renderiza descripciones y metadatos integrados como prosa; las declaraciones reales conservan bloques de código VeroScript. Se conservan alias fuente, sobrecargas, enlaces y ejemplos.

Las plantillas integradas permanecen ocultas a lo largo de directivas de preprocesador y comentarios de línea continuados con barra invertida, y se reanudan después de terminar. Los comentarios de línea continuados también conservan el coloreado de comentarios y el comportamiento ordinario de Enter.

Con herramientas de lenguaje compatibles, el autocompletado en el cuerpo de una clase o estructura ofrece implementaciones elegibles de métodos virtuales heredados y miembros de interfaz. En un punto de inserción en blanco, refactor.rewrite ofrece la acción de implementación correspondiente. La extensión conserva firmas nativas, sustituciones genéricas, rangos de inserción y cuerpos editables de fragmentos; el servidor filtra los miembros ya implementados, finales e inaccesibles.

La navegación de reexportaciones también conserva destinos de dependencias transitivas y abre el código fuente de módulo de solo lectura proporcionado por el servidor propietario.

## Valores y edición de variables

Con un Runtime o host compatible, VS Code usa el `presentationHint.attributes` de DAP de cada variable para mostrar valores de solo lectura, incluidos hijos de inspección inmutables de `variant`, cargas útiles anidadas y resultados de relojes. La extensión conserva estas sugerencias independientemente de la capacidad de edición de variables de la sesión. El depurador nativo aplica las escrituras; la extensión no infiere una sugerencia omitida.

Los tipos numéricos exactos como `std::bigint`, `std::rational` y `std::numeric::rounding_mode` conservan sus nombres nativos en los resultados del servicio de lenguaje. Los valores del depurador siguen siendo cadenas de visualización nativas, sin conversión a números de JavaScript. Usa un Runtime coincidente y su biblioteca estándar para las API disponibles.

## Complemento GUI

Instala la [extensión opcional VeroScript GUI](../../../../../VeroScriptGuiVSCode/Resources/Docs/User/es-ES/index.md) junto con esta extensión para editar `.vswml`/`.vswcss` y ejecutar tareas nativas explícitas de comprobación/compilación/vista previa. Depende de la API 1 de herramientas de esta extensión. Instala juntas compilaciones locales coincidentes. El Runtime/proveedores habilitados para GUI son independientes; esta extensión sigue siendo propietaria de `.vs`, LSP y DAP.

Conserva completo el directorio extraído del Runtime, incluido el módulo intérprete `Vm/` incluido y sus dependencias. CLI, LSP y DAP usan el ensamblado VM predeterminado del Runtime; seleccionar `run.backend: "vm"` elige una política de ejecución. Mueve o actualiza juntos los archivos coincidentes del Runtime y luego reinicia el servidor de lenguaje.

Los comandos de ejecución, comprobación y depuración detectan y piden guardar los scripts de entrada modificados tras expandir variables de ruta, independientemente del `languageId` actual del editor (`TOOL-05`).

<!-- docs-navigation -->

---

[Documentación para usuarios](../../../../../../../../Resources/Docs/User/es-ES/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
