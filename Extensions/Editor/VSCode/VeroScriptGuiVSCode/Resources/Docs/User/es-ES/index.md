# VeroScript GUI en VS Code

Instala tanto **VeroScript** como **VeroScript GUI**, primero la base. Las compilaciones locales coincidentes deben exponer la API 1 de herramientas base. Este complemento es propietario de `.vswml` y `.vswcss`; `.vs`, LSP, DAP, la selección de Runtime y la configuración del compilador permanecen en VeroScript. Sigue el tema de VS Code.

Las tareas GUI usan el Runtime validado por la extensión base coincidente. Si el Runtime no puede usarse, elige una instalación coincidente con **Select Runtime** en la notificación de error.

Para archivos `.vs` que usen API GUI, instala y habilita un paquete `vs-gui` coincidente en el proyecto. El servidor de lenguaje del Runtime de la extensión base lo descubre desde el espacio de trabajo. Para un entorno de análisis de lenguaje seleccionado por separado, usa `veroscript.lsp.environmentPath` en la extensión base.

Con un servidor de lenguaje del Runtime compatible y consciente de proyectos ya en uso, los búferes `.vswml` abiertos se comparten para analizar los archivos `.vs` importadores. VeroScript GUI sigue proporcionando edición de marcado y sugerencias estructurales. Los errores nativos de GUI aparecen en sus ubicaciones de marcado. Las sugerencias estructurales locales coincidentes se omiten mientras esté presente el diagnóstico nativo.

La edición ofrece sugerencias de widgets, propiedades, `bind:` y `on:`, valores de enumeración, rutas de recursos, hover, esquema, plegado, resaltado de etiquetas y edición de colores de seis/ocho dígitos. Los nombres originales y alias Mark distinguen mayúsculas de minúsculas. `bind:`/`on:` no requieren `xmlns`. VSWCSS es el subconjunto nativo, no CSS general de navegador. Los mensajes estructurales son informativos; el compilador nativo decide la validez. El script en línea se colorea, sin un LSP GUI separado ni análisis semántico de expresiones incrustadas.

Las sugerencias integradas cubren los 53 controles GUI integrados —incluidos `ListView`/`ListItem`, `TreeView`/`TreeItem`, `TableView`/`TableColumn`/`TableRow`/`TableGroupHeader`, `ComboBox`, `TabView`/`TabItem`, `Menu`/`MenuItem`, `Dialog`, `ImagePreview`, `FormField`, `DatePicker`, `TimePicker`, `ColorPicker`, `RichText`, `ToolBar`, `StatusBar`, `DockPanel` y `DockWorkspace`— con propiedades y eventos heredados. SelectionColor / selection-color admite edición de color en marcado; Popup Placement ofrece below, right y center. La ejecución requiere proveedores GUI y bibliotecas de script recompilados coincidentes; mantén proveedores nativos y consumidores procedentes de compilaciones coincidentes. [Framework GUI](../../../../../../../../Modules/Multimedia/VeroScriptGui/Resources/Docs/User/es-ES/Reference/Framework.md).

Usa **VeroScript GUI: Check GUI**, **Compile GUI Application**, **Preview GUI**, **Select GUI Entry** y **Show GUI Output**. Preview lanza la aplicación nativa, no un webview; el Runtime coincidente admite `gui-preview --inspect` para instantáneas del inspector de solo lectura y recarga en caliente de `.vswcss` externos sin recompilar scripts. Configura un Runtime coincidente con soporte GUI/scripting mediante `veroscript.runtimePath` e instala los proveedores nativos requeridos por tu aplicación. La edición por sí sola no inicia ningún proceso nativo.

Los comandos explícitos de GUI pueden compilar el framework completo en una ejecución en frío y tardar más de un minuto. La tarea se ejecuta de forma asíncrona; usa los controles de tareas de VS Code para detenerla cuando sea necesario.

## Configuración del espacio de trabajo

`veroscriptGui.entry` selecciona `.vs`/`.vswml` o un `.vsapp` compilado para comprobación/vista previa. Vacío usa el archivo seleccionado; un archivo de estilo usa su hermano `.vswml` con el mismo nombre. Usa una entrada explícita para estilos compartidos. `assets` incrusta archivos durante la compilación, `packageName` nombra el resultado y `schemaFiles` proporciona sugerencias adicionales del editor. Estas matrices sustituyen sus valores predeterminados.

`backends` acepta `platform`, `graphics`, `gui`, `image`, `font` y `text-layout`. Los valores de extensión omitidos o vacíos heredan el entorno nativo; un ID de backend explícito selecciona ese backend, `auto` solicita selección nativa de candidatos y `none` deshabilita ese servicio. Deshabilitar un servicio de vista previa obligatorio informa un error nativo. `environmentPath` carga explícitamente un entorno de paquetes de CLI con `--path`, después de las elecciones de backend. No configura el LSP base ni el depurador. Los argumentos de ejecución, entorno, cwd y marcadores de compilador heredan la configuración base. Check/compile usan VM sin módulo JIT; preview hereda el backend de ejecución. `previewFrames` es 0 para no aplicar límite o un entero seguro positivo solo para `.vswml`. `.vs` es propietario de su propio bucle.

La fábrica nativa estándar Context recurre a `rmlui` únicamente cuando el argumento del constructor, la invocación y los valores predeterminados de aplicación/entorno no proporcionan ninguna elección; se conservan los valores explícitos `auto` y `none`. Un ajuste vacío de la extensión omite la anulación, mientras que un valor de backend explícitamente vacío almacenado en el entorno nativo deshabilita el servicio. Las opciones de ejecución VM/JIT permanecen en la extensión base y no son roles de servicio GUI.

Las rutas y procesos pertenecen al host de extensión del espacio de trabajo, incluidas las sesiones remotas. Los ajustes y tareas GUI relativos se resuelven respecto a la carpeta del espacio de trabajo propietaria, o al directorio del archivo seleccionado sin carpeta. Variables admitidas: `${workspaceFolder}`, `${file}`, `${fileDirname}`, `${env:NAME}`. Las variables de archivo requieren un archivo fuente; las variables de espacio de trabajo requieren una carpeta. Los recursos nativos de documentos se resuelven en cambio junto a su archivo declarante. Los ID opacos de recursos permanecen opacos.

## Tareas y metadatos

Las tareas usan `type: "veroscript-gui"`, `action: "check" | "compile" | "preview"` e `input`. Compile necesita además `output` terminado en `.vsapp`. Los campos opcionales son `assets`, `name`, `frames`, `args`, `backends`, `environmentPath`; las matrices sustituyen valores heredados. `args` se aplica a preview. Los comandos piden guardar las fuentes participantes modificadas; las tareas configuradas siguen la política de guardado de tareas de VS Code. Guarda por separado las dependencias fuera de los ámbitos fuente configurados. Los errores nativos enlazan archivo/línea; las columnas en bytes UTF-8 no se muestran como posiciones UTF-16.

Los archivos personalizados `*.veroscript-gui.json` reciben validación mediante esquema JSON. Añade sus rutas a `schemaFiles`. Usa `schemaVersion: 1`, `types` con `name`, `mark` opcional, `bases`, `properties`, `events`; los miembros necesitan `name` y `type`, con `mark`, `bindable`, `style`, `values` y `description` opcionales. Estos metadatos no pueden registrar enlaces ni procesadores en tiempo de ejecución. Los alias de etiquetas ambiguos se suprimen.

```json
{
	"schemaVersion": 1,
	"types": [
		{
			"name": "Demo::Card",
			"mark": "card",
			"bases": ["VS::Gui::Widget"],
			"properties": [
				{ "name": "Title", "mark": "title", "type": "string", "bindable": true }
			]
		}
	]
}
```

Para autocompletado/depuración de `.vs` consciente de GUI, configura un host compatible y un catálogo de enlaces mediante la extensión base. No existe inicio automático de procesadores GUI, depurador GUI ni diseñador visual. Los archivos por encima de 2 Mi unidades de código UTF-16 detienen el análisis estructural local.

El autocompletado funciona en encabezados sin terminar y declaraciones CSS al final del archivo, conserva espacios en blanco antes de `=`/`:` y sustituye dimensiones numéricas sin añadir dígitos duplicados. Los encabezados cerrados no ofrecen atributos, y los nombres de selector de clase/ID no ofrecen tipos de widgets. Los enlaces de URL CSS siguen las reglas nativas de mayúsculas/minúsculas y escapes. Los comentarios XML dentro de cuerpos de script/estilo conservan su ámbito estructural.

La compilación GUI requiere compatibilidad nativa con Application y produce el contenedor estándar de aplicación `.vsapp`. El mismo artefacto funciona con GUI check/preview y CLI ordinario inspect/check/run cuando el host proporciona compatibilidad GUI y los proveedores requeridos. Recompila artefactos `.vsapp` GUI sin procesar anteriores. Las elecciones de backend siguen siendo explícitas; la extensión no selecciona automáticamente RmlUi.

El `--check` ordinario de CLI puede validar el `.vsapp` generado como contenedor independiente o usar `--path` para seleccionar un entorno de paquetes coincidente. GUI check usa `environmentPath` para seleccionar ese entorno. Usa el Runtime reparado y un entorno instalado coincidente; tras una actualización de Core/ABI, regenera los entornos que apuntaban a una compilación anterior.

Usa un Runtime completo coincidente con su módulo `Vm/` incluido y habilita `vs-gui` y cualquier paquete de backend compatible necesario en el proyecto. La comprobación y compilación GUI pueden ejecutar procesadores de compilación basados en scripts y necesitan la VM del Runtime además de los proveedores GUI seleccionados. La selección de proveedores sigue siendo explícita; la instantánea de metadatos del editor describe declaraciones editables en lugar de implementaciones de notificación en tiempo de ejecución.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/User/es-ES/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
