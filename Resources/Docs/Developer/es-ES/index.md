# Mantenimiento de la documentación

[Código fuente en GitHub](https://github.com/VanstySanic/VeroScript)

<a id="documentation-ownership"></a>

## Fuentes canónicas y propiedad

| Contenido | Original mantenido |
| --- | --- |
| Introducción al repositorio e inicio rápido | [README del repositorio en inglés](../../../../README.md) y las traducciones en `Resources/Docs/Repository/` |
| Integración común de editores | [Mantenimiento de integraciones de editores](editors.md) |
| Rutas de lectura compartidas, relaciones entre módulos, tutoriales y normas de desarrollo y contribución del proyecto | `Resources/Docs` en la raíz |
| Comportamiento del módulo, API pública, valores predeterminados y límites; arquitectura, compilación y mantenimiento del módulo | `Resources/Docs/User/<locale>` y `Developer/<locale>` del módulo propietario |
| Mantenimiento compartido de proveedores entre módulos multimedia | [Mantenimiento multimedia](multimedia.md) |
| Árboles exportados `All`/`User` y archivos ZIP | Salida generada; edita el original referenciado y vuelve a publicar |

Mantén un único original por cada tema e idioma. Las páginas de entrada pueden resumir y enlazar al propietario; los contratos completos, procedimientos y valores predeterminados cambiantes pertenecen allí. Actualiza los originales paralelos en todos los idiomas registrados. Los procedimientos compartidos entre módulos pertenecen aquí; los detalles de protocolo y SDK pertenecen a su módulo. Las revisiones anteriores de la documentación permanecen en el control de versiones.

`documentation.json` registra los manifiestos de módulos y los recursos de apoyo. El `manifest.json` de cada módulo asigna sus originales `User` a rutas estables de publicación; las páginas `Developer` permanecen con ese módulo. Una fuente puede publicarse una vez en la colección `All`. El paquete `User` proyecta el mismo contenido `User`/`Tutorials` a partir de ella. Las copias empaquetadas no son fuentes de mantenimiento adicionales.

## Localización y rutas

<a id="official-locale-registry"></a>

Registra cada idioma oficial una sola vez en [Resources/locales.json](../../../locales.json). Introduce su etiqueta canónica, nombre nativo y etiquetas de documentación traducidas. Añade la documentación y los catálogos de mensajes correspondientes en sus directorios propietarios. Mantén alineados los nombres de archivo, los ID de mensaje y los argumentos de formato con sus originales. Usa el original en chino simplificado para las normas del proyecto y `en-US` para los contratos de mensajes de diagnóstico.

Desde la raíz del repositorio, ejecuta `python Resources/Tools/Packaging/veroscript_docs.py sync-navigation` para actualizar los selectores de idioma en las fuentes. A continuación, comprueba la colección y los inventarios de recursos localizados antes de publicar. El sincronizador actualiza el selector al final de un pie `<!-- docs-navigation -->`. Para un selector en otro lugar, coloca `<!-- locale-navigation -->` inmediatamente antes de su línea.

Mantén alineados el selector de idioma y los pasos de inicio rápido del README del repositorio en todas las versiones localizadas. `documentation.json` registra estas páginas como puntos de entrada fuente para la validación de enlaces. Se mantienen con el repositorio, fuera de los paquetes de documentación `All` y `User`.

Mantén alineados los nombres de archivo y la semántica de las páginas en todos los idiomas registrados, incluida `Overview`. Conserva los nombres de API, ID de diagnóstico, claves JSON, comandos y código ejecutable. Los resultados de aceptación anteriores solo se aplican a su código fuente, artefactos y entornos registrados.

Los manifiestos de módulos asignan los originales `User` a rutas estables de publicación. Reescribe los enlaces a páginas y recursos incluidos como URL relativas, conservando idiomas, anclas, rutas codificadas, consultas, imágenes y enlaces de referencia; deja intactos el código y los comentarios HTML. Las referencias exclusivas del código fuente abren el repositorio en línea. La documentación histórica se recupera mediante el control de versiones, no se copia en las publicaciones.

Para el formato fuente de los archivos mantenidos de documentación y localización, sigue [las reglas comunes de saltos de línea de archivo](../../Standards/es-ES/GENERAL.md). Estas reglas del repositorio dejan intacta la compatibilidad del lenguaje y las herramientas con entradas CRLF. La publicación genera copias normalizadas sin reescribir originales mantenidos ni recursos binarios.

## Validación y publicación

Ejecuta los comandos siguientes desde la raíz del repositorio. Cada publicación se reconstruye desde los originales actuales; las ediciones ordinarias de texto pasan directamente a la siguiente publicación. Confirma únicamente los originales mantenidos. El ensamblado de la colección rechaza cambios en las fuentes realizados durante la generación y limpia su directorio temporal tanto si tiene éxito como si falla. La CI comprueba la paridad de idiomas, inventarios de archivos, bytes exactos de publicación y enlaces. El texto de publicación Markdown/JSON usa LF; los avisos originales de licencia, recursos binarios y originales de autor conservan sus bytes.

```powershell
python Resources/Tools/Packaging/veroscript_docs.py check
python Resources/Tools/Packaging/veroscript_docs.py check-collection
python Resources/Tools/Packaging/veroscript_docs.py publish --audience All --output .tmp/docs-preview
python Resources/Tools/Packaging/veroscript_docs.py verify-publication --audience All --output .tmp/docs-preview
./Resources/Tools/Packaging/package-veroscript-docs.ps1 -OutRoot .tmp/docs-collection-package
./Resources/Tools/Packaging/package-veroscript-docs.ps1 -Audience User -OutRoot .tmp/docs-user-package
```

`build` y `publish` requieren un subdirectorio de salida vacío dedicado dentro de `.tmp` o `dist` del repositorio. Se rechaza la salida directa bajo el directorio fuente `Release` o una colección gestionada existente; la publicación de `Resources` pasa por el publicador transaccional de productos. Usa un directorio de vista previa nuevo en cada ejecución. Para exportaciones ZIP independientes repetidas, usa `package-veroscript-docs.ps1`, que prepara y valida el nuevo paquete antes de sustituir el artefacto anterior.

<a id="integrated-publication-views"></a>

`package-veroscript-docs.ps1` usa `All` por defecto, con `Overview`, `User`, `Developer`, `Standards`, `Tutorials`, notas de la versión y recursos enlazados. `-Audience User` publica referencias en `docs/User/<locale>/...`, tutoriales completos en `docs/Tutorials/<locale>/...` y notas de la versión en `docs/Releases/<locale>/...`, junto con sus dependencias. En ambas vistas, los enlaces de las notas de la versión a páginas `User`, tutoriales y otras notas de la versión funcionan sin conexión. Las páginas `Developer` y referencias exclusivas del código fuente abren el repositorio. Ninguna audiencia incluye `History`.

Este script exporta documentación independiente y no publica en la colección gestionada de productos. Su salida predeterminada es `dist/docs/<Audience>/<version>/`, o `dist/docs/Custom/<version>/` con `-SourceRoot`. Usa `-OutRoot` para un directorio de salida alternativo dedicado. Las publicaciones completas de `Resources` ensamblan la vista `User` a través del publicador de productos.

Las publicaciones completas publican la vista `User` mediante `Resources` en `Release/Resources/any/<version>/Resources/Docs/`, junto a `Resources/Scripts` y `Resources/Assets`. Los archivos comprimidos e instaladores actuales de Runtime/SDK/extensiones omiten la documentación redactada y los ejemplos. Consulta [release-layout.md](../../../../VeroScriptInstaller/Resources/Docs/Developer/es-ES/release-layout.md) en la guía de desarrollo del instalador para conocer la política de carga útil.

Las [normas de desarrollo y contribución del proyecto](../../Standards/es-ES/README.md) se aplican únicamente al trabajo en el repositorio de VeroScript, no al uso del SDK, y no añaden condiciones a la Licencia MIT. En `documentation.json`, `standardsAudience` debe ser `Developer`: `Standards` se incluye únicamente en `All` como material para desarrolladores, no en `User`, la documentación de usuario en `Resources`, los archivos de Runtime/SDK/extensiones ni los instaladores. Los avisos de derechos de autor y licencias del código fuente permanecen intactos.

Las normas de desarrollo y contribución del proyecto se mantienen en `Resources/Docs/Standards/<locale>`: `zh-CN` define las reglas y los demás idiomas registrados se mantienen equivalentes. La publicación lee estos originales directamente. Este repositorio independiente no tiene réplica de normas de IDE. `sync-standards` actualiza una referencia gestionada solo cuando descubre un consumidor de ValenceStudio mediante su catálogo de documentación; en caso contrario, no crea ninguna réplica.

Se requiere Python 3.11+. `check` valida las fuentes y cualquier consumidor de normas descubierto; `check-collection` valida una colección completa temporal; `build/verify` previsualizan la extracción `User`; `publish/verify-publication` publican y verifican `All` o `User` desde los originales actuales. Un `-SourceRoot` personalizado exporta el árbol suministrado explícitamente y no puede combinarse con `-Audience`. Se rechazan enlaces faltantes o que escapan del árbol, anclas inexistentes, árboles vacíos, enlaces del sistema de archivos y entradas especiales; origen y salida no pueden solaparse. El ZIP incluye recursos ocultos y directorios vacíos; un reemplazo fallido restaura el artefacto anterior, conservando una copia de recuperación si falla la reversión. Las referencias en línea al código fuente requieren acceso a la red; los renderizadores HTML deben convertir enlaces `.md` y preservar los ID de encabezado. Para compilaciones de producto, comprobaciones de carga útil y registros de aceptación en tiempo de ejecución, sigue el [procedimiento de validación de publicación](../../../../VeroScriptInstaller/Resources/Docs/Developer/es-ES/release-validation.md).

## Manifiesto de módulo

En el archivo de nivel superior `Resources/Docs/documentation.json`, el prefijo `$module/` designa la raíz del módulo fuente propietario. Mantén sin cambios los nombres de directorio de producto como `VeroScript`; los manifiestos de módulo siguen usando rutas relativas a su propio directorio `Docs`. Tras mover o renombrar el directorio exterior, actualiza los comandos literales en la documentación redactada y las rutas reales en los flujos del repositorio. Los scripts de PowerShell usados con Windows PowerShell 5.1 deben conservar un BOM UTF-8 cuando contengan texto no ASCII.

```json
{
  "schemaVersion": 1,
  "module": "VeroScriptCli",
  "user": [
    {
      "source": "User/{locale}/index.md",
      "output": "{locale}/toolchain/cli.md"
    },
    {
      "source": "User/{locale}/packages.md",
      "output": "{locale}/toolchain/packages.md"
    }
  ],
  "developer": true
}
```

## Propósito de cada documento

`User` describe tareas del consumidor, comportamiento de la API pública, configuración y límites. `Developer` describe arquitectura, propiedad de implementación, compilación, pruebas y publicación. `Tutorials` enseña una tarea mediante requisitos previos, pasos y resultados esperados. `Standards` contiene únicamente reglas aprobadas por el responsable de mantenimiento para el desarrollo y contribución a este proyecto. Los planes anteriores y evidencias de validación pertenecen al control de versiones o salidas temporales y nunca certifican un espacio de trabajo modificado.

Mantén el cuerpo, títulos y nombres de archivo de los documentos libres de fechas de calendario e identificadores personales no esenciales. Las explicaciones generales describen el comportamiento sin repetir el número de versión actual. Conserva versiones exactas donde lo exijan la compatibilidad, requisitos de herramientas, contratos de ABI o formato, ejemplos ejecutables, selección de artefactos o avisos originales de licencia. Enlaza a metadatos mantenidos en lugar de copiar identificadores cambiantes. Guarda los registros fechados y las instantáneas de aceptación en salidas temporales ignoradas. Las páginas `User` no repiten metodologías de prueba ni detalles internos de implementación.

## Enlaces y límites de audiencia

Los enlaces relativos en páginas `User` deben resolverse dentro de la vista `User`, `Tutorials` o recursos de apoyo registrados. Un enlace relativo desde `User` hacia `Developer` o `Standards` impide publicar tanto `All` como `User`. Mantén la implementación de servidores, el mantenimiento y los procedimientos de aceptación en páginas `Developer`, y describe el uso observable en `User`. Las páginas `Developer` pueden enlazar al contrato `User` correspondiente. Verifica la colección fuente y ambos paquetes de audiencia tras modificar enlaces entre módulos.

## Referencias de módulos

| Área | Referencias |
| --- | --- |
| Lenguaje y herramientas | [VeroScript](../../../../VeroScript/Resources/Docs/Developer/es-ES/index.md) · [CLI](../../../../VeroScriptCli/Resources/Docs/Developer/es-ES/index.md) · [Tooling](../../../../VeroScriptTooling/Resources/Docs/Developer/es-ES/index.md) |
| SDK de lenguajes anfitriones | [Interop](../../../../VeroScriptInterop/Resources/Docs/Developer/es-ES/index.md) · [C++](../../../../Extensions/Language/Cpp/Resources/Docs/Developer/es-ES/index.md) · [Python](../../../../Extensions/Language/Python/Resources/Docs/Developer/es-ES/index.md) · [C#](../../../../Extensions/Language/CSharp/Resources/Docs/Developer/es-ES/index.md) · [Java](../../../../Extensions/Language/Java/Resources/Docs/Developer/es-ES/index.md) · [Adaptadores de lenguajes](source-adapters.md) · [WebAssembly](../../../../Extensions/Platform/WebAssembly/Resources/Docs/Developer/es-ES/index.md) |
| Motores de ejecución | [Bytecode VM](../../../../Modules/Execution/VeroScriptBytecodeVm/Resources/Docs/Developer/es-ES/index.md) · [AsmJit](../../../../Modules/Execution/VeroScriptAsmJit/Resources/Docs/Developer/es-ES/index.md) |
| Paquetes y aplicaciones | [PackageManager](../../../../VeroScriptPackageManager/Resources/Docs/Developer/es-ES/index.md) · [Application](../../../../VeroScriptApplication/Resources/Docs/Developer/es-ES/index.md) · [Build](../../../../VeroScriptBuild/Resources/Docs/Developer/es-ES/index.md) · [Installer](../../../../VeroScriptInstaller/Resources/Docs/Developer/es-ES/index.md) |
| Editores | [VS Code](../../../../Extensions/Editor/VSCode/VeroScriptVSCode/Resources/Docs/Developer/es-ES/index.md) · [VS Code GUI](../../../../Extensions/Editor/VSCode/VeroScriptGuiVSCode/Resources/Docs/Developer/es-ES/index.md) · [JetBrains](../../../../Extensions/Editor/JetBrains/VeroScriptJetBrains/Resources/Docs/Developer/es-ES/index.md) · [JetBrains GUI](../../../../Extensions/Editor/JetBrains/VeroScriptGuiJetBrains/Resources/Docs/Developer/es-ES/index.md) |
| Plataformas embebidas | [Mobile](../../../../Extensions/Platform/Mobile/VeroScriptMobile/Resources/Docs/Developer/es-ES/index.md) · [Android](../../../../Extensions/Platform/Mobile/VeroScriptAndroid/Resources/Docs/Developer/es-ES/index.md) · [iOS](../../../../Extensions/Platform/Mobile/VeroScriptIOS/Resources/Docs/Developer/es-ES/index.md) |
| Datos y red | [JSON](../../../../Modules/Network/VeroScriptJson/Resources/Docs/Developer/es-ES/index.md) · [Network](../../../../Modules/Network/VeroScriptNetwork/Resources/Docs/Developer/es-ES/index.md) · [HTTP](../../../../Modules/Network/VeroScriptHttp/Resources/Docs/Developer/es-ES/index.md) · [WebSocket](../../../../Modules/Network/VeroScriptWebSocket/Resources/Docs/Developer/es-ES/index.md) · [Boost](../../../../Modules/Network/Backend/VeroScriptBoost/Resources/Docs/Developer/es-ES/index.md) · [Curl](../../../../Modules/Network/Backend/VeroScriptCurl/Resources/Docs/Developer/es-ES/index.md) · [P2P](../../../../Modules/Network/VeroScriptP2P/Resources/Docs/Developer/es-ES/index.md) · [DataChannel](../../../../Modules/Network/Backend/VeroScriptDataChannel/Resources/Docs/Developer/es-ES/index.md) |
| Multimedia y GUI | [Platform](../../../../Modules/Multimedia/VeroScriptPlatform/Resources/Docs/Developer/es-ES/index.md) · [Graphics](../../../../Modules/Multimedia/VeroScriptGraphics/Resources/Docs/Developer/es-ES/index.md) · [Audio](../../../../Modules/Multimedia/VeroScriptAudio/Resources/Docs/Developer/es-ES/index.md) · [Image](../../../../Modules/Multimedia/VeroScriptImage/Resources/Docs/Developer/es-ES/index.md) · [Font](../../../../Modules/Multimedia/VeroScriptFont/Resources/Docs/Developer/es-ES/index.md) · [Gui](../../../../Modules/Multimedia/VeroScriptGui/Resources/Docs/Developer/es-ES/index.md) · [Sdl3](../../../../Modules/Multimedia/Backend/VeroScriptSdl3/Resources/Docs/Developer/es-ES/index.md) · [Stb](../../../../Modules/Multimedia/Backend/VeroScriptStb/Resources/Docs/Developer/es-ES/index.md) · [FontBackend](../../../../Modules/Multimedia/Backend/VeroScriptFontBackend/Resources/Docs/Developer/es-ES/index.md) · [RmlUi](../../../../Modules/Multimedia/Backend/VeroScriptRmlUi/Resources/Docs/Developer/es-ES/index.md) · [Media](../../../../Modules/Multimedia/VeroScriptMedia/Resources/Docs/Developer/es-ES/index.md) · [MediaGStreamer](../../../../Modules/Multimedia/Backend/VeroScriptMediaGStreamer/Resources/Docs/Developer/es-ES/index.md) · [CEF](../../../../Modules/Multimedia/VeroScriptCEF/Resources/Docs/Developer/es-ES/index.md) · [WebView](../../../../Modules/Multimedia/VeroScriptWebView/Resources/Docs/Developer/es-ES/index.md) · [WebViewBackend](../../../../Modules/Multimedia/Backend/VeroScriptWebViewBackend/Resources/Docs/Developer/es-ES/index.md) · [GuiMedia](../../../../Modules/Multimedia/VeroScriptGuiMedia/Resources/Docs/Developer/es-ES/index.md) · [GuiCEF](../../../../Modules/Multimedia/VeroScriptGuiCEF/Resources/Docs/Developer/es-ES/index.md) · [GuiWebView](../../../../Modules/Multimedia/VeroScriptGuiWebView/Resources/Docs/Developer/es-ES/index.md) |

Usa enlaces relativos entre guías actuales del mismo repositorio. Las URL en línea del repositorio no deben eludir los límites de audiencia ni convertir la documentación incluida en una dependencia de red; las comprobaciones de fuente y publicación las rechazan. Las referencias de código fuente conservan su comportamiento actual.

<a id="current-publication-policy"></a>

Tanto `All` como `User` publican únicamente la documentación vigente. Los directorios `History`, planes antiguos e instantáneas de validación no son entradas de publicación; conserva revisiones anteriores en el control de versiones y evidencias exactas de validación en salidas temporales ignoradas. Se rechaza cualquier fuente o `SourceRoot` personalizado que contenga una ruta `History`, incluidas variantes de mayúsculas/minúsculas. Publica `Overview`, `User`, `Developer`, `Standards`, `Tutorials` completos y sus dependencias según la audiencia seleccionada.

<a id="module-entrypoints"></a>

El `README` en la raíz de un módulo presenta su propósito, módulos relacionados, documentación y enlaces de licencia. Su `Resources/Docs/README` es el selector de idioma y audiencia empleado en la publicación de la colección. El uso detallado corresponde a `User`, la implementación/compilación/verificación a `Developer` y las lecciones paso a paso a `Tutorials`. Los submódulos de herramientas de lenguaje enlazan a los originales de la guía de su grupo. Mantén estas entradas concisas y actualiza sus enlaces relativos al mover archivos; no mantengas un segundo manual ni un registro de aceptación en un README.

[Mantenimiento de adaptadores de lenguajes fuente](source-adapters.md) · [Registro de versiones y contratos](version-contracts.md)

<!-- docs-navigation -->

---

[Documentación de desarrollo](index.md)

Idioma: [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
