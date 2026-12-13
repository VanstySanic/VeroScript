# Instalar y gestionar paquetes de extensión

Un origen raíz de proyecto explícito también restringe las dependencias transitivas del mismo nombre que omitan un origen. Sus restricciones de versión y resumen siguen aplicándose; los orígenes explícitos en conflicto siguen siendo errores. Por lo tanto, la instalación sin conexión de protocolos declara explícitamente el archivo local `vs-network` antes de instalar `vs-http` o `vs-websocket`.

`veroscript-project.json` almacena las dependencias del proyecto, la habilitación de paquetes y la configuración. La raíz de la distribución contiene `veroscript-package.json`; los grafos de compilación usan `veroscript-build.json`. Cada archivo se valida frente a su propio formato y esquema.

Use el gestor de paquetes opcional para instalar bibliotecas de scripts, recursos y extensiones nativas en un proyecto explícito o en un SDK de Runtime/Core. Una distribución consiste en datos ZIP con extensión `.vspkg` o `.zip` y con `veroscript-package.json` en su raíz. Es distinta de una biblioteca de scripts `.vslib`, una aplicación `.vsapp` y una caché `.vsbc`.

## Seleccionar el entorno

Los comandos utilizan el directorio de inicio como raíz del proyecto. `--path` selecciona otro proyecto; `--root` selecciona el SDK de Runtime/Core verificado de la CLI en ejecución, y `--root --path` selecciona otro componente verificado. Las rutas relativas usan el directorio de inicio. El almacenamiento de proyecto/SDK usa `.veroscript/packages` de forma predeterminada; el almacenamiento de Runtime usa `Packages`. No existe ámbito de instalación de usuario, fusión implícita ni instalación automática al ejecutar scripts.

## Comandos

```sh
veroscript env --json
veroscript install ./library.vspkg --path ./app
veroscript install --path ./app --locked --offline
veroscript list --path ./app --json
veroscript show example-math --path ./app
veroscript disable example-math --path ./app
veroscript enable example-math --path ./app
veroscript verify --path ./app
veroscript uninstall example-math --path ./app
veroscript clean --path ./app
veroscript pack ./library --output ./library.vspkg
veroscript --path ./app ./app/main.vs
veroscript deploy --path ./app --output ./deployment
```

`install` resuelve e instala; `--locked` conserva el archivo de bloqueo y `--offline` prohíbe el acceso a la red. Los artefactos remotos requieren su caché completa; los orígenes de archivo locales deben seguir existiendo. Una instantánea de directorio bloqueada existente puede sobrevivir a la eliminación de su origen original. `--upgrade` selecciona nuevas versiones y no puede combinarse con `--locked`. `list`/`show` inspeccionan; `verify` comprueba la integridad; `disable` conserva los archivos y bloqueos de versión, pero no puede romper dependencias activas; `enable` restaura la selección. `clean` elimina únicamente generaciones propias no referenciadas sin concesiones activas.

`pack` no sobrescribe una salida existente. Use una nueva ruta de salida o mueva el archivo anterior antes de generar su reemplazo.

## Actualizar, desinstalar y repetir la instalación

```sh
veroscript install example-math --path ./app --upgrade
veroscript install --path ./app --upgrade
veroscript uninstall example-math --path ./app
```

El primer comando reconsidera la dependencia raíz nombrada; el segundo reconsidera todo el grafo de dependencias. No existe un subcomando `update` separado. `--upgrade` respeta las restricciones de versión declaradas y el origen, y no puede combinarse con `--locked`. Añadir una dependencia de registro sin versión fija inicialmente su versión exacta seleccionada; cambie el requisito o instale explícitamente `name@version` para avanzar más allá de esa fijación. Una dependencia de directorio o archivo local continúa usando ese origen local. Los [ejemplos locales](../../../Examples/README.md) demuestran ambos comandos de actualización sin requerir un registro.

Sin `--upgrade`, la instalación prefiere una versión bloqueada aún válida y reutiliza contenido de paquete idéntico. Cambiar requisitos, orígenes o contenido local puede requerir una resolución diferente. La instalación repetida sigue creando una nueva generación y vuelve a ejecutar acciones de instalación, procesadores de confianza y ganchos permitidos; no es una operación que omita todo el procesamiento cuando el paquete ya existe. Los ganchos siguen requiriendo `--allow-hooks` en cada invocación. `--locked` restringe el resultado del bloqueo y `--offline` prohíbe la red; ninguno de los dos suprime el procesamiento de instalación.

`uninstall` acepta dependencias raíz declaradas. Elimina el requisito raíz y poda las dependencias que ya no necesitan las raíces restantes, conservando las dependencias compartidas. Elimine o actualice una raíz dependiente en lugar de desinstalar por nombre una dependencia únicamente indirecta. Las generaciones de instalación no referenciadas pueden reclamarse por separado con `clean` una vez que no queden concesiones activas.

Al resolver una instalación desbloqueada, el resolvedor puede probar otro candidato que satisfaga las restricciones si su registro confirma que falta la lista de paquetes de una dependencia, o si la lista está ausente en la caché sin conexión. Si no queda ninguna solución, el diagnóstico de lista faltante identifica el paquete, el origen y la cadena de dependencias. Un fallo de transporte o un archivo ausente sigue siendo un error. `--locked` requiere la identidad de paquete registrada y falla si sus datos requeridos no están disponibles.

<a id="retarget-upgraded-core"></a>

Para actualizar desde un formato de paquete anterior, prepare un directorio de proyecto nuevo como `./app-new`. Copie el código fuente, los recursos necesarios, `veroscript-project.json` y cualquier `veroscript-build.json`. Mantenga `veroscript.lock`, `.veroscript/` y los despliegues generados en el entorno anterior. En la configuración del proyecto copiada, actualice las fijaciones de versiones antiguas y los orígenes locales para apuntar a paquetes en formato `0.2.1` que coincidan con el destino y los requisitos de compilación de Core del nuevo Runtime. Si el proyecto establece un `packageManager.directory` personalizado, use un directorio nuevo para la nueva copia.

Desde el directorio padre, use el nuevo Runtime. Si hay varias instalaciones en `PATH`, use la ruta completa del nuevo ejecutable en los comandos siguientes. Compruebe que `--version` informa la versión prevista antes de ejecutar `install`.

```sh
veroscript --version
veroscript install --path ./app-new
veroscript verify --path ./app-new
```

La primera instalación crea un nuevo archivo de bloqueo y estado de instalación. Si distribuye una instantánea de despliegue, regenérela con `veroscript deploy --path ./app-new --output ./deployment-new`, usando un nuevo directorio de salida.

Use el comando siguiente para reorientar un entorno cuyos datos de paquetes ya utilizan los formatos actuales.

Después de cambiar la versión o la compilación de Core en el mismo SO, arquitectura y entorno, ejecute `veroscript install --path ./app` usando el nuevo Runtime. Una instalación exitosa revalida las dependencias y actualiza el archivo de bloqueo para ese Core. Los archivos compatibles pueden reutilizarse con sus resúmenes existentes. Omita `--locked` para esta operación porque exige el destino original. Use un archivo de bloqueo separado para un destino diferente.

## Ejecutar y desplegar

`run`/`check`/`eval`/REPL/`watch`, el empaquetado de bytecode y el AOT desde código fuente admitido consumen el entorno instalado seleccionado. Sin selectores explícitos, las ejecuciones de scripts descubren un proyecto desde el punto de entrada, `eval`/REPL desde el directorio de inicio y luego recurren al componente en ejecución. La integración con LSP/DAP/Interop es específica del adaptador; estas interfaces no comparten automáticamente los selectores de paquetes de la CLI. DAP rechaza selectores explícitos no admitidos. AOT sigue requiriendo los puentes nativos del destino.

`deploy` requiere un directorio de salida nuevo y copia el cierre de dependencias de tiempo de ejecución habilitadas, recursos, licencias e instantánea de carga portable. Las dependencias solo de compilación o desarrollo se excluyen. Su aplicación/`.vsapp` se suministra por separado. La instalación entre destinos valida y copia los datos del destino sin ejecutar bibliotecas de destino; cada plataforma requiere su propia aceptación.

Para exportar un destino externo instalado, pase su descriptor de destino exacto a `deploy --target <file>` o llame a `FInstalledEnvironment::DeployForTarget`. La exportación valida y copia el cierre como datos. Cargar un despliegue para ejecución sigue requiriendo un destino host coincidente.

## Configuración, fallos e idioma

`recovery-conflict` significa que un archivo de gestión difiere de ambos valores registrados en una transacción interrumpida. Se conserva junto con `transaction.json`; una reversión bloqueada puede informar `recovery-required`. Haga una copia de seguridad del archivo en conflicto y resuelva el diario retenido antes de reintentar. No se limite a eliminar el diario.

`--packages-dir`, `--cache-dir` y `--lockfile` anulan el almacenamiento explícitamente. No reubique una instalación existente editando su ruta de almacenamiento; reinstálela en un entorno nuevo o despliéguela. `environment-changed` conserva las ediciones concurrentes: vuelva a leer y reintente. `layout-conflict` significa que las rutas de estado/bloqueo/propiedad se solapan. `restart-required` significa que una implementación nativa activa no puede coexistir con el reemplazo.

`--lang` y el repetible `--fallback-lang` de paquetes seleccionan el texto de visualización de paquetes independientemente de la configuración regional de diagnósticos del compilador. Los diagnósticos integrados del gestor de paquetes llevan actualmente mensajes en inglés y campos `code` estables; tome decisiones según `code`, no según el texto de visualización traducido. `--json` mantiene los resultados legibles por máquina separados de los mensajes. Los comandos de paquetes no están disponibles en compilaciones que deshabiliten el gestor opcional.

[Crear distribuciones](authoring.md) · [Consumir entornos instalados desde C++](embedding.md)

## Instalar una lista de dependencias

```sh
veroscript install -r requirements.txt
veroscript install --requirement "config/dependencies.txt" --path ./app
veroscript install -r requirements.txt --root
veroscript install -r requirements.txt --locked --offline
```

`-r FILE`, `-rFILE`, `--requirement FILE` y `--requirement=FILE` son opciones repetibles y exclusivas de instalación. Pueden acompañar a argumentos de paquetes individuales. El nombre de archivo es arbitrario; no se requiere sufijo `.txt`. Las rutas de archivo de la línea de comandos se resuelven desde el directorio de inicio, independientemente de `--path` / `--root`. Dentro de una lista, las listas anidadas y las distribuciones locales se resuelven desde el directorio del archivo contenedor. Se admiten rutas absolutas, rutas UTF-8 y espacios; entrecomille las rutas que contengan espacios o caracteres de comentario. Las barras invertidas en rutas de Windows entrecomilladas siguen siendo literales; las barras diagonales también funcionan.

Ejemplo de lista UTF-8 (se aceptan LF/CRLF y un BOM UTF-8 opcional):

```text
# Registry requirements use VeroScript versions.
gui==0.1.1
math >= 0.1.1, < 0.2.0 # both comparisons apply
widgets@0.1.1-beta.1
-r "lists/common.txt"
"../archives/local library.vspkg"
tools @ "../tools"
assets @ https://example.com/assets/download
```

Cada línea lógica contiene una dependencia o una inclusión local `-r` / `--requirement`. Se ignoran las líneas en blanco y los comentarios `#`; los comentarios en línea requieren un espacio en blanco antes de `#` fuera de comillas. Una barra invertida final sin escapar une la siguiente línea física con un espacio; los comentarios se eliminan después. Los nombres de paquete repetidos intersecan requisitos de versión; los orígenes o ajustes explícitos diferentes fallan en lugar de sobrescribir silenciosamente una entrada anterior. Las referencias directas con nombre verifican el nombre real del manifiesto del paquete. Los orígenes locales relativos se reubican en el `veroscript-project.json` del proyecto seleccionado; los hashes resueltos de URL/archivo se registran normalmente. Las dependencias existentes del proyecto se conservan, y las entradas explícitas de la lista actualizan los requisitos raíz correspondientes. Todas las entradas usan una única transacción de resolución de dependencias e instalación. `--locked`, `--offline`, `--upgrade` y los ganchos opcionales conservan su semántica habitual. Un lote fallido no confirma un conjunto parcial de dependencias. Las ediciones concurrentes en las listas de entrada invalidan la confirmación pendiente.

Los operadores de versión son `==` / `=`, `<`, `<=`, `>` y `>=`; las comparaciones separadas por comas o espacios en blanco significan Y lógico. `name@<requirement>` también acepta la sintaxis existente de VeroScript, incluido `name@*`. Un nombre simple conserva un requisito de proyecto existente; una nueva raíz de registro sin versión se fija a su versión seleccionada. `name @ <path-or-URL>` usa espacios alrededor de `@` y selecciona un origen directo. Las rutas sin barras deben usar `./directory` o comillas para distinguirlas de nombres de paquetes.

Este es un formato de lista de dependencias de VeroScript inspirado en pip, que utiliza nombres y versiones de paquetes de VeroScript. No se aceptan extras específicos de Python, marcadores de entorno, instalaciones VCS/editables, archivos de restricciones, `~=`, `!=` ni opciones de pip. Las inclusiones deben ser archivos locales; el contenido de la lista no expande variables de entorno, `~`, escapes de shell ni comodines. Configure registros, réplicas, credenciales y permisos de instalación mediante las opciones existentes de la CLI o del host. Los ciclos de inclusión, el UTF-8 mal formado y la sintaxis no válida producen diagnósticos con archivo y línea. Las lecturas, la profundidad/recuento de inclusiones, el recuento de entradas, los metadatos agregados, la cancelación y los plazos límite utilizan los límites existentes del cliente. El archivo de requisitos es una entrada explícita; el comando `install` ordinario sigue usando `veroscript-project.json` y no descubre listas de texto automáticamente.

### Ejemplo sin conexión

Copie el directorio `library` del [ejemplo de paquete local](../../../Examples/README.md) en `workspace/vendor/library`. Cree los dos archivos siguientes y luego ejecute los comandos desde `workspace`. El resultado enumera `example-math`; los requisitos se guardan en el `veroscript-project.json` y el archivo de bloqueo de la aplicación seleccionada.

`workspace/requirements.txt`:

```text
# Local package list
-r lists/local.txt
```

`workspace/lists/local.txt`:

```text
"../vendor/library"
```

```sh
mkdir app
veroscript install -r requirements.txt --path ./app --offline
veroscript install --requirement=requirements.txt --path ./app --locked --offline
veroscript list --path ./app --json
```

Se rechazan los ciclos de inclusión, la codificación no válida y las infracciones de límites de recursos. Los diagnósticos informan del archivo fuente y de la línea física inicial cuando están disponibles. `requirements-changed` significa que una lista cambió antes de la confirmación; vuelva a leer los archivos y reintente.

Para una entrada de URL explícita, `--locked` o `--offline` reutiliza un resumen ya registrado para la misma URL (y el mismo nombre de paquete, para una referencia con nombre). Los bytes en caché se siguen verificando; una URL desconocida o modificada no puede tomar prestada la identidad en caché de otra URL. Una repetición sin conexión requiere tanto los requisitos de proyecto guardados como el contenido completo y verificado del archivo.

Una instalación incompleta devuelve `recovery-required`, incluso cuando la primera transacción se detuvo antes de crear los registros de proyecto/estado; use una operación explícita de escritura de paquetes para recuperarla. Un diario `committed` válido y completamente aplicado no bloquea la lectura. `combine-processing` significa que la salida generada o los cargadores nativos se prepararon para dependencias o configuraciones diferentes: instale el grafo de paquetes deseado en un solo entorno. `pack` nunca reemplaza una salida existente, incluida una creada de forma concurrente.

El almacenamiento de paquetes y los archivos de gestión rechazan enlaces simbólicos y entradas especiales. macOS permite los alias del sistema propiedad de root `/tmp`, `/var` y `/etc` únicamente con sus destinos esperados `/private/...`, de modo que un proyecto o caché temporal ordinario puede usar esos ancestros. Las entradas de archivo de paquete y los enlaces por debajo del almacenamiento seleccionado conservan sus reglas de rechazo existentes.

<!-- docs-navigation -->

---

[VeroScript](../../../../../Resources/Docs/User/es-ES/index.md) · [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
