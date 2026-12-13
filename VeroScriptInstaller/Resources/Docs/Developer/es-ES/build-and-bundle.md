# Contrato de compilación y lotes del instalador

## Productos de compilación

La aplicación y la herramienta del instalador apuntan a .NET 10 y consumen `VeroScriptInstaller.Core`. La aplicación gráfica incrusta sus catálogos de localización como recursos y normalmente lleva el lote como contenido autoextraíble dentro del ejecutable. La herramienta compila o inspecciona el archivo del lote sin el anfitrión gráfico.

Todos los comandos siguientes se ejecutan desde la raíz del repositorio. Compile y ejecute el ejecutable de
regresión del instalador con:

`VeroScriptInstaller/global.json` selecciona el SDK de .NET `10.0.100` con avance automático `latestFeature`. Inicie los fragmentos desde la raíz del repositorio; su `Push-Location` hace que la resolución del SDK utilice el directorio Installer.

```powershell
Push-Location VeroScriptInstaller
try
{
	dotnet build App/VeroScriptInstaller.csproj -c Release -warnaserror
	dotnet build Tool/VeroScriptInstaller.Tool.csproj -c Release -warnaserror
	dotnet run --project Tests/VeroScriptInstaller.Tests.csproj -c Release
}
finally
{
	Pop-Location
}
```

El proyecto Tests es un ejecutor de pruebas de consola; utilice `dotnet run`, no un resultado supuesto de
descubrimiento de `dotnet test`. Compilar App por sí solo no incrusta una carga útil de publicación;
utilice un script de empaquetado para el instalador distribuible.

## Publicación completa de Windows

La canalización completa admite Release para `win-x64` y `win-arm64`. Requiere CMake, una instalación compatible
de MSVC, los SDK de .NET 8/9 para el conjunto completo de productos, Node.js/npm, dependencias de prueba
Web y Emscripten para recompilar WebAssembly. Prepare las dependencias de prueba Web con `npm ci` en
`Extensions/Platform/WebAssembly/VeroScriptWebAssembly`; las pruebas básicas de navegador también necesitan
un navegador disponible (por ejemplo, Playwright Chromium).

```powershell
.\Resources\Tools\Packaging\package-veroscript-all.ps1 `
  -ConfigurePreset windows-msvc-vs2026 -Runtime win-x64
```

Para Windows ARM64, utilice `-Runtime win-arm64` con un ajuste preestablecido coincidente como `-ConfigurePreset windows-msvc-vs2026-arm64`, e instale las herramientas MSVC ARM64 y el SDK de Windows. La publicación completa ejecuta comprobaciones de ejecución nativas, incluida la matriz de wheels de Python, por lo que debe usar un anfitrión Windows ARM64 nativo con todos los intérpretes CPython ARM64 requeridos. La compilación cruzada de artefactos nativos en x64 no completa esas comprobaciones. `win-arm64` denota ARM64 nativo, no ARM64EC ni x64 emulado.

Seleccione el ajuste preestablecido que coincida con Visual Studio, u omítalo para la selección automática. `-OutRoot` toma `Release` por defecto. Consulte [publicaciones de negocio](release-layout.md) para ver versiones independientes, diseño de salida, manifiestos y publicación.

`-SkipBuild` omite la recompilación de salidas nativas y Web, pero sigue publicando las
aplicaciones e instaladores administrados y validando el SDK de WebAssembly preparado. Utilícelo únicamente cuando se sepa que
esas salidas nativas/Web existentes coinciden con el código fuente y la configuración previstos.
No es una verificación de compilación limpia. La publicación normal contiene:

- Archivos e instaladores en los directorios de versión independientes de Runtime, CoreSDK, Interop, Cpp, CSharp, Python y WebAssembly.
- Símbolos nativos comunes en CoreSDK y recursos sueltos en Resources.
- Manifiestos y sumas de comprobación por destino de negocio e índices de colección.

Los artefactos usan `Release/<business-route>/<target>/<version>/`, con `archives/`, `sdks/`, `packages/`, `installers/` y `symbols/` creados según sea necesario dentro de cada versión. Las distribuciones compartidas usan `any`; los SDK de WebAssembly usan `wasm32`. Los archivos intermedios de compilación permanecen en `build/` y `.tmp/`. Consulte [reglas de publicación](release-layout.md) para bloqueos, limpieza de versiones y reversión.

## Dependencias nativas en tiempo de ejecución de Windows

El empaquetado Release de MSVC instala las DLL redistribuibles de la cadena de herramientas seleccionada mediante `vs_install_windows_runtime`. El componente `VeroScriptWindowsRuntime` suministra la raíz de Runtime; Interop, las herramientas de C++ y Python utilizan sus componentes de instalación correspondientes. El ensamblaje de paquetes también coloca las DLL junto a los puntos de entrada nativos en los diseños de SDK y de tiempo de ejecución administrado. Utilice los archivos redistribuibles de la cadena de herramientas, no DLL copiadas desde directorios del sistema; el CRT de depuración y Universal CRT no se incluyen.

El verificador de publicaciones comprueba la arquitectura nativa y exige `msvcp140.dll` y `vcruntime140.dll` junto a cada punto de entrada nativo distribuido, además de `vcruntime140_1.dll` para destinos x64. ARM64 utiliza su CRT nativo y excluye el archivo `vcruntime140_1.dll` de x64 suministrado en el componente redistribuible ARM64. También exige `licenses/MicrosoftVisualCpp/NOTICE.txt` en ese directorio. Conserve el archivo fuente `Resources/Tools/CMake/WindowsRuntimeNotice.txt` como un aviso de terceros independiente; la licencia MIT del proyecto no lo sustituye. Las dependencias faltantes hacen fallar la publicación, y la ausencia de redistribuibles de MSVC hace fallar la configuración de wheels de Windows. Universal CRT sigue siendo un requisito previo del sistema operativo.

## Requisitos previos de publicación de Python

Cuando se selecciona Python para una publicación completa, prepare la matriz completa de intérpretes CPython 3.11–3.15 antes de invocar la canalización. `-SkipBuild` / `--skip-build` sigue compilando y validando los wheels y la distribución de código fuente. Consulte el [contrato de matriz de Python](../../../../../Extensions/Language/Python/Resources/Docs/Developer/es-ES/toolchain-and-packaging.md) para la selección de intérpretes, la verificación previa y la distinción entre las ABI de los wheels y la ABI nativa única del SDK.

## Contrato de entrada del lote

El manifiesto del lote es la fuente de la identidad del producto, la plataforma y la
arquitectura, los ID de componentes, las rutas relativas de archivos, los hashes y los componentes de producto
seleccionables. El instalador no debe reconstruir el contenido de la publicación desde
el árbol del repositorio actual durante la instalación o la reparación.

Un lote del instalador es un directorio expandido que contiene `manifest.json` y
`payload/`. Es diferente de un ZIP portable de tiempo de ejecución o SDK. Compílelo, verifíquelo y
archívelo con Tool; los nombres `--source-*` deben coincidir con el perfil seleccionado:

```powershell
Push-Location VeroScriptInstaller
try
{
	$tool = 'Tool/VeroScriptInstaller.Tool.csproj'
	dotnet run --project $tool -c Release -- build-bundle --output ../.tmp/runtime-installer-bundle --version 0.7.1 --profile runtime --source-runtime D:/Packages/Runtime
	dotnet run --project $tool -c Release -- verify --bundle ../.tmp/runtime-installer-bundle
	dotnet run --project $tool -c Release -- pack-bundle --bundle ../.tmp/runtime-installer-bundle --output ../.tmp/runtime-installer-bundle.zip
}
finally
{
	Pop-Location
}
```

`D:/Packages/Runtime` en el ejemplo anterior es un marcador de posición para una carga útil de tiempo de ejecución preparada,
incluidos los archivos requeridos de CLI/LSP/DAP, biblioteca estándar y localización.
Consulte [definiciones de productos](../../../Examples/Products/README.md) para productos personalizados y el
publicador genérico de un solo producto.

## Transporte de lotes de archivo único

`App/InstallerBundleContent.targets` divide `InstallerBundleArchive` en un máximo de 32 partes de contenido, cada una de un tamaño no superior a 1 GiB, denominadas `VeroScriptInstaller.EmbeddedBundle.zip.0000` y números sucesivos. El publicador de archivo único incluye estas partes con `IncludeAllContentForSelfExtract`; no son descargas independientes. Los metadatos del ensamblado registran `VeroScriptInstaller.BundleSha256` para el ZIP completo y `VeroScriptInstaller.BundlePartCount`.

`EmbeddedInstallerBundle` abre las partes extraídas, rechaza enlaces y recuentos o tamaños no válidos, comprueba el SHA-256 del ZIP completo y expone un flujo posicionable sin almacenar en búfer todo el archivo ni copiarlo en otro ZIP. En Linux el lote expandido usa `AppContext.BaseDirectory/VeroScriptInstaller.Unpack`; en el resto de plataformas usa `Path.GetTempPath()/VeroScriptInstaller`. La extracción del lote y la validación del manifiesto siguen aplicándose. El destino de publicación rechaza un ejecutable de archivo único ausente o vacío; estas protecciones no demuestran que un instalador grande haya superado la aceptación en el destino.

Los fallos normalmente eliminan el directorio propio de preparación de la publicación. `-KeepFailedStage` en el publicador completo de Windows o `--keep-failed-stage` en el publicador completo de Unix conserva una preparación fallida e imprime su ruta para diagnóstico. La preparación correcta se sigue eliminando. Los archivos conservados son candidatos; vuelva a comprobar el código fuente, la configuración y los hashes antes de cualquier reutilización.

## Verificación y firma opcional

Un lote incrustado y un lote externo deben pasar la misma validación de manifiesto, ruta,
hash, componentes y plataforma. Un cambio de compilación que modifique el
diseño de archivos, la huella digital del manifiesto o el esquema del registro de instalación requiere
actualizar conjuntamente las pruebas de reparación, reubicación, desinstalación y empaquetado.

Los cambios en la API pública también deben actualizar el contrato de carga útil de componentes. El componente
Core actual requiere los encabezados públicos general, JIT, de valores y de VM; C++
requiere su encabezado de sesión y su paquete CMake; y el tiempo de ejecución de Python en Windows
requiere su punto de entrada de paquete, stub de tipos, marcador `py.typed` y DLL de Interop.
El verificador final de publicación comprueba además los marcadores de la API de caché de sesión en
los archivos de Core/C++/Interop/Python y en los ensamblados de marco de destino de C# tanto sueltos como contenidos en NuGet.
También requiere cada paquete NuGet/de símbolos de C#,
además de ambas variantes del SDK de WebAssembly y sus declaraciones.
Estas comprobaciones hacen fallar intencionadamente un paquete ensamblado a partir de salidas obsoletas anteriores a la API.

La canalización de empaquetado ejecuta `--verify-localization` y
`--verify-embedded-bundle` en el ejecutable producido, incluso después del
paso de firma opcional. Compruebe los códigos de salida: estos modificadores realizan autocomprobaciones,
no una instalación interactiva ni una prueba manual de aceptación de GUI.

La verificación de localización comprueba cada catálogo integrado registrado, cada perfil de
producto y sus claves de recursos de componentes, los valores no vacíos y los marcadores de posición de formato
coincidentes. También ejercita superposiciones externas parciales, el cambio de idioma para
progreso, resultados y fallos comunes, y el respaldo de escritura china con un conjunto fijo
de catálogos. Las traducciones integradas faltantes no pueden pasar silenciosamente recurriendo al inglés.

Las claves de recursos de localización forman parte de la huella digital del manifiesto. Recompile lotes
y ejecutables del instalador juntos al modificarlas. Conserve el instalador
original para reparar una instalación existente: un paquete recompilado de la misma versión
con una huella digital diferente se rechaza intencionadamente para la reparación. El modo normal de actualización
permite instalar el paquete recompilado sobre la misma versión.

La firma es opcional para la publicación actual. Sin un certificado configurado,
los scripts de Windows muestran una advertencia y continúan. Para activar la firma obligatoria más adelante, configure
`VEROSCRIPT_SIGNING_CERTIFICATE_THUMBPRINT` y `VEROSCRIPT_TIMESTAMP_SERVER`,
y luego use `-RequireSignedInstallers` para la canalización completa o `-RequireSignature`
para un script de un solo producto. Las sumas de comprobación finales se generan después de la firma. La
canalización completa pasa `-RequireSignedInstallers` a su verificador final de publicación;
use ese modificador también allí cuando verifique una publicación preparada de forma independiente. Exige
que cada instalador publicado tenga un estado Authenticode `Valid`.

Compile la publicación completa de Windows manualmente con
`Resources/Tools/Packaging/package-veroscript-all.ps1`.
Para Linux/macOS, utilice `Resources/Tools/Packaging/package-veroscript-all.sh`
en un anfitrión nativo coincidente y valide los directorios de publicación de negocio de la plataforma seleccionada. Las comprobaciones independientes de
Windows por sí solas no certifican la salida de Unix. Consulte el
[procedimiento de validación de publicaciones](release-validation.md) para ver las comprobaciones requeridas y los límites de plataforma,
la [guía de usuario](../../User/es-ES/index.md) para instalación gráfica, reparación y desinstalación,
y [automatización](automation.md) para los comandos de instalación y reubicación de Tool.

## Publicaciones nativas de Linux/macOS

Las publicaciones completas y los componentes independientes siguen las [reglas de publicación de negocio](release-layout.md). Los archivos nativos de Runtime/SDK preservan los modos ejecutables en `.tar.gz`; WebAssembly sigue usando ZIP. Los instaladores de Linux usan `.tar.gz`; los instaladores de macOS usan `.dmg` con una aplicación `.app` estándar. Los instaladores son autocontenidos. Linux respeta una variable `XDG_DATA_HOME` absoluta. La ABI de Python y la compatibilidad con Linux dependen del entorno de compilación registrado.

```bash
bash Resources/Tools/Packaging/package-veroscript-all.sh --target linux-x64
python3 Resources/Tools/Packaging/verify-veroscript-release.py \
  --release-directory Release --target linux-x64
```

`target`: `linux-x64`, `linux-arm64`, `macos-x64`, `macos-arm64`.

Para el ensamblaje cruzado de escritorio, incluido `win-x86`, utilice `Resources/Tools/Packaging/package-veroscript-desktop-cross.py --help` y proporcione una compilación real del destino con dependencias coincidentes. La verificación de compilación/archivo y la aceptación en tiempo de ejecución en el destino se registran por separado.


## Paquetes de documentación y vistas integradas

Consulte [Mantenimiento de la documentación — Validación y publicación](../../../../../Resources/Docs/Developer/es-ES/index.md#integrated-publication-views).

Las publicaciones completas publican la vista de usuario a través de Resources en `Resources/Docs/`, junto a `Resources/Scripts` y `Resources/Assets`. Los archivos e instaladores actuales de Runtime/SDK/extensiones omiten la documentación redactada y los ejemplos. Lea `release-layout.md` en la guía para desarrolladores del instalador para conocer la política de carga útil.

Las guías de entrada compartidas, Descripción general, Estándares y Tutoriales permanecen bajo Resources/Docs; los originales detallados permanecen en el directorio Resources/Docs de cada módulo. La publicación ensambla y verifica una colección temporal `.tmp/docs-collection-*` y luego la elimina. No se conserva ninguna colección generada en el código fuente de Docs.

## Avisos de licencia incrustados

El proyecto Core incrusta el archivo `LICENSE` completo del repositorio y `VeroScriptInstaller/Resources/Licenses/THIRD-PARTY-NOTICES.txt`. App y Tool aceptan `--license` o `--third-party-licenses` como un único argumento independiente y salen antes de la inicialización de la GUI o del lote. Estos avisos son texto de recurso original, no catálogos de localización; no los traduzca ni los acorte. Los publicadores de Windows y Unix comparan ambas salidas de comandos con los avisos fuente antes de publicar un instalador. Actualice las [fuentes de avisos y registro de mantenimiento](../../../Licenses/README.md) con los cambios de dependencias, recompile el ejecutable y vuelva a ejecutar ambas comprobaciones de avisos. Un instalador anterior conserva sus avisos incrustados previos.

La creación de productos personalizados utiliza Tool con `--definition`; el publicador de negocio de PowerShell requiere un nombre de negocio de VeroScript configurado. `InstallerProductDefinition.ReleaseGroup` (`releaseGroup` en JSON) igual a `Modules` rechaza la creación de nuevos instaladores o lotes. Consulte la guía de definición de productos para un ejemplo completo de carga útil personalizada y la política independiente de archivos de módulos.

- [Diseño de publicación y reglas de distribución](release-layout.md)

<a id="publication-paths"></a>

`veroscript_business_release.guard_tree` rechaza raíces y entradas de publicación con enlaces. Solo en macOS, permite `/tmp`, `/var` y `/etc` propiedad de root como ancestros cuando sus destinos resueltos son exactamente `/private/tmp`, `/private/var` y `/private/etc`. Esto permite rutas temporales de publicación ordinarias sin admitir una raíz de salida enlazada ni enlaces dentro de la colección publicada. Conserve la distinción entre ancestro y raíz al modificar las comprobaciones de rutas.

## Descargas de instaladores independientes

Utilice `package-veroscript-installer.ps1` para un instalador de Runtime de Windows y `package-veroscript-installer.sh` en un anfitrión Linux o macOS coincidente. Con la salida administrada predeterminada, el archivo fuente de Runtime se lee desde `Release/Runtime/<target>/<version>/archives/`. Se puede suministrar una carga útil expandida preparada mediante `-RuntimePackageDir` o `--runtime-package-dir`. Los nombres de descarga siguen el patrón `VeroScript<business>Installer-<version>-<target>` con `.exe` en Windows, `.tar.gz` en Linux y `.dmg` en macOS. Linux publica un archivo que contiene el ejecutable y macOS publica una imagen de disco que contiene la aplicación. Siga la [validación de descargas de instaladores](release-validation.md#installer-download-validation) para la auditoría de carga útil incrustada. Las descargas grandes de Linux pueden añadir el ZIP adyacente fijo, verificado contra el SHA-256 del ensamblado del instalador.

## Entradas de iconos de ejecutables de Windows

Las compilaciones de Windows de `veroscript`, `veroscript-runtime`, `veroscript-launcher`, `veroscript-lsp` y `veroscript-dap` incrustan `Resources/Assets/icons/veroscript-icon.ico` mediante el auxiliar fuente de CMake `vs_use_product_icon`. Las declaraciones de destinos de la CLI se acogen con `PRODUCT_ICON`. Estos destinos ejecutables requieren el lenguaje RC y un compilador de recursos de Windows. El proyecto raíz descubre y habilita RC cuando está disponible. Un proyecto padre que reutilice el auxiliar fuente debe habilitar RC para sus destinos ejecutables de Windows. Los perfiles de solo biblioteca pueden configurarse sin RC.

Los cambios en el archivo ICO requieren recompilar los ejecutables afectados. `VeroScriptProductIcon.rc.in` registra el SHA-256 del icono para que los cambios generados en la entrada RC también disparen recompilaciones incrementales en Visual Studio. Mantenga las marcas de C/C++ separadas de RC. La aplicación Installer consume por separado el ICO y el PNG de 256 px a través de sus recursos de proyecto, y el lote del instalador de macOS usa ICNS. La [guía de recursos](../../../../../Resources/Assets/icons/README.md) recoge los detalles de generación y formato. `python Resources/Tools/Packaging/veroscript_icons.py check --require-tracked` comprueba los archivos fuente mantenidos. Las auditorías de publicación pueden leer grupos de iconos PE de Windows y comparar sus fotogramas con el ICO mantenido en cualquier anfitrión de compilación, sin lanzar el ejecutable de destino. Registre por separado la presentación real en el shell y la aceptación en la plataforma de destino.

<!-- docs-navigation -->

---

[Documentación para desarrolladores](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/es-ES/index.md)

Idioma: [en-US](../en-US/build-and-bundle.md) · [de-DE](../de-DE/build-and-bundle.md) · [es-ES](build-and-bundle.md) · [fr-FR](../fr-FR/build-and-bundle.md) · [it-IT](../it-IT/build-and-bundle.md) · [ja-JP](../ja-JP/build-and-bundle.md) · [ko-KR](../ko-KR/build-and-bundle.md) · [pt-BR](../pt-BR/build-and-bundle.md) · [ru-RU](../ru-RU/build-and-bundle.md) · [zh-CN](../zh-CN/build-and-bundle.md) · [zh-TW](../zh-TW/build-and-bundle.md)
