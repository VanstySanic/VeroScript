# Depuración

El depurador de VeroScript utiliza el Debug Adapter Protocol (DAP) y ejecuta scripts a través de la VM. Las sesiones de depuración y recarga en caliente no utilizan la ruta de ejecución JIT.

## Modo de entrada/salida estándar

```powershell
veroscript --debug script.vs
```

Este modo transporta mensajes DAP a través de la entrada y salida estándar, lo cual resulta adecuado para un editor u otro cliente de depuración que inicia y gestiona el proceso.

## Iniciar un proyecto local con el adaptador independiente

<a id="standalone-local-launch"></a>

Ejecute `veroscript-dap` como adaptador de entrada/salida estándar y envíe `launch` con un archivo local en `program`. Con el soporte de paquetes habilitado, el adaptador descubre el proyecto a partir del directorio del archivo y carga sus paquetes instalados antes de iniciarlo. Instale las dependencias del proyecto con `veroscript install` antes de depurar. Si el proyecto declara dependencias y no tiene un entorno instalado, el inicio informa `environment-uninstalled`.

Las rutas de lanzamiento relativas usan `cwd`, luego `workspace` y finalmente el directorio de trabajo del proceso del adaptador. El adaptador puede heredar la selección de VM del entorno instalado cuando se omite `--vm-backend` o se establece en `auto`. El código fuente en línea sigue la ruta normal de lanzamiento de código fuente. TCP y `attach` de host utilizan su configuración de host existente.

## Modo TCP

```powershell
veroscript --debug --dap-port=4711 script.vs
veroscript --debug --dap-port=4711 --dap-bind=127.0.0.1 script.vs
```

`--dap-port` inicia un servicio DAP TCP en un puerto de `1` a `65535`. `--dap-bind` selecciona la dirección de enlace y tiene como valor predeterminado `127.0.0.1`. Enlace a una dirección distinta de loopback solo cuando un cliente externo realmente lo requiera.

Las sesiones de lanzamiento e inserción con F6 en el IDE también utilizan DAP; cuando una sesión se desconecta, el cliente puede elegir si terminar el programa depurado con `terminateDebuggee`.

## Ciclo de vida de la sesión y entradas de lanzamiento

Un cliente debe enviar `initialize` antes de `launch` o `attach`. El adaptador devuelve capacidades que incluyen `supportsTerminateRequest`, junto con metadatos de `name`, `version`, `platform` y `jitCapability`. El host de cable emite el evento `initialized` después de la respuesta `initialize`.

El adaptador informa actualmente estas capacidades DAP:

| Capacidad | Valor |
| --- | --- |
| `supportsConfigurationDoneRequest` | `true` |
| `supportsStepInRequest` | `true` |
| `supportsStepOutRequest` | `true` |
| `supportsStepBackRequest` | `false` |
| `supportsConditionalBreakpoints` | `true` |
| `supportsEvaluateRequest` | `true` |
| `supportsSetVariable` | `true` |
| `supportsTerminateRequest` | `true` (`clientProgram`) |

Para un host restringido, utilice el valor informado de `supportsTerminateRequest`. Refleja si el host permite la terminación del programa depurado.

`jitCapability` identifica el contrato de servicio JIT del núcleo (actualmente `backend-services`), no un backend nativo instalado o seleccionado.

La conexión de dominio utiliza `attachMode: "domain"` y `domainId` para conectar un tiempo de ejecución persistente preparado por el host a través de llamadas sucesivas de script. Los clientes deben exigir primero que `initialize.body.veroscriptSupportsDomainAttach` sea exactamente `true`; de lo contrario, rechace este modo sin recurrir a cargar un programa. `configurationDone` activa la conexión sin cargar ni iniciar scripts. Utilice la respuesta de conexión para las capacidades específicas del dominio. La desconexión predeterminada reanuda la ejecución en pausa según la política del host y deja vivo al host. Esto no puede tomar el control de una VM que ya esté ejecutando código JIT. Consulte el [contrato de dominio](../../../../../Extensions/Language/Cpp/Resources/Docs/User/es-ES/session-debugging.md).

Cuando el punto de conexión está en modo `clientProgram`, el flujo siguiente se aplica a `launch` y a `attach` en modo programa (`attachMode: "program"` u omitido). Ambos cargan un programa mediante el mismo cargador de depuración. `attach` es la solicitud utilizada cuando un IDE se conecta a un host de incrustación o TCP que posee enlaces activos; no se conecta a una VM que ya se está ejecutando. Tras establecer los puntos de interrupción, envíe `configurationDone` para iniciar la ejecución.

Los argumentos admitidos de `launch` y `attach` son:

| Campo | Significado |
| --- | --- |
| `program` | Ruta del script. El comando de depuración de la CLI puede proporcionarla como valor predeterminado. |
| `source` | Texto de código fuente en línea. Cuando no está vacío, tiene prioridad sobre `program`. |
| `fileLabel` | Etiqueta de visualización e identidad de código fuente para `source` en línea. |
| `workspace` | Directorio base para rutas relativas de lanzamiento. |
| `cwd` | Directorio de trabajo para el script y la resolución de rutas relativas. `workingDirectory` es un alias aceptado. Si se omite, se utiliza `workspace` cuando está disponible. El directorio debe existir. |
| `args` | Matriz de cadenas pasada a `main(string[] args)`. La ruta del script no se incluye. |
| `input` | Entrada estándar inicial del script. Es independiente del flujo del protocolo DAP. |
| `env` | Anulaciones de entorno para la ejecución de depuración. Un objeto es canónico; `environment` es un alias, y también se acepta una matriz de entradas `{ "name", "value" }`. |
| `stdlibSearchPaths` | Raíces ordenadas de búsqueda de la biblioteca estándar. `stdlibPath` se acepta como alias de raíz única. |
| `importPaths`, `implicitImportPaths` | Rutas ordinarias e implícitas de búsqueda de módulos. |
| `defines`, `predefinedMacros` | Definiciones del preprocesador y macros predefinidas estilo host. |
| `sourceOverlays` | Archivos de código fuente en memoria utilizados al resolver módulos importados. |
| `bindingCatalogPaths` | Archivos ordenados de catálogos de enlaces utilizados como metadatos/enlaces stub. `LiveBindings` de un host de incrustación tiene prioridad cuando se suministra. |
| `allowCircularImports`, `allowProjectWideAccess` | Políticas de importación y visibilidad a nivel de proyecto. |
| `stopOnEntry` | Se detiene en el punto de entrada antes de que continúe la ejecución normal. |
| `backend`, `maxCallDepth` | Preferencia de backend y límite de profundidad de llamadas. La ejecución de depuración sigue utilizando la ruta de la VM. |

Las rutas relativas de `program`, importación, biblioteca estándar, importación implícita, superposición y catálogo de enlaces se resuelven desde `cwd` cuando está establecido y, en caso contrario, desde `workspace`. Cuando se suministra un `workspace` sin `cwd`, el espacio de trabajo también se convierte en el directorio de trabajo de ejecución. Las anulaciones de entorno se limitan a la ejecución de depuración y se restauran después. Una conexión con enlaces activos no puede combinar anulaciones de entorno ni anulación de directorio de trabajo.

La CLI acepta argumentos de script finales y los reenvía como valores predeterminados para la solicitud DAP:

```powershell
veroscript --debug hello.vs red blue
veroscript --debug --dap-port=4711 hello.vs red blue
```

Una matriz `args` explícita de DAP reemplaza esos valores predeterminados. Se rechaza un lanzamiento cuando contiene más de 4096 argumentos de script, más de 2048 entradas en cualquiera de las tres matrices de rutas de módulos o más de 1024 entradas de entorno. Los nombres de entorno no deben estar vacíos, no deben contener `=` y no deben contener NUL; los valores no deben contener NUL.

## Ejecución asíncrona y controles

Para los hosts de cable stdio y TCP, `configurationDone` se confirma antes de que la VM termine y la VM se ejecuta en un trabajador de ejecución. El lector de protocolo permanece disponible para controles y solicitudes en estado detenido. Un evento `stopped` informa uno de `entry`, `breakpoint`, `step` o `pause`; `pause` se genera cuando una pausa cooperativa interrumpe una VM en ejecución.

`continue`, `next`, `stepIn` y `stepOut` son válidos solo después de `stopped` y reanudan esa ejecución. `stackTrace`, `scopes`, `variables`, `evaluate` y `setVariable` también son válidos solo mientras está detenido. Establezca los puntos de interrupción antes de `configurationDone` o mientras está detenido; cambiarlos durante la ejecución se rechaza. `pause` es válido solo mientras la VM está en ejecución y solicita una detención cooperativa. `terminate` solicita cancelación cooperativa. Un cliente debe esperar los eventos resultantes `exited` y `terminated` en lugar de asumir que la solicitud por sí sola finaliza la ejecución.

La solicitud `threads` expone un hilo lógico de VM, con id `1` y nombre `main`. Esta es la vista de ejecución del depurador; los hilos de trabajador de protocolo y de ejecución utilizados por un host de cable no se exponen como hilos de script.

`disconnect` establece `terminateDebuggee` por defecto en `true` para `launch` y `false` para `attach`. En un host TCP multisesión, `terminateDebuggee=false` finaliza la sesión actual del cliente dejando disponible el oyente; `true` detiene el oyente del host. La solicitud `terminate` siempre cancela la ejecución de depuración y pide al host que se detenga.

## Host TCP e incrustación

El host TCP de la CLI atiende una sesión de cliente de forma predeterminada. Los hosts SDK pueden utilizar `VeroScriptDapTcp::Run` con `FDapTcpRunOptions`: `MaxSessions=0` atiende clientes hasta la terminación del host, `Port=0` selecciona un puerto efímero y lo informa mediante `OnListening`, y `BindAddress` normalmente debe permanecer en `127.0.0.1`. Un host de incrustación puede establecer `FDapStdioRunOptions::LiveBindings` para que una sesión `attach` ejecute funciones de host registradas en lugar de stubs de catálogo. El catálogo activo debe sobrevivir a la ejecución DAP. Establezca `bAnnounceListen=false` cuando el host de incrustación proporcione su propio informe de disponibilidad; el anuncio de escucha predeterminado escribe en el flujo de error del host. `VeroScriptDapStdio::Run` devuelve `0` para una sesión limpia, `1` para un fallo de protocolo o E/S, y `2` cuando el cliente solicita la terminación del host. Para `VeroScriptDapTcp::Run`, una terminación del host solicitada por el cliente es un retorno limpio (`0`); los fallos de escucha, aceptación y otros fallos de sesión no limpios devuelven un valor distinto de cero.

## Soporte de puntos de interrupción

El adaptador admite puntos de interrupción de línea de código fuente mediante `setBreakpoints`. Los puntos de interrupción de excepción y de función no son compatibles. Una solicitud `setExceptionBreakpoints` vacía tiene éxito solo como operación de limpieza para el protocolo de inicio estándar del cliente; los filtros de excepción no vacíos y todas las solicitudes `setFunctionBreakpoints` devuelven una respuesta DAP fallida. Los clientes no deben mostrar esas clases de puntos de interrupción como activas.

`setBreakpoints` utiliza líneas físicas de código fuente basadas en uno. Antes de que `launch` o `attach` haya cargado el programa depurado, un punto de interrupción devuelto es `verified: false` y está pendiente. Una vez cargado el código, el adaptador lo vincula y emite un evento estándar `breakpoint` con `reason: "changed"` y el mismo ID de punto de interrupción DAP. Después de la carga, un punto de interrupción se verifica solo cuando su ruta se resuelve exactamente en una fuente compilada, su línea solicitada permanece activa después del preprocesamiento y se puede encontrar una ubicación ejecutable. Nunca recurre a coincidir un archivo por nombre base. Las vinculaciones fallidas permanecen sin verificar y llevan un `message` localizado.

Para una línea física no ejecutable dentro de una función, el adaptador puede informar la siguiente línea física ejecutable en esa función como la línea vinculada; los clientes deben usar la `line` devuelta. Un punto de interrupción de inicializador de módulo requiere una línea física exacta. Las líneas eliminadas por el preprocesamiento, las líneas fuera de rango y las fuentes ausentes o ambiguas no se vinculan.

Otros comandos DAP no compatibles devuelven una respuesta fallida con un mensaje de error localizado. Establezca una `locale` BCP 47 en los argumentos `initialize` de DAP para seleccionar el idioma de visualización. Los clientes deben ramificar según los campos de éxito/error de DAP, no según texto de mensajes traducidos.

## Salida durante una ejecución de depuración

`std::console::write` y `std::console::error` escriben sin añadir un salto de línea. `std::console::flush()` hace visible de inmediato la salida estándar pendiente. El adaptador DAP reenvía la salida estándar vaciada y la salida de error como eventos `output` separados mientras el programa aún se está ejecutando; el resultado final de la ejecución también mantiene separados los dos flujos. Esto permite que un editor muestre la salida de progreso sin esperar a `exited`.

## Restricciones de ejecución

El depurador utiliza la ruta completa de depuración de la VM para puntos de interrupción, ejecución paso a paso e inspección de variables. Solicitar `--backend=mixed` o `--backend=jit` no cambia la ejecución de depuración actual a JIT; las ejecuciones ordinarias pueden restaurar el backend solicitado una vez finalizada la depuración.

Consulte [Integración de host](../../../../../Extensions/Language/Cpp/Resources/Docs/User/es-ES/embedding.md) para una integración más detallada del depurador y de los enlaces del host.

## Inspección de memoria

Mientras está en pausa, expanda un objeto o región de memoria para inspeccionar metadatos de solo lectura como `[object_id]` y `[byte_length]`, con direcciones mostradas solo cuando esté permitido. Los ID identifican objetos vivos; las direcciones son observaciones transitorias. Los metadatos del inspector no se pueden asignar. `variablesReference` de DAP es un identificador de protocolo, y las solicitudes arbitrarias `readMemory` / `writeMemory` siguen sin ser compatibles.

## Instantáneas de código fuente en marcos de depuración

Cuando un marco de pila suministra un `sourceReference` positivo, el cliente debe solicitar su texto con DAP `source`. El texto devuelto es la instantánea compilada para código en línea, generado o en memoria, incluida una superposición de código fuente cuyo archivo en disco sea más antiguo o falte. Muéstrelo como solo lectura; cambiar un archivo en disco con un nombre similar no actualiza el programa en ejecución. El texto de código fuente capturado sigue siendo legible tras reanudar, mientras que los identificadores de marcos de pila y variables expiran. Recargar o limpiar el programa invalida las referencias de fuente antiguas; obtenga de nuevo el marco actual.

## Ciclo de vida de un host nativo de depuración

Serialice las operaciones de ciclo de vida en el hilo propietario. Mientras `Run` está activo, incluidas sus devoluciones de llamada, `LoadSource`/`LoadFile` y un `Run` anidado se rechazan sin reemplazar el programa activo; `Clear` no hace nada. Llame a `Clear` después de que `Run` regrese o se desenrolle. `Run` toma una instantánea de los argumentos del script: los cambios en una devolución de llamada se aplican a la siguiente ejecución. Reemplazar/limpiar `SetStopHandler` o el controlador de eventos DAP afecta a notificaciones posteriores; el objeto invocable activo y sus capturas permanecen vivos hasta que regresa. Esto no permite acceso concurrente.

<a id="prepared-host-debugging"></a>

## Depuración de host preparado

Utilice un punto de conexión de host que ya haya seleccionado el programa. Tras `initialize`, exija que la capacidad coincidente sea exactamente `true`. Envíe `launch` con `launchMode: "prepared"` si `veroscriptSupportsPreparedLaunch` está habilitado. Envíe `attach` con `attachMode: "program"` si `veroscriptSupportsPreparedProgramAttach` está habilitado. En cualquiera de las solicitudes, suministre el `ownerId` y el `programId` exactos proporcionados por el host. El host suministra el programa, los argumentos y la configuración de ejecución. Omita opciones de carga y ejecución del cliente como `program`, `source`, `cwd` y `args`.

Establezca puntos de interrupción y envíe `configurationDone` para activar la depuración. Si las capacidades o identidades no coinciden, informe del rechazo y conserve la selección de destino del host. Envíe `disconnect` con `terminateDebuggee: false` para desconectar y dejar el programa bajo control del host.

## `const` de dos niveles, ranuras acotadas al PC e identidad exacta de función (`TOOL-02`)

La inspección de variables DAP utiliza la identidad exacta de función del núcleo, los metadatos de ranuras locales acotadas al PC y los descriptores `const` de dos niveles. Solo se muestran en un marco las variables locales activas en el contador de programa actual, los destinos de identificadores inmutables y las ranuras no revinculables exponen con precisión los atributos de solo lectura (`presentationHint.attributes = ["readOnly"]`), y las ediciones a ranuras o destinos de solo lectura son rechazadas de forma coherente por el depurador.

<!-- docs-navigation -->

---

[Documentación de usuario](index.md) · [VeroScript](../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../en-US/debugging.md) · [de-DE](../de-DE/debugging.md) · [es-ES](debugging.md) · [fr-FR](../fr-FR/debugging.md) · [it-IT](../it-IT/debugging.md) · [ja-JP](../ja-JP/debugging.md) · [ko-KR](../ko-KR/debugging.md) · [pt-BR](../pt-BR/debugging.md) · [ru-RU](../ru-RU/debugging.md) · [zh-CN](../zh-CN/debugging.md) · [zh-TW](../zh-TW/debugging.md)
