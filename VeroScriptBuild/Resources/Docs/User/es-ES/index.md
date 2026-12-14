# Compilar y empaquetar aplicaciones

`--build-file <file>` selecciona cualquier nombre de archivo de configuración utilizando una ruta absoluta o una ruta relativa al directorio de inicio del comando. Sin `--path`, su directorio padre pasa a ser la raíz del proyecto; con `--path`, las entradas de configuración permanecen relativas a esa raíz seleccionada. El nombre de archivo predeterminado es `veroscript-build.json`.

El servicio opcional `VeroScriptBuild` ejecuta un grafo estricto de `veroscript-build.json`. Las rutas dentro de la configuración son relativas a la raíz del proyecto seleccionada explícitamente. Las rutas de la CLI son relativas al directorio de inicio; ningún comando cambia el directorio del proceso.

`--profile <name>` selecciona un perfil declarado en `profiles`; el valor predeterminado es `release`. `--target <name>` selecciona un destino y puede repetirse. Sin una selección explícita de destinos, se aplican los `defaultTargets` configurados.

```sh
veroscript build --path /absolute/project --plan --json
veroscript build --path /absolute/project --build-file /absolute/config/release.json --plan --json
veroscript build --path /absolute/project
veroscript build --path /absolute/project --target application --profile release
veroscript /absolute/project/dist/release/portable/application/sample.vsapp
```

`--plan` valida las referencias y congela las entradas sin ejecutar procesadores, pasos personalizados, ganchos de instalación ni subprocesos. `--allow-process` y `--allow-script` autorizan los pasos personalizados correspondientes únicamente durante la ejecución. La compilación no instala dependencias: instale y bloquee primero el proyecto cuando se requieran paquetes. Ejecute una aplicación desplegada con su entorno explícito en lugar de superponer un proyecto actual no relacionado.

Destinos: `library` produce un `.vslib`; `application` produce un `.vsapp` (compilado o de código fuente); `distribution` produce un `.vspkg` o `.zip` instalable; `deployment` exporta un entorno ya instalado; `bundle` combina una aplicación y componentes opcionales; `custom` ejecuta un proveedor registrado explícitamente o un proceso/script autorizado; `group` selecciona dependencias. Las referencias de dependencia utilizan `{ "target": "library", "output": "main" }`; los miembros de árbol de código fuente añaden `"path": "main.vs"`.

La validación de la aplicación durante una compilación utiliza el destino de compilación seleccionado, incluidas su plataforma y ABI, en lugar de la identidad de la máquina de compilación. Esto permite preparar otro destino cuando sus componentes declarados están disponibles; los componentes nativos resultantes siguen requiriendo validación y ejecución en ese destino.

El proyecto incluido en el repositorio `Resources/Examples/hello` compila una biblioteca, aplicaciones compiladas y de código fuente, publicaciones en directorio y ZIP, y una distribución de instalación. Copie el proyecto a una ubicación con permiso de escritura antes de ejecutarlo. Las salidas con nombre se ubican en `dist/<profile>/<target-identity>/<target>/`; la identidad portable es `portable`. Los directorios de publicación pertenecen a sus recibos de compilación. Nunca se sobrescriben archivos ajenos ni modificados. Mantenga vivas las concesiones de artefactos devueltas mientras los consumidores nativos las utilicen.

Los pasos en caché requieren configuración sin cambios, entradas congeladas, contenido ascendente, identidad del proveedor y hashes de salida idénticos. Las cachés de pasos personalizados necesitan una declaración determinista explícita y una identidad de cadena de herramientas. La compilación sensible a criptografía o confianza y los procesadores de compilación dinámicos se ejecutan de nuevo de forma conservadora. Un plan obsoleto falla; obtenga un nuevo plan tras modificar las entradas. Cada destino se publica de forma atómica en el mismo volumen; un destino que falle posteriormente no revierte los destinos independientes ya completados.

Un paso de proceso recibe un ejecutable y un arreglo de argumentos sin shell. Los argumentos pueden referirse a un objeto de entrada/salida con nombre. Un paso de script dispone de `build_read_text(input, relative)`, `build_write_text(output, relative, text)` y `build_message(text)`. Las importaciones se restringen al directorio del script, a los directorios de entrada declarados y a las raíces explícitas de la biblioteca estándar. Los servicios de sistema de archivos, entorno, consola, tareas, direcciones y no determinismo de la biblioteca estándar están desactivados; se aplican los límites de instrucciones, tiempo, profundidad, memoria y numéricos de la VM. Los proveedores nativos y los procesos nativos son capacidades de confianza del anfitrión, no un entorno aislado del sistema operativo.

El tiempo de ejecución, el entorno de dependencias y el lanzador son independientes. Las aplicaciones de código fuente necesitan el uso de despliegue `["runtime", "compile"]`; las aplicaciones compiladas normalmente necesitan `["runtime"]`. `bundle.runtime` utiliza un componente `veroscript-runtime.json` verificado y copia únicamente los archivos de tiempo de ejecución listados en él. Nunca copia un SDK completo. Un lanzador generado utiliza una plantilla de arranque coincidente explícita; no se realiza ninguna búsqueda en PATH ni invocación del compilador. Un lanzador PE/ELF de archivo único contiene el mismo contenido ZIP y materializa los componentes nativos en una caché propia verificada. Los envoltorios Mach-O o específicos de plataforma requieren un proveedor personalizado. Las dependencias nativas específicas de destino requieren salidas de aplicación independientes para cada plataforma/ABI; el contenido portable de scripts puede compartirse.

Esquema: `Resources/Schemas/veroscript-build.schema.json`. La carga, el cifrado y la confianza de aplicaciones se describen en el módulo Application. La protección de compilación referencia las claves por ID/versión; no incluya secretos en los archivos de compilación. `--crypto-library <absolute-library> --keyring <absolute-file>` configuran el servicio nativo opcional. Los archivos de llavero son secretos del anfitrión y no deben copiarse en las publicaciones. El comando `publish` del registro acepta distribuciones de instalación, no contenedores de aplicación.

Las aplicaciones de código fuente se validan frente al contenido distribuido antes de la publicación. Se conservan las definiciones portables, las macros de función y las importaciones implícitas. Se rechazan las rutas de búsqueda de importación o de biblioteca estándar de desarrollo en modo fuente: utilice archivos/módulos junto con un entorno de tiempo de ejecución explícito. Materialice las superposiciones del editor como entradas de código fuente generadas. `Resources/Examples/generated` demuestra un generador de scripts restringido y referencias tipadas a árboles de código fuente. Las aplicaciones en directorio y de archivo único utilizan firmas de contenido; la firma nativa es un paso independiente.

Reensamblar una aplicación firmada requiere una política de firma explícita para el nuevo contenido.

Los inventarios de tiempo de ejecución de Windows conservan los redistribuibles de MSVC preparados y su aviso. Los paquetes de directorio/ZIP con tiempo de ejecución incluido también colocan estas bibliotecas junto al lanzador. Los lanzadores de archivo único siguen cumpliendo los requisitos del cargador nativo: una compilación con CRT dinámico requiere el VC++ Redistributable correspondiente en el destino; utilice una compilación de código fuente coherente con CRT estático para los componentes nativos cuando sea necesario eliminar ese requisito previo.

Los anfitriones incrustados que ejecutan pasos `script` deben proporcionar explícitamente una VM mediante `FServices::Compile.ScriptCompileExtensions.VmBackendFactory` o `VmBackendPath`; estas opciones son excluyentes. La falta de configuración informa `script-vm`. El comando de compilación de escritorio utiliza su VM de producto conservando los controles existentes de permisos, instrucciones, plazos, cancelación y memoria. Los cambios en la ruta o el contenido de la VM invalidan los recibos de generadores; las fábricas personalizadas necesitan un `FServices::Identity` estable para reutilizar las cachés de pasos de script.

<a id="embedding-build-service"></a>

## Incrustación del servicio de compilación

Utilice `FBuildRequest::SourceScanExcludedDirectories` para omitir nombres de directorios hoja durante el análisis recursivo. `AdditionalSourceExtensions` añade extensiones individuales con un punto inicial opcional. La coincidencia sigue las reglas de identidad de rutas del sistema de archivos del anfitrión. Las entradas explícitas y sus dependencias reales siguen pasando por la validación de compilación.

Llame a `FBuilder::InspectApplication` sobre un plan para una única aplicación compilada con una entrada de código fuente directa y sin política de firma ni cifrado en el destino o sus archivos. Si tiene éxito, compruebe `Route`. `Declarations` devuelve información de declaraciones sin validar los cuerpos de funciones ordinarias ni publicar artefactos de compilación. `StandardBuild` ejecuta la compilación normal y puede publicar sus salidas. Para `Declarations`, conserve `PlanIdentity` y `Declarations.InputSnapshot`, cuando estén disponibles. `CanReuseApplicationInspection` comprueba el plan coincidente y las resoluciones actuales de entrada e importación. Las superposiciones de código fuente y los proveedores dinámicos que no pueden demostrar entradas estables se pueden inspeccionar, pero impiden la reutilización.

Para proporcionar un escritor de paquetes, establezca `FServices::WriteModulePackage`. Escriba una biblioteca Core estándar o una imagen de aplicación únicamente en la ruta de preparación `OutputPath` proporcionada. Utilice las `Options` suministradas y llame a `TrackInput` con una ruta absoluta antes de leer otra entrada. Mantenga el estado de la devolución de llamada en `Owners`. Build verifica la imagen y prepara las aplicaciones en preparación mediante los servicios de Application proporcionados antes de la publicación. Para permitir la reutilización de recibos para un escritor determinista, habilite `bModulePackageWriterDeterministic` y asigne a `Identity` un valor estable que cubra la configuración del escritor y del proveedor.

## Aprovisionamiento externo bloqueado de escritorio y actualización incremental de recursos

- **Aprovisionamiento externo bloqueado (`bundle.environment`)**: Las compilaciones de escritorio admiten `"environment": {"mode": "external", "provision": "locked"}` en un destino concreto no portable (por ejemplo `"platform": "host"`). La raíz del proyecto debe contener `veroscript-project.json` y `veroscript.lock`, y cualquier archivo de dependencias empaquetado localmente referenciado para instalaciones sin conexión tiene su resumen verificado durante la compilación:

```json
{
	"format": "veroscript-build",
	"formatVersion": "0.1.1",
	"platform": "host",
	"defaultTargets": ["ext_locked"],
	"targets": {
		"app": { "kind": "application", "entry": "main.vs", "packageName": "demo.locked.app", "output": "app.vsapp" },
		"ext_locked": {
			"kind": "bundle",
			"application": { "target": "app", "output": "main" },
			"runtime": { "mode": "external" },
			"environment": { "mode": "external", "provision": "locked" },
			"layout": "vsapp",
			"output": "ext-locked.vsapp"
		}
	}
}
```

- **Actualización incremental de recursos de archivo (`BUILD-01`)**: Las entradas puras de recursos de archivo bajo `files` actualizan los archivos `.vsapp` sin recompilar `program/entry.bin` únicamente cuando la prueba completa de entradas de compilación en tres fases (`CompileInputProofVersion = 3`, recibo de Build `cacheRevision = 7`) no ha cambiado y ningún procesador de compilación con `Cacheable = false` ha estado activo. Los archivos de doble uso, las lecturas no verificadas o los procesadores no almacenables en caché recurren automáticamente a una recompilación completa.

<!-- docs-navigation -->

---

[Documentación de usuario](../../../../../Resources/Docs/User/es-ES/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
