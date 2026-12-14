# Herramienta de línea de comandos

El programa de línea de comandos se llama `veroscript`. Permite ejecutar scripts, comprobar compilación sin ejecutar, evaluar texto fuente, iniciar un REPL, iniciar un depurador DAP, compilar paquetes, validar catálogos de enlaces y generar código fuente AOT.

## Inicializar un proyecto

```sh
veroscript project init
veroscript project init --path "./MyProject"
veroscript build --path "./MyProject"
```

La inicialización crea los archivos faltantes `veroscript-project.json` y `veroscript-build.json`
con la versión `0.1.1`, dependencias vacías y un destino de aplicación portable que
produce `app.vsapp`. Una nueva configuración de compilación también suministra un `main.vs` mínimo
si no existe. Los archivos regulares existentes se notifican como `Kept` y nunca se sobrescriben;
una configuración de compilación existente conserva su propia política de entrada. Los conflictos de directorios y
enlaces simbólicos en los destinos de archivos devuelven un error. Volver a ejecutar el
comando completa la configuración faltante. `project --help` y `project init --help`
muestran el uso sin escribir archivos.

Sin `--path`, el proyecto es el directorio de trabajo actual. Las rutas relativas
usan el directorio de inicio del comando; se admiten rutas absolutas y `--path=<directory>`,
y se crean los directorios faltantes. El nombre del directorio se normaliza
a un nombre de proyecto ASCII en minúsculas válido, recurriendo a `my-project` si es necesario;
el directorio en sí no se renombra. La inicialización es local y no realiza
instalación de dependencias ni ejecución de scripts. `veroscript.lock` se genera tras una
instalación correcta, y `.veroscript/` se crea según sea necesario mediante la gestión de paquetes.
La ejecución de compilaciones requiere una CLI con servicios de compilación. Consulte el
[ejemplo de proyecto mínimo](../../../Examples/Project/README.md).

## Formas de comandos

```powershell
# Ejecutar un script fuente o un paquete de aplicación
veroscript [options] hello.vs [args...]
veroscript [options] DemoApp.vsapp [args...]

# Comprobar sin ejecutar
veroscript --check hello.vs

# Evaluar texto fuente
veroscript -e 'print(1 + 2);'

# Entrar en el REPL
veroscript -i

# Generar código fuente AOT en C++17 (destino predeterminado)
veroscript aot hello.vs -o generated.cpp

# Generar código fuente independiente en Python
veroscript aot --target=python hello.vs -o generated.py

# Generar un lote de código fuente determinista en C#
veroscript aot --target=csharp hello.vs --output-dir generated --bundle-name App

# Validar o formatear un catálogo de enlaces
veroscript bindings validate catalog.json
veroscript bindings format catalog.json -o formatted.json

# Inspeccionar un paquete
veroscript package inspect DemoApp.vsapp
```

Un `main` con `string[] args` recibe los argumentos posteriores a la ruta del script; la propia ruta no se incluye en `args`. Un `main` sin parámetros ignora los argumentos adicionales. El valor de retorno de `int main` se convierte en el código de salida del proceso; un `void main` que finaliza normalmente devuelve éxito.

El código de salida del proceso de la CLI es el resultado final del script: se devuelve el valor de `int main`, `exit(n)` tiene prioridad y un `void main` o un `int main` que alcanza su llave de cierre produce `0`. Esto difiere de la semántica de `FRunResult` en la API de incrustación; un anfitrión incrustado debe usar `bSuccess` para decidir si el motor terminó normalmente y luego inspeccionar `ExitCode` por separado.

## Opciones comunes

| Opción | Propósito |
| --- | --- |
| `-e <source>` / `--eval <source>` | Ejecuta texto fuente; no puede combinarse con `-i`, `--check` ni el modo de vigilancia. |
| `-i` / `--interactive` | Entra en el REPL. |
| `--repl-strict` | Requiere `-i`; sale con código distinto de cero cuando la última entrada del REPL falló. |
| `-I <path>` / `--import-path <path>` | Añade una ruta de búsqueda de módulos; repetible. |
| `--stdlib-path <path>` | Añade una raíz de búsqueda de la biblioteca estándar. |
| `--implicit-import <file>` | Importa un archivo en cada fuente compilada; repetible. No edita el código fuente ni reexporta declaraciones automáticamente. |
| `--no-circular-imports` | Rechaza las dependencias cíclicas de módulos; los ciclos están permitidos por defecto. |
| `--allow-circular-imports` | Restaura explícitamente el comportamiento predeterminado de permitir dependencias cíclicas de módulos. |
| `--allow-project-wide-access` | Permite el acceso en todo el proyecto a declaraciones no exportadas; utilícelo con moderación. |
| `--binding-catalog <file>` | Carga catálogos de enlaces del anfitrión; repetible y combinable. Está disponible para los modos ordinarios de comprobación y ejecución, pero no con `-e`, `-i` ni el modo de vigilancia. |
| `-D name[=value]` / `--define name[=value]` | Define una macro de tipo objeto o un símbolo de compilación condicional. |
| `--macro NAME(params)=body` | Define una macro de función estructurada al estilo del anfitrión; `--predefined-macro` es un alias de compatibilidad. |
| `--check` | Compila e informa diagnósticos sin ejecutar; no puede combinarse con `-e`, `-i` ni el modo de vigilancia. |
| `--lang <tag>` | Selecciona un idioma de diagnóstico resoluble desde los directorios de cultura cargados. Los recursos predeterminados vienen determinados por los directorios de cultura incluidos en la distribución; las raíces de catálogo personalizadas pueden proporcionar más idiomas. |
| `-o <path>` / `--output <path>` | Ruta de salida para AOT o el formateo de catálogos de enlaces. |
| `--output-dir <path>` | Directorio del lote multiarchivo AOT de C# o Python. |
| `--bundle-name <name>` | Raíz de nombre del lote de código fuente portable; se usa la raíz de la entrada si se omite. |
| `--manifest <path>` | Ruta del manifiesto del lote de C#; se usa el directorio de salida si se omite. |
| `--target <name>` | Destino AOT: `cpp` (predeterminado), `csharp` o `python`. |
| `-h` / `--help` / `-?` | Muestra la ayuda. |
| `--version` | Muestra la versión, la plataforma y la información de capacidad JIT. |

## Backends de ejecución y caché

| Opción | Propósito |
| --- | --- |
| `--backend=vm` o `--backend vm` | Utiliza únicamente la máquina virtual de bytecode. |
| `--backend=mixed` o `--backend mixed` | Utiliza JIT cuando es compatible y recurre a la VM; este es el valor predeterminado. |
| `--backend=jit` o `--backend jit` | Requiere un módulo JIT compatible, seleccionado explícitamente o automáticamente por el entorno de módulos; el código elegible se compila de forma anticipada, con respaldo en la VM para cuerpos no compatibles antes de la entrada. |
| `--bc-cache=off` / `--bc-cache=on` | Desactiva o activa la caché de bytecode `.vsbc`; activada por defecto. |
| `--bc-cache-dir <path>` | Selecciona un directorio compartido de caché de bytecode; si se omite, se usa la caché de usuario de la plataforma. |
| `--vm-backend <id\|file\|directory>` / `--vm-backend=<id\|file\|directory>` | Selecciona el intérprete: `vs-bytecode` incluido, un archivo o directorio compatible, o un ID de backend instalado cuando hay soporte de paquetes disponible. Independiente de la política de ejecución. |

Un Runtime completo suministra su intérprete correspondiente en `Vm/`; conserve ese directorio al desplegar la CLI. `--vm-backend=vs-bytecode` selecciona ese backend incluido. Otros ID simples se resuelven únicamente en el entorno instalado seleccionado explícitamente cuando el soporte de paquetes está habilitado; la instalación por sí sola no los selecciona. Las rutas de archivo o directorio se resuelven desde el directorio de inicio y deben coincidir con el Runtime. `--vm-backend` selecciona el intérprete, mientras que `--backend=vm|mixed|jit` selecciona la política de ejecución y `--jit-backend` selecciona una implementación JIT. La compilación que ejecuta procesadores de scripts también necesita el intérprete seleccionado; la comprobación ordinaria sin tales procesadores no ejecuta el script de entrada.

Las herramientas independientes `veroscript-dap` y `veroscript-lsp` suministran un backend coincidente en `Vm/` junto a su ejecutable. Utilice `--vm-backend=<file-or-directory>` para un backend compatible en otra ubicación, o `vs-bytecode` para seleccionar el backend suministrado. Con `auto`, un inicio local independiente de DAP puede heredar la selección de VM del entorno instalado. Las rutas relativas comienzan en el directorio de inicio de la herramienta. DAP lo carga al iniciar un destino de depuración. LSP lo carga al ejecutar una extensión de compilación de scripts. Utilice `--vm-backend=none` para desactivar el backend. El análisis ordinario de LSP sigue estando disponible. Utilice `./none` para un archivo o directorio con ese nombre.

```sh
veroscript --vm-backend=vs-bytecode script.vs
veroscript --vm-backend=./custom-vm script.vs
```

La depuración utiliza la VM. `--watch` inicia una nueva ejecución con la política de ejecución seleccionada cada vez que cambia un archivo vigilado.

## Elección de un backend para trabajo de rendimiento

Los backends VM, mixto y con preferencia por JIT implementan la misma semántica del lenguaje. El backend mixto permite que el código activo elegible utilice el nivel optimizado manteniendo el respaldo en la VM; el backend con preferencia por JIT solicita la compilación de forma más anticipada, pero no garantiza que cada función vaya a compilarse.

Utilice una ejecución normal sin depuración al medir el rendimiento. La depuración usa la VM. La caché de bytecode afecta al tiempo de compilación en lugar del coste en estado estacionario del script. Para una comparación útil, mantenga constantes la carga de trabajo, el ciclo de vida del proceso, el estado de la caché y el backend seleccionado, y tenga en cuenta el calentamiento antes de registrar resultados.

## Modo de vigilancia

`--watch` vuelve a ejecutar el script cuando cambia un archivo fuente o un módulo relacionado. `--watch-once` habilita el modo de vigilancia y sale tras el primer resultado de ejecución distinto de cero. El modo de comprobación, la evaluación, el REPL, la depuración y los archivos de paquete no pueden combinarse con el modo de vigilancia; un paquete compilado no admite `--watch`.

## Depuración

DAP sobre entrada y salida estándar:

```powershell
veroscript --debug hello.vs
```

DAP sobre TCP:

```powershell
veroscript --debug --dap-port=4711 hello.vs
veroscript --debug --dap-port=4711 --dap-bind=127.0.0.1 hello.vs
```

`--dap-port` acepta un valor de `1` a `65535`; `--dap-bind` selecciona la dirección de escucha, tiene como valor predeterminado `127.0.0.1` y requiere `--debug --dap-port`. En modo de depuración, `launch` o `attach` de DAP proporciona el programa y sus argumentos; una ruta de script en la línea de comandos precarga el programa y cualquier argumento final de la línea de comandos se convierte en los argumentos predeterminados del script para esa solicitud. Utilice `veroscript-dap` independiente sobre entrada y salida estándar para un inicio de archivo local que cargue dependencias de proyecto instaladas. Consulte [Depuración](../../../../../VeroScriptTooling/Resources/Docs/User/es-ES/debugging.md) para conocer el límite completo del protocolo.

## Paquetes, AOT y catálogos

Compile paquetes de aplicación y de biblioteca con `--emit-package`. `--package-file` puede añadir módulos fuente de forma repetida, `--package-version` establece una versión de paquete sin signo y `--strip-package-debug` elimina la información de archivos fuente y tablas de líneas. Estas opciones no pueden combinarse con `-e`, `-i`, `--check`, modo de vigilancia ni depuración. Consulte [Paquetes y distribución](packages.md).

El subcomando `aot` requiere un script fuente. El destino predeterminado es C++17 y
utiliza `-o`/`--output` para emitir una unidad de traducción. Utilice `--target=python` para emitir
código fuente independiente de Python 3.11-3.15, o `--target=csharp` para emitir código fuente de C# para
.NET 8/9. Python y C# admiten `--output-dir` y `--bundle-name` para lotes de código fuente;
`--manifest` está disponible para la salida de lotes de C#. El resultado es código fuente,
no un ejecutable enlazado. Consulte [AOT de C++](../../../../../Extensions/Language/Cpp/Resources/Docs/User/es-ES/aot.md), [AOT de Python](../../../../../Extensions/Language/Python/Resources/Docs/User/es-ES/aot.md)
y [AOT de C#](../../../../../Extensions/Language/CSharp/Resources/Docs/User/es-ES/aot.md).

`bindings validate` comprueba un catálogo, mientras que `bindings format` lo normaliza; este último puede usar `-o`/`--output` para escribir un nuevo archivo. Consulte [Enlaces del anfitrión](../../../../../Extensions/Language/Cpp/Resources/Docs/User/es-ES/bindings.md).

## Diagnósticos y variables de entorno

```powershell
veroscript --lang en-US --check script.vs
veroscript --version
```

Las variables de entorno comunes incluyen:

| Variable | Propósito |
| --- | --- |
| `VERO_PATH` | Rutas de búsqueda de módulos; `;` en Windows y `:` en Unix. |
| `VERO_STDLIB_PATH` | Raíces de búsqueda de la biblioteca estándar. |
| `VERO_CACHE_DIR` | Directorio de caché de bytecode. |
| `VERO_LANG` | Idioma de diagnóstico como cualquier etiqueta BCP 47 canónica cargada desde la raíz de catálogo actual. |
| `VERO_LOCALIZATION_DIR` | Raíz del catálogo de localización. |
| `VERO_MAX_CALL_DEPTH` | Límite total de profundidad de llamadas recursivas. |

Las opciones de línea de comandos sobrescriben la configuración de entorno correspondiente. Una configuración regional del sistema o de `VERO_LANG` no admitida recurre al inglés; un valor `--lang` explícitamente no admitido se rechaza como error de argumento. Utilice `veroscript --version` para inspeccionar la versión instalada.

Las raíces de localización utilizan el diseño `localization/<culture>/<component>.json`. Consulte [Localización de diagnósticos](../../../../../VeroScript/Resources/Docs/User/es-ES/localization.md) para ver la validación, el orden de búsqueda y los catálogos a nivel de módulo.

## Rutas y argumentos Unicode

En Windows, la CLI recibe argumentos Unicode del proceso y los convierte a UTF-8 antes del despacho. Por tanto, las rutas de scripts no ASCII, las rutas de módulos importados y los argumentos pasados a `main(string[] args)` conservan su texto. Los archivos fuente y los JSON de localización utilizan UTF-8; las herramientas que leen stdout o stderr redirigidos deben decodificar esos flujos como UTF-8.

## Selección de backend

<a id="cli-backend-policy"></a>

`vm`, `mixed` y `jit` seleccionan la política de ejecución, de forma independiente a la selección del backend JIT. Runtime no incluye JIT. Con un entorno de módulos instalado, omitir `--jit-backend` hereda `services.jit.backend`; una elección no establecida toma por defecto `auto`, que prueba los candidatos habilitados en orden ascendente de ID de backend y selecciona el primer backend compatible utilizable. `--jit-backend=auto` sobrescribe la configuración; `--jit-backend=none` desactiva JIT. También se puede seleccionar explícitamente un ID de backend, un archivo de biblioteca o un directorio; una selección explícita no válida informa un error. `auto` también informa sobre ID de candidatos no válidos o proveedores activos en conflicto para el mismo ID de backend. La selección automática requiere un entorno de módulos. Si JIT está desactivado o la selección automática no encuentra ningún backend utilizable, `mixed` utiliza la VM y `jit` forzado falla antes de la ejecución. Coloque las opciones de la CLI antes de la ruta del script. La depuración utiliza la VM. El código no compatible puede recurrir a la VM antes de la entrada; un fallo después de la entrada nunca vuelve a reproducir efectos secundarios.

Las reglas unificadas de selección automática, explícita y desactivada están documentadas en [Selección de backend de servicio](../../../../../VeroScript/Resources/Docs/User/es-ES/introduction.md#backend-selection).

```sh
veroscript --vm-backend=auto --jit-backend=auto main.vs
veroscript --jit-backend=none --backend=mixed main.vs
```

```text
veroscript --jit-backend="/path/to/Jit" --backend=mixed main.vs
```

## Extensiones de compilación de scripts

Consulte [Extensiones de compilación de scripts](../../../../../VeroScript/Resources/Docs/User/es-ES/standard-library/compiler.md#source-extension-activation).

<a id="cli-compiler-options"></a>

`--compiler-config <key=value>` añade una entrada de configuración de cadena; repítala para claves diferentes. Los valores no se analizan como JSON y se rechazan las claves duplicadas; `--compiler-instructions` y `--compiler-timeout` acotan el trabajo de las extensiones; `--no-compiler-imports` desactiva la activación desde el código fuente mientras las extensiones configuradas permanecen disponibles. Las extensiones usan la VM de compilación, con cancelación cooperativa y servicios restringidos; las importaciones ordinarias en tiempo de ejecución no otorgan autoridad de compilación. El código generado sigue obedeciendo las reglas normales del lenguaje. Las exportaciones independientes ejecutan código de negocio generado en lugar de conservar una VM de extensiones. Consulte la guía para desarrolladores para crear procesadores.

[Extensiones de compilación de scripts](../../../../../VeroScript/Resources/Docs/User/es-ES/standard-library/compiler.md)

El presupuesto total predeterminado de extensiones es de 1.000.000 de instrucciones de VM y 2.000 ms. Un valor cero desactiva el presupuesto correspondiente; los límites no interrumpen una devolución de llamada nativa bloqueante.

`install -r <file>` / `install --requirement=<file>`: [Archivos de lista de dependencias](../../../../../VeroScriptPackageManager/Resources/Docs/User/es-ES/index.md).

## Comandos de módulos nativos

Los comandos suministrados por un paquete instalado y habilitado con el rol nativo `cli` están disponibles directamente en su proyecto o entorno de componente seleccionado. Utilice los nombres reales de comandos y opciones suministrados por ese paquete. Seleccione otro proyecto con `--path <directory>` antes de las opciones del módulo.

Para una biblioteca local, repita `--cli-module <file>` según sea necesario. Las rutas relativas de biblioteca usan el directorio de inicio; el cargador acepta archivos de biblioteca, no búsquedas en directorios ni en PATH. Utilice `.dll` en Windows y el `.so`/`.dylib` correspondiente en Linux/macOS. Coloque las opciones de entorno/backend y los selectores de biblioteca antes de las opciones del módulo, luego el comando o script; los argumentos posteriores se reenvían sin cambios.

Los nombres de comandos de módulo tienen prioridad sobre los archivos con el mismo nombre; utilice `./name` para ejecutar dicho archivo. Los comandos/opciones integrados y los nombres registrados duplicados no pueden reemplazarse. Los comandos de módulo no pueden combinarse con los modos de comprobación, evaluación, REPL, vigilancia, depuración/DAP ni salida de bytecode. `--help` lista los comandos y opciones registrados; `<command> --help` muestra su uso sin configurarlo ni ejecutarlo. El registro sigue cargando el módulo nativo. La salida y las descripciones de los comandos provienen del módulo; `--lang` suministra a sus devoluciones de llamada el idioma seleccionado pero no traduce automáticamente su texto. La ayuda principal de la CLI y algunos mensajes de validación permanecen en inglés.

```text
veroscript my-command arg
veroscript --path ./project --my-option=value my-command arg
veroscript --cli-module ./my-cli-module.dll --my-option=value my-command arg
veroscript --cli-module ./my-cli-module.dll my-command --help
```

## Compilación paralela y caché incremental en disco (`CORE-09`, `CORE-11`)

Estas marcas se aplican a `--check` en archivos fuente que no son paquetes:

- `--compile-threads <n>`: Controla el paralelismo de compilación multinúcleo (`0` selecciona el límite automático `<= min(75% cores, 8)`, `1` fuerza la compilación explícita en un solo hilo y WebAssembly siempre es de un solo hilo). Las ejecuciones de un solo hilo y multihilo producen bytecode y orden de diagnósticos deterministas e idénticos byte a byte.
- `--incremental-cache <dir>`: Habilita la caché incremental local en disco `VSIC v3` (`mod_<sha256_24>.vsic`, cuota predeterminada de 64 MiB con expulsión por mtime, escrituras atómicas mediante renombrado temporal) para la reutilización entre procesos como `veroscript --check --incremental-cache <dir> main.vs`. Los fragmentos heredados `VSIC v1`/`v2` y cualquier discrepancia de contrato/versión, corrupción de fragmentos, procesadores con `Cacheable = false`, advertencias de compilación o directorios sin permiso de escritura invalidan automáticamente o recurren silenciosamente a la compilación en memoria sin alterar `VSBC`, `.vsapp`/`.vslib` ni la ABI de interoperabilidad C `0x102`.

```sh
veroscript --check --compile-threads 4 --incremental-cache /absolute/vsic-cache main.vs
```

<!-- docs-navigation -->

---

[Documentación de usuario](index.md) · [VeroScript](../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
