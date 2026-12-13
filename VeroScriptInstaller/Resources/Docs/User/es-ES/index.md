# Instalar y usar VeroScript

Elija el paquete correspondiente a su sistema operativo y arquitectura. El Runtime ejecuta scripts e incluye CLI, LSP y DAP; los productos SDK le permiten incrustar VeroScript en una aplicación anfitrión. Los instaladores instalan los componentes seleccionados. Los archivos portables pueden extraerse en el directorio de su elección.

Los instaladores de Windows y los ejecutables de mantenimiento incluidos preparados para VeroScript 0.7.1 no están firmados.

## Elegir un producto

| Producto | Uso |
|---|---|
| Runtime | Ejecutar scripts; CLI/LSP/DAP y biblioteca estándar |
| Core SDK | Encabezados, bibliotecas y paquete CMake del núcleo de C++ y Tooling |
| Interop SDK | ABI de C para anfitriones nativos o de otros lenguajes |
| C++ SDK | Adaptador de C++; requiere la compilación coincidente de Core SDK |
| C# SDK | Adaptador de .NET y tiempo de ejecución nativo Interop coincidente |
| Python SDK | Adaptador de CPython y herramientas de Python |
| WebAssembly SDK | Tiempo de ejecución WebAssembly y API de TypeScript para anfitriones JavaScript |

Runtime no instala un SDK. El instalador ofrece las herramientas, AOT y símbolos incluidos en su paquete. Obtenga la documentación y los ejemplos por separado en Resources. Los destinos de los SDK incluyen la versión por defecto, lo que permite instalaciones en paralelo. Las versiones de los productos pueden diferir; siga los requisitos de dependencias y ABI de cada SDK.

En `Release/<business-route>/<target>/<version>/`, elija `installers` para los instaladores de escritorio, `archives` para archivos portables de Runtime o módulos, `sdks` para los SDK de desarrollo, `packages` para paquetes del ecosistema y extensiones del editor, y `symbols` para símbolos de depuración. Las distribuciones compartidas usan `any`; el SDK portable de WebAssembly usa `wasm32`. Obtenga los módulos opcionales por separado; no disponen de instaladores independientes.

Para una colección de publicación indexada, abra `release-index.json` y siga la entrada de su destino hasta `indexes/<target>.json`. El índice de destino lista las versiones de producto disponibles y sus manifiestos. Para la distribución compartida de Resources, siga `any` en el índice raíz. Para el SDK portable de WebAssembly, siga `wasm32`. Elija las versiones de dependencias y compilaciones declaradas por el paquete que vaya a utilizar.

## Instalar, actualizar y reubicar

En Windows, ejecute el instalador `.exe`. En Linux, extraiga el `.tar.gz` y ejecute su programa; en macOS, abra el `.dmg` e inicie su `.app`. Siga el asistente: elija los componentes funcionales, elija el destino, configure las asociaciones de archivos cuando se ofrezcan, revise sus elecciones y luego instale. Utilice Siguiente y Atrás para moverse entre páginas; las listas de componentes más extensas usan páginas adicionales sin desplazar la ventana. La documentación y los ejemplos no son opciones de instalación. El instalador es autocontenido: el equipo de destino no necesita un .NET Runtime instalado por separado. La integración de Runtime en PATH está desactivada por defecto; abra un nuevo terminal después de activarla.

El instalador comprueba las raíces seleccionadas y predeterminadas en busca de registros válidos pertenecientes al mismo producto. Windows también comprueba los registros de VeroScript de este usuario y las rutas locales de Runtime. Puede buscar un registro `.veroscript-install.json`. Actualiza una instalación coincidente en el destino seleccionado, incluido un paquete recompilado de la misma versión. Las actualizaciones preservan los archivos creados por los usuarios. Un conflicto entre un archivo del nuevo paquete y un archivo del usuario produce un error; mueva el archivo en conflicto antes de reintentar. Desmarcar un componente opcional instalado elimina sus archivos administrados pero preserva los archivos del usuario. Desmarcar la opción de PATH elimina únicamente las entradas propiedad del registro de instalación.

Cuando se detecta una instalación existente, su registro proporciona valores predeterminados únicamente para las opciones de componentes, PATH y asociaciones de archivos admitidas que usted no haya editado. Las páginas de confirmación de actualización y desinstalación identifican explícitamente la eliminación de una entrada de PATH propia.

La raíz de instalación es el directorio padre seleccionado en el asistente, no un directorio de componente como `SDK/Core/<version>`. Los productos integrados usan directorios de componentes con versión: una versión diferente del producto puede instalarse junto a una anterior incluso bajo la misma raíz. Elija una instalación existente en la página de ubicación para revisar su reemplazo o para abrir su acción de desinstalación o recuperación. Deje esa selección en blanco para mantener una versión diferente junto a la nueva. Conserve una copia de seguridad de sus archivos antes de cambiar la raíz de instalación.

## Archivos nativos en tiempo de ejecución de Windows

Los paquetes de Windows incluyen las DLL de tiempo de ejecución de Visual C++ correspondientes junto a los programas y bibliotecas nativos. Extraiga el archivo completo o utilice el instalador, y conserve estas DLL y su archivo `licenses/MicrosoftVisualCpp/NOTICE.txt` junto al programa o biblioteca nativa correspondiente al desplegarlo. Copiar únicamente el ejecutable de un programa nativo, la DLL de Interop o la extensión de Python puede dejar atrás dependencias necesarias. El sistema operativo debe seguir proporcionando Universal CRT.

## Reparar y desinstalar

Cada raíz de componente instalado contiene `.veroscript-install.json`, que registra todas las ubicaciones de componentes de la instalación. Puede utilizarse cualquier registro válido dentro de un componente. El siguiente ejemplo supone que la raíz de Runtime es `D:\Apps\VeroScript`; sustitúyala junto con la ruta del EXE por sus ubicaciones reales:

Elija una operación a continuación. Sustituya las rutas de ejemplo del instalador y del registro por las suyas. Cada comando abre su ventana respectiva y se ejecuta únicamente tras su confirmación.

Solo reparar:

```powershell
$installer = 'D:\Downloads\VeroScriptRuntimeInstaller-0.7.1-win-x64.exe'
$record = 'D:\Apps\VeroScript\Runtime\0.7.1\.veroscript-install.json'
& $installer --repair-record $record
```

Solo desinstalar:

```powershell
$installer = 'D:\Downloads\VeroScriptRuntimeInstaller-0.7.1-win-x64.exe'
$record = 'D:\Apps\VeroScript\Runtime\0.7.1\.veroscript-install.json'
& $installer --uninstall-record $record
```

La reparación debe usar el paquete original del producto: la versión, la plataforma, la arquitectura y la huella digital del manifiesto deben coincidir con el registro instalado. Conserve el instalador original. La desinstalación no vuelve a leer la carga útil incrustada. Los modos de reparación y desinstalación no pueden especificarse juntos.

Las nuevas instalaciones de Windows aparecen para el usuario actual en Configuración → Aplicaciones → Aplicaciones instaladas. Esta entrada de desinstalación funciona sin conexión. Para una instalación anterior sin entrada, utilice el asistente o el comando de registro anterior.

La desinstalación elimina únicamente los archivos administrados, las entradas de PATH propiedad del instalador y los valores de asociación/icono que todavía pertenecen a esta instalación; se conservan los directorios que contienen archivos del usuario. Si una operación se interrumpió, abra la página de ubicación del instalador, seleccione la instalación afectada y elija Recuperar instalación antes de reintentar. No elimine manualmente `.veroscript-transaction-*.json`, los directorios de preparación ni los directorios de copia de seguridad para omitir la recuperación.

<a id="older-installations"></a>

Mantenga las instalaciones anteriores con las herramientas de la publicación original. La reparación también requiere el paquete original del producto. Si su transacción aún está pendiente, elija un directorio padre independiente para la nueva instalación, salvo que el nuevo instalador pueda verificar que el diario antiguo protege únicamente rutas no relacionadas.

<a id="retained-original-files"></a>

Si el instalador conserva archivos originales no administrados después de completar o recuperar una operación, el asistente muestra la ruta absoluta del directorio de copia de seguridad. Utilice esa ruta para encontrar los archivos originales.

## Usar Core SDK desde CMake

Añada la raíz del SDK extraído a `CMAKE_PREFIX_PATH`:

```cmake
find_package(VeroScript 0.7.1 CONFIG REQUIRED)
target_link_libraries(my_host PRIVATE VeroScript::VeroScript)
```

El destino importado de Core SDK proporciona los directorios de inclusión, el requisito de C++17 y las dependencias de enlace del sistema. Utilice el destino importado al configurar su anfitrión.

Core SDK proporciona `VeroScript::VeroScript` y `VeroScript::VeroScriptTooling`. Sus destinos importados propagan los requisitos de compilación de los encabezados públicos. El backend JIT es un módulo independiente; Core no exporta `VeroScript::asmjit`. Las bibliotecas de C++/AOT pertenecen al producto independiente de C++. Para un Core SDK desplegado mediante instalador, añada `<install-root>/SDK/Core/<version>` a `CMAKE_PREFIX_PATH`; `<install-root>` es el destino seleccionado en el asistente. Obtenga los ejemplos por separado; no se incluyen en el SDK portable ni en el instalador actual.

<a id="linux-package-manager-prerequisites"></a>

Al utilizar el paquete CMake `VeroScriptPackageManager` instalado desde la distribución de Core SDK para Linux, proporcione los encabezados de desarrollo y las bibliotecas de enlace de OpenSSL 3 para su arquitectura de destino. Esto incluye el ejemplo oficial `EmbedMinimal` cuando habilita el destino PackageManager. En AlmaLinux o RHEL, instale `openssl-devel`. Para una instalación de OpenSSL en una ubicación no estándar, establezca `OPENSSL_ROOT_DIR` en su prefijo de instalación.

## Usar C++ SDK desde CMake

El SDK de C++ es un producto independiente, pero su biblioteca estática y el Core SDK comparten una única ABI pública de C++. Añada tanto la raíz del Core SDK coincidente como el directorio `Runtime` del producto de C++ a `CMAKE_PREFIX_PATH`:

```cmake
find_package(VeroScriptCpp 0.7.1 EXACT CONFIG REQUIRED)
target_link_libraries(my_host PRIVATE VeroScript::VeroScriptCpp)
```

`VeroScriptCppConfig.cmake` solicita la versión exacta de Core SDK registrada cuando se compiló el paquete de C++ y verifica el identificador de compilación SHA-256 de la biblioteca Core. Esa versión de Core puede diferir de la versión del producto de C++. Utilice la dependencia de Core registrada en el manifiesto de publicación de C++; la coincidencia de números de versión por sí sola no establece compatibilidad de compilación. Añada `<cpp-package>/Runtime` para un paquete portable, o `<install-root>/SDK/Cpp/<version>/Runtime` para el diseño predeterminado del instalador. Solicite `COMPONENTS Tools Aot` cuando esos componentes opcionales estén instalados.

Utilice un conjunto coincidente de Core SDK y C++ SDK por cada directorio de compilación de CMake. Al cambiar a una compilación de SDK diferente, configure un directorio de compilación limpio con los nuevos prefijos del SDK.

Las herramientas de Core SDK descubren `assets/stdlib` y `assets/localization` empaquetados de forma relativa a `bin`. Para ejecutar un ejemplo de una distribución de Resources obtenida por separado, sustituya la ruta absoluta siguiente por su ubicación real:

```powershell
.\bin\veroscript.exe --bc-cache=off 'D:\Packages\Resources\Scripts\examples\standard_library_algorithms.vs'
```

Cuando el paquete de escritorio de C++ incluye la biblioteca compartida opcional, el directorio Runtime de C++ también sirve como prefijo para el [anfitrión compartido de C++](../../../../../Extensions/Language/Cpp/Resources/Docs/User/es-ES/embedding.md#shared-cpp-host). Compruebe que el paquete contenga la exportación CMake del anfitrión compartido antes de seleccionar esa ruta de integración.

## Documentación y ejemplos sin conexión

Obtenga por separado la distribución de Resources coincidente. Abra `Resources/Docs/README.md`, elija un idioma y siga los enlaces relativos a la referencia, los tutoriales y las notas de publicación. Un ZIP de documentación independiente utiliza `docs/README.md` dentro de su paquete extraído. Resources también suministra ejemplos de scripts en `Resources/Scripts/examples`. Los archivos de SDK y los instaladores actuales no incluyen componentes de documentación ni ejemplos. Las referencias de código fuente en línea requieren acceso a la red; los ejemplos pueden requerir el SDK y las dependencias coincidentes.

## Idioma del instalador

El instalador proporciona inglés, alemán, español, francés, italiano, japonés, coreano, portugués, ruso, chino simplificado y chino tradicional. Elija un idioma en la ventana o pase `--language` al inicio. Inicialmente sigue el idioma de la interfaz del sistema y utiliza el inglés cuando ningún idioma admitido coincide. Esto controla la interfaz del instalador; utilice `--lang` de la CLI o las API de idioma del SDK por separado para los diagnósticos de scripts. En este ejemplo de Windows, sustituya la ruta del instalador y la versión por su archivo descargado:

```powershell
& 'D:\Downloads\VeroScriptRuntimeInstaller-0.7.1-win-x64.exe' --language en-US
```

## Instalación en Linux/macOS

En Linux, extraiga el instalador `.tar.gz` coincidente `linux-x64` o `linux-arm64` y ejecute su programa. En macOS, abra el `.dmg` coincidente `macos-x64` o `macos-arm64` e inicie el instalador `.app` que contiene. Se requiere un escritorio gráfico. La reparación y la desinstalación aceptan los mismos modificadores de registro que en Windows. Los ejemplos siguientes utilizan Linux; en macOS, establezca `installer` en el `<installer>.app/Contents/MacOS/VeroScriptInstaller` original y omita `chmod` para una aplicación en una imagen de disco de solo lectura. Sustituya todas las rutas de ejemplo por las suyas. Conserve los permisos de ejecución al extraer archivos portables de Runtime/SDK. Extraiga ambos archivos juntos si el archivo incluye `VeroScriptInstaller.Payload.zip`.

Elija una operación a continuación. Sustituya las rutas de ejemplo del instalador y del registro por las suyas. Cada comando abre su ventana respectiva y se ejecuta únicamente tras su confirmación.

Solo reparar:

```bash
installer="$HOME/Downloads/VeroScriptRuntimeInstaller-0.7.1-linux-x64"
record="$HOME/Apps/VeroScript/Runtime/0.7.1/.veroscript-install.json"
chmod +x "$installer"
"$installer" --repair-record "$record"
```

Solo desinstalar:

```bash
installer="$HOME/Downloads/VeroScriptRuntimeInstaller-0.7.1-linux-x64"
record="$HOME/Apps/VeroScript/Runtime/0.7.1/.veroscript-install.json"
chmod +x "$installer"
"$installer" --uninstall-record "$record"
```

## Avisos de licencia

La [licencia MIT](../../../../../LICENSE) completa del proyecto está incluida en esta documentación. Los avisos de dependencias del instalador están disponibles a través del instalador descargado. Ejecute cualquiera de las opciones de aviso por sí sola; imprime el aviso original y sale sin abrir la ventana de instalación. Sustituya la ruta de ejemplo por su archivo descargado. El texto del aviso conserva su idioma original; `--language` selecciona por separado la interfaz de instalación.

El ejemplo utiliza temporalmente UTF-8 para que los caracteres del aviso se muestren correctamente en Windows PowerShell 5.1 y luego restaura la codificación original del terminal.

```powershell
$installer = 'D:\Downloads\VeroScriptRuntimeInstaller-0.7.1-win-x64.exe'
$noticeEncoding = [Console]::OutputEncoding
try {
	[Console]::OutputEncoding = [Text.UTF8Encoding]::new($false)
	& $installer --license | Out-Host
	& $installer --third-party-licenses | Out-Host
}
finally
{
	[Console]::OutputEncoding = $noticeEncoding
}
```

<a id="file-associations"></a>

## Asociaciones de archivos en Windows

Cuando un instalador de Windows incluye Runtime y los iconos correspondientes, seleccionar Runtime habilita las opciones opcionales de asociación de archivos. Una nueva instalación las deja desactivadas. Registre `.vs` o `.vsapp` para ejecutarlos con ese Runtime, o solicite únicamente el icono de `.vspkg`. Abrir un archivo `.vs` o `.vsapp` asociado lo ejecuta; la opción de `.vspkg` no ejecuta ni instala un paquete.

El registro añade un controlador por usuario e iconos. Elija usted mismo la aplicación predeterminada en Configuración de Windows; registrar un controlador no asigna el valor predeterminado del sistema. La acción opcional de configuración solicita esa página tras una instalación correcta, y la página de resultados informa si no pudo abrirse o si el registro fue incompleto. Windows puede mostrar el icono de la aplicación predeterminada que usted seleccionó.

Las actualizaciones reutilizan las opciones de asociación registradas salvo que las edite. Desmarcar una opción, reparar, revertir y desinstalar preservan los registros no relacionados y las ediciones posteriores del usuario; solo pueden eliminarse o restaurarse los valores sin cambios propiedad de esta instalación. Otras plataformas y los paquetes sin los archivos de Runtime requeridos no ofrecen estas opciones.

El icono de `.vspkg` se añade únicamente cuando aún no hay ningún icono registrado. Desmarcar la opción de aplicación predeterminada solo cancela la solicitud de Configuración de esta operación; no restablece una elección ya confirmada en Windows. La desinstalación no edita registros protegidos de aplicaciones predeterminadas ni garantiza la restauración de un valor predeterminado anterior. Los registros antiguos sin propiedad de asociaciones no realizan ninguna limpieza de asociaciones.

<!-- docs-navigation -->

---

[Documentación de usuario](index.md) · [VeroScript](../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
