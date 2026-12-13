# Crear distribuciones

`pack` lee `veroscript-package.json` cuando está presente. En caso contrario, lee `veroscript-project.json` y obtiene los metadatos de distribución desde `packageManager.distribution` (un objeto o un nombre de archivo JSON relativo al proyecto). El empaquetado de proyectos genera un `veroscript-package.json` independiente dentro del archivo y excluye la configuración del proyecto fuente. Los filtros de archivos deben incluir el manifiesto de paquete generado y cada entrada declarada.

## Manifiesto y dependencias

Mantenga `veroscript-package.json` en la raíz del ZIP. Los nombres utilizan entre 2 y 64 letras minúsculas o dígitos con guiones simples y excluyen nombres de dispositivos reservados. Las versiones utilizan `major.minor.patch` con prelanzamiento opcional y sin metadatos de compilación. Los requisitos aceptan versiones exactas o intersecciones de comparaciones separadas por espacios en blanco. El entorno de ejecución también valida rutas, destinos, identidades y grafos completos de dependencias; la validación de esquema por sí sola no es suficiente.

```json
{
	"format": "veroscript-package",
	"formatVersion": "0.2.1",
	"name": "demo-math",
	"version": "0.1.1",
	"entries": {
		"modules": {
			"demo/math.vs": "scripts/math.vs"
		}
	}
}
```

Las dependencias declaran uso de tiempo de ejecución, compilación o desarrollo. `--development` selecciona dependencias de desarrollo; las dependencias opcionales requieren `packages.<name>.enabled=true`. Los prelanzamientos requieren un requisito de prelanzamiento explícito o `--prerelease`. Un nombre canónico de paquete tiene una sola versión y un solo origen en un entorno. Solo las declaraciones raíz de tiempo de ejecución aplicables entran en el despliegue; la instalación transitiva no concede permiso a una dependencia directa no relacionada.

## Recursos, entradas y texto de visualización

Exponga importaciones públicas mediante `entries.modules` y grupos de recursos con nombre mediante `resources`. Las rutas de paquete son rutas relativas portables sin recorrido ascendente, enlaces ni alias de dispositivo. Los recursos opcionales ausentes difieren de los archivos ausentes o modificados propiedad de recibos; los fallos de integridad no deben tratarse como ausencias ordinarias.

Una raíz de localización contiene directorios BCP 47 normalizados y una línea base JSON `en-US`. Las traducciones pueden omitir claves de la línea base, pero no pueden añadir nuevas, duplicar claves entre archivos ni cambiar `formatId`. Las cadenas simples son literales, incluidas las llaves; los mensajes formateados usan explícitamente `pattern` y `formatId=vero.named`. Las claves de visualización estándar incluyen `package.displayName`, `package.description`, `install.before`/`install.after` e `inputs.<name>.description`. Los mensajes estándar con nombre reciben `package.name` y `package.version`. Estos catálogos no cambian los diagnósticos de scripts ni del compilador.

```json
{
	"package.displayName": "Demo Math",
	"install.after": {
		"pattern": "{package.name} {package.version}",
		"formatId": "vero.named"
	}
}
```

Las entradas conservan tipos de cadena, booleano, entero o enumeración. Use `--input=name=<JSON>` para entradas ordinarias y `--secret-env=name=ENV_NAME` para cadenas sensibles. Los secretos son exclusivos de la operación y no pueden sustituirse mediante plantillas declarativas. Las claves calificadas por versión `<package>@<version>.<input>` tienen prioridad sobre `<package>.<input>` y sobre un nombre simple. La CLI no es interactiva de forma predeterminada.

## Procesamiento de instalación y límites

Las acciones declarativas de copia y plantilla escriben únicamente en la nueva área generada. Los ganchos de script requieren `--allow-hooks` y un punto de entrada exportado no genérico `void entry(std::package::install_context)`. Utilizan los recursos permitidos y escrituras generadas; los servicios de archivos, entorno, consola, tareas, direcciones y reloj, así como el registro nativo de paquetes, no están disponibles. La cancelación y los presupuestos de la VM son cooperativos, no un entorno aislado del sistema operativo.

Valores predeterminados: 1 000 000 de instrucciones de gancho, 2000 ms de tiempo de gancho, 16 MiB por operación de servicio de texto de recursos, 64 MiB de cuota de búfer de gancho y 65 536 bytes de visualización. Estos valores no acotan todo el montón. Los ganchos reciben entradas tipadas y una instantánea de visualización independiente. Los procesadores personalizados de confianza son servicios del host con versiones e identidades de implementación explícitas. Las salidas generadas dependientes de la configuración requieren reinstalar tras los cambios de configuración. `uninstall --skip-hooks` es una opción explícita de recuperación que informa una advertencia.

La compilación de ganchos utiliza las rutas ordinarias de `constexpr`, `if constexpr`, genéricos e importación de código fuente/`.vslib` de Core. Cada compilación comparte un presupuesto de evaluación constante: 1 000 000 de unidades de trabajo, 64 llamadas de profundidad, 256 niveles de expresión, 16 MiB de memoria de evaluación y 8 MiB de caché por defecto. Los hosts configuran `FLimits.HookConstantEvaluationLimits`; solo `MaxCacheBytes` puede ser cero para deshabilitar el almacenamiento en caché. La compilación previa y la de ejecución, incluidos los ganchos de desinstalación, usan la misma política. La compilación observa el plazo total y la cancelación de la operación del paquete; el tiempo límite de 2000 ms de la VM se aplica por separado a la ejecución. Los límites numéricos y de búfer siguen siendo políticas de tiempo de ejecución.

## Registros y publicación

La CLI usa `https://veroscript.org/api` de forma predeterminada cuando ni la configuración del proyecto ni el archivo de bloqueo definen el origen oficial. `--registry-api` reemplaza este respaldo; `packageManager.registries.official` configura un origen de proyecto. Los hosts integrados siguen configurando `FClientOptions.OfficialApi` o un origen de proyecto explícitamente. HTTPS verifica los certificados; `--allow-http` es únicamente una elección explícita de desarrollo. `--credential-env` lee el valor del encabezado `Authorization`, por ejemplo `Bearer YOUR_TOKEN`, sin el nombre de campo `Authorization:`. Sin `--credential-scope`, las credenciales se limitan a `--registry-api` o a la API oficial integrada; solo las URL dentro de ese ámbito de origen/ruta reciben credenciales. Establezca `--credential-scope` explícitamente para una API de proyecto o una réplica fuera de ese ámbito. Nunca incluya credenciales en archivos de bloqueo ni en manifiestos fuente.

Una réplica configurada necesita `trustedMirror=true`; `--mirror` autoriza únicamente el origen oficial para esa invocación. `allowOriginFallback` es `false` por defecto. Las redirecciones eliminan encabezados sensibles al cambiar de origen o ámbito y nunca degradan HTTPS.

## Publicar plataformas adicionales

Use `publish` para crear una versión o añadir más artefactos de plataforma a esa misma versión. Todos los archivos suministrados deben tener el mismo nombre de paquete, versión, dependencias y conflictos. Sus destinos de manifiesto deben ser disjuntos entre sí y respecto a los artefactos ya publicados. Diferentes restricciones de SO o arquitectura pueden distinguir plataformas; diferentes versiones mínimas o capacidades por sí solas no pueden. Un artefacto portable se solapa con cualquier destino.

Los ID, bytes y metadatos de los artefactos existentes permanecen inmutables. Un artefacto idéntico se reutiliza sin otra carga; cambiar los bytes de un destino existente requiere una nueva versión de paquete. Cambiar únicamente el nombre del archivo comprimido no crea un destino diferente. Tras un resultado de red incierto, conserve los archivos originales y la caché de publicación y reintente con los mismos archivos. El cliente comprueba el registro antes de confirmar el éxito.

Suministre cada archivo una sola vez por comando; dos entradas con bytes de archivo idénticos se rechazan incluso si sus nombres de archivo difieren.

```text
veroscript install example-math@0.1.1
veroscript publish ./library.vspkg
veroscript publish ./gui-0.1.1-windows-x64.vspkg ./gui-0.1.1-linux-x64.vspkg
veroscript publish ./gui-0.1.1-macos-arm64.vspkg
veroscript install example-math@0.1.1 --registry-api=https://your-host/api/v1
```

[Esquema de paquete](../../../Schemas/veroscript-package.schema.json) · [Esquema de localización](../../../Schemas/veroscript-package-localization.schema.json) · [Manifiesto de ejemplo](../../../Examples/Local/library/veroscript-package.json)

<a id="native-package-targets"></a>

## Entradas nativas y paquetes CLI

Una entrada nativa `compiler` puede declarar `sourceExtensions` y `analysisImports`. Establecer `analysisSafe` en `true` requiere enlace dinámico y extensiones fuente declaradas. Una entrada `cli` puede enumerar comandos que compilan sin ejecutar el programa de entrada en `commandLine.compileOnly`. Cada nombre en esa lista también debe aparecer en `commandLine.commands`.

Las entradas nativas requieren `id`, `path`, `linkage` y `roles` en `entries.native`. El campo `componentVersion` comprueba la versión del descriptor nativo; el análisis de entradas de enlaces/compilador requiere tanto este campo como `catalog`. Las cadenas de rol admitidas son `bindings`, `compiler`, `provider` y `cli`; el conjunto de roles del manifiesto debe coincidir con el descriptor consultado de la biblioteca.

Declare el SO, la arquitectura y el entorno en `target.os`, `target.arch` y `target.environment`. Use `veroscript env --json` para inspeccionar la información de destino del entorno de ejecución previsto. Elija uno de los dos campos ABI de extensión nativa.

- Para un paquete de compilación exacta, establezca `target.abis["native-extension"]` y `target.coreBuild` para que coincidan con la compilación del host.
- Para un paquete dinámico compatible, establezca `target.abis["native-extension-compat"]` y un requisito de versión específico de Core en `requires.core`. Cada entrada nativa debe usar `linkage: "dynamic"` e incluir `componentVersion` y `coreBuild`. Este `coreBuild` a nivel de entrada identifica la compilación de Core que produjo la biblioteca. Para fijar también el host consumidor a una compilación exacta, establezca `target.coreBuild`.

Una entrada `cli` registra comandos y opciones en el servicio del host de la CLI. Una vez que su paquete está instalado y habilitado en el entorno seleccionado, los comandos están disponibles por sus nombres registrados; no se necesita ningún selector de biblioteca. Deshabilitar el paquete elimina esos comandos del descubrimiento. Las entradas solo CLI se omiten en el análisis y en hosts sin el servicio CLI. Los roles combinados de enlaces y compilador siguen requiriendo el catálogo de análisis normal y la versión de componente. La instalación del paquete valida el artefacto inmutable ordinario y los metadatos del cargador.

[Uso de comandos](../../../../../VeroScriptCli/Resources/Docs/User/es-ES/index.md)

Los paquetes instalables oficiales de VeroScript usan el prefijo `vs-`, por ejemplo `vs-asmjit`; su ID de backend JIT sigue siendo `asmjit`. El registro oficial reserva este prefijo para publicadores oficiales autorizados. Los paquetes locales o de orígenes privados con el mismo prefijo no son automáticamente oficiales; siguen aplicándose la verificación de origen y de artefactos.

Los ID de entradas nativas usan letras/dígitos ASCII minúsculas separados por guiones simples, sin guion inicial ni final. El esquema acepta entre 2 y 64 caracteres; un descriptor nativo almacena 64 bytes incluido su terminador NUL, por lo que debe usar como máximo 63 caracteres para un módulo nativo real. El ID declarado debe ser igual al descriptor y a cualquier ID esperado. `entries.backends[].module` hace referencia a un ID de proveedor nativo declarado, no a un ID de servicio del host.

Cada entrada con el rol `cli` declara sus comandos u opciones en `entries.native[].commandLine`. Use `commands` para los nombres de comandos registrados y `options` para nombres de opciones largas simples asignados a un booleano. Use `true` para una opción que toma un valor y `false` para un indicador. Para anunciar que no hay entradas de CLI, declare `"commands": []` o `"options": {}`. La ayuda básica lee el manifiesto. Un comando u opción solicitado activa su entrada declarante. Un nombre de comando simple tiene prioridad sobre un archivo con el mismo nombre. Use `./name` o `-- name` para seleccionar el archivo explícitamente.

Una entrada nativa que combine `cli` con enlaces u otro rol requerido puede publicar un registrador diferido durante `Create` usando `Packages::IDeferredCommandLineExtensionService` de `VeroScriptPackageCommandLine.h`. Solicite `veroscript.cli.deferred` en la versión `0.3.1` y proporcione una función más el estado propiedad de la instancia nativa. El host de paquetes invoca la función una vez cuando selecciona el rol CLI anunciado, incluso si los enlaces ya están activos. Mantenga la búsqueda de servicios específicos de la CLI y el registro de descriptores dentro de esa función. Una extensión cargada explícitamente puede recurrir al servicio `veroscript.cli` existente cuando el servicio diferido está ausente.

### Distribuciones oficiales de backends y GUI

Las versiones de JIT y de bases con soporte de scripts proporcionan archivos `.vspkg` instalables junto con los archivos portables ZIP/tar existentes con un directorio de producto. Solo un archivo con un `veroscript-package.json` en la raíz es instalable. La instalación toma por defecto el proyecto actual; `--path` acepta una ruta de proyecto relativa o absoluta y `--root` selecciona un entorno de Runtime/SDK.

```text
veroscript install ./vs-asmjit-0.7.1-win-x64.vspkg --path ./MyProject
veroscript --path ./MyProject --jit-backend asmjit --backend jit ./MyProject/main.vs
```

El adaptador de GUI utiliza el servicio `veroscript.gui.tools` existente del host. Use una CLI o un Runtime con GUI habilitada compatible, o un host integrado ensamblado explícitamente con GuiScript. La instalación no incrusta GUI en Core puro. SDL3, RmlUi, Stb y FontBackend siguen siendo proveedores instalados y seleccionados de forma independiente. Las dependencias sin conexión necesitan orígenes de archivo explícitos en las dependencias del proyecto o en las entradas de comando.

## Entradas de backend y selecciones reservadas

`entries.backends[]` requiere `service` e `id`, usando la gramática de ID de paquete (2–64 letras/dígitos ASCII minúsculas separados por guiones simples). `auto` y `none` son valores de selección reservados y no pueden ser ID de backend. Elija exactamente una forma: `module` hace referencia a una entrada nativa declarada con el rol `provider`, excluyendo `path` y `contract`; o `path` más `contract` declara una biblioteca VM/JIT dedicada, excluye `module` y requiere que tanto `service` como `contract` sean `vm` o ambos `jit`. Siguen aplicándose la validación de destino nativo y ABI. En `services` del proyecto, omitir `backend` hereda la selección automática; un valor explícitamente vacío o `none` la deshabilita, y `auto` solicita candidatos automáticos.

Los hosts de aplicación reconocen `--<service>-backend` antes de los argumentos del script. Los paquetes pueden añadir alias de nombres largos en `entries.backendOptions` asignando cada nombre simple a su ID de servicio, por ejemplo `{"display-engine":"graphics"}`. Runtime y Launcher leen los alias del entorno de aplicación empaquetado, del entorno seleccionado explícitamente con `--path` o del entorno predeterminado descubierto a partir de la aplicación externa. El alias y `--path` pueden aparecer en cualquier orden dentro de los argumentos del host. Cuando una aplicación requiera opciones de confianza explícitas, proporciónelas antes de los alias que dependan de sus metadatos. Coloque los argumentos del script después de `--`.

<!-- docs-navigation -->

---

[VeroScript](../../../../../Resources/Docs/User/es-ES/index.md) · [en-US](../en-US/authoring.md) · [de-DE](../de-DE/authoring.md) · [es-ES](authoring.md) · [fr-FR](../fr-FR/authoring.md) · [it-IT](../it-IT/authoring.md) · [ja-JP](../ja-JP/authoring.md) · [ko-KR](../ko-KR/authoring.md) · [pt-BR](../pt-BR/authoring.md) · [ru-RU](../ru-RU/authoring.md) · [zh-CN](../zh-CN/authoring.md) · [zh-TW](../zh-TW/authoring.md)
