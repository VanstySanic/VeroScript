# Desarrollo de VeroScript GUI para VS Code

## Arquitectura

La aceptación nativa de GUI debe usar la cohorte coincidente de Core, Tooling, VM y proveedores; versiones de producto iguales no establecen compatibilidad de ABI. Mantén la validación de metadatos del editor separada de la comprobación real, la compilación de contenedores de aplicación y la ejecución acotada de vista previa.

La regresión de artefactos comprueba el `.vsapp` generado mediante `gui-check` consciente de proveedores, `--check` ordinario independiente y `--check` ordinario con el entorno del proyecto fuente seleccionado y argumentos de compilación. Esto incluye una ruta explícita de biblioteca estándar junto con `--path`, cubriendo la deduplicación nativa de raíces de la biblioteca estándar. El plazo general de las pruebas cubre las tareas nativas y los comandos de validación de archivos; cada comando conserva su propio plazo acotado. Regenera los entornos de prueba instalados cuando cambie la cohorte nativa de Core/ABI.

Mantén Runtime/LSP/DAP en la extensión base. El código GUI usa `Public/api.d.ts` API 1 mediante activación por dependencia, resolviendo una cadena de herramientas acotada solo para ejecución explícita. El URI fuente resuelve las variables base de ejecución mientras que la carpeta propietaria de la tarea determina la configuración. La edición y la enumeración automática de tareas no resuelven ni inician herramientas nativas; la resolución de tareas configuradas puede consultar la versión de la CLI. Las fuentes nativas de producción de GUI siguen siendo independientes.

Los modelos de marcado/estilos se almacenan en caché por versión de documento. El análisis está acotado; los resultados asíncronos de metadatos/rutas se descartan tras ediciones o cancelación. Las cachés y observadores de esquemas personalizados están acotados por configuración resuelta. Las etiquetas Original/Mark siguen distinguiendo mayúsculas de minúsculas, los alias ambiguos se omiten y los metadatos heredados se recorren una vez por índice. No conviertas sugerencias del compilador en autoridad semántica.

## Compilación y aceptación

Usa Node.js 22.18+ y VS Code de escritorio 1.106+. Ejecuta cada bloque desde su módulo nombrado. Instala las dependencias de ambos módulos: las declaraciones públicas compartidas hacen referencia a los tipos base del SDK de VS Code. El desarrollo de integración lanza ambas extensiones; las pruebas empaquetadas instalan ambos archivos VSIX locales en un perfil aislado. La CLI de pruebas no debe descargar la dependencia no publicada desde Marketplace.

```sh
# VeroScriptVSCode
npm ci
npm run typecheck
npm run package
# VeroScriptGuiVSCode
npm ci
npm run typecheck
npm run test:unit
npm run test:integration
npm run package
npm run package:contents
node Resources/Tools/test.mjs --packaged --skip-build
```

Ejecuta las suites de Extension Host de escritorio de una en una. Las ventanas simultáneas de pruebas de VS Code pueden competir por el foco del editor usado por los casos de aceptación de autocompletado, deshacer y Enter.

La aceptación nativa de tareas GUI permite 600 segundos por tarea de comprobación, compilación o vista previa y ajusta únicamente el plazo general de esa prueba para cubrir su secuencia de tareas. Las esperas de proveedores del editor conservan sus plazos más cortos. Los comandos explícitos de GUI pueden compilar en frío todo el framework, por lo que una tarea correcta puede tardar más de un minuto. Las tareas de producción siguen siendo asíncronas y pueden detenerse desde VS Code; una salida distinta de cero, salida ausente o presupuesto de prueba excedido sigue haciendo fallar la aceptación.

Los casos unitarios cubren recuperación estructural, desplazamientos UTF-16, fronteras CSS, metadatos nativos, ambigüedad/ciclos, orden de CLI y ámbitos TextMate. Los casos de Extension Host cubren activación por dependencia, lenguajes, autocompletado, hover, enlaces, resaltados, diagnósticos y servicios nativos inactivos. Establece `VEROSCRIPT_TEST_RUNTIME` en el Runtime coincidente habilitado para GUI y luego `VEROSCRIPT_GUI_TEST_NATIVE=1` para exigir aceptación real de check/compile; añade `VEROSCRIPT_GUI_TEST_PREVIEW=1` únicamente en un entorno de escritorio con proveedores nativos compatibles para exigir una vista previa de marcado de dos fotogramas. Verifica Windows, Linux y macOS por separado, incluidas rutas con espacios/no ASCII, espacios de trabajo sin carpeta y con múltiples raíces, hosts de extensión remotos y una ventana real de vista previa. Que las pruebas opcionales se omitan no constituye aceptación nativa.

`VEROSCRIPT_TEST_DIRECTORY` selecciona opcionalmente un directorio padre absoluto para espacios de trabajo y perfiles de prueba aislados, igual que en la extensión base. Para la aceptación nativa del entorno de paquetes, colócalo dentro del proyecto seleccionado por `VEROSCRIPT_GUI_TEST_ENVIRONMENT_PATH` para que las fuentes GUI generadas pertenezcan a ese entorno. Un espacio de trabajo temporal no relacionado puede ser rechazado por las comprobaciones nativas de propiedad de código fuente; no amplíes el acceso del compilador para eludir esta discrepancia del entorno de pruebas.

Registra la instantánea fuente/lanzamiento del Runtime probado en cada ejecución de aceptación nativa; los informes antiguos no sirven como evidencia para código nativo nuevo. Los tiempos de espera agotados de la CLI nativa hacen fallar la aceptación. No ejecutes automáticamente la vista previa al editar.

## Metadatos del editor

Guarda lo siguiente como `demo.veroscript-gui.json` y lístalo en `veroscriptGui.schemaFiles`. Proporciona únicamente sugerencias del editor. El host/compilador debe registrar de forma independiente el tipo real y los procesadores. Los esquemas posteriores sustituyen tipos con el mismo nombre canónico; deben proporcionar todos los metadatos propios de ese tipo. Las bases son nombres canónicos. `routedEvents` añade opcionalmente sugerencias de eventos comunes.

```json
{
	"schemaVersion": 1,
	"types": [{
		"name": "Demo::Card",
		"mark": "card",
		"bases": ["VS::Gui::Widget"],
		"properties": [{ "name": "Title", "mark": "title", "type": "string", "bindable": true }],
		"events": [{ "name": "Selected", "mark": "selected", "type": "std::multicast_delegate<void()>" }]
	}]
}
```

Los metadatos incluidos siguen las importaciones locales exportadas desde la entrada nativa `VeroScriptGui.vs`; todas las entradas figuran en `builtin.json`. Los widgets anotados sin alias `Mark` se conservan para que la herencia de controles compuestos permanezca completa. `npm run schema:update` actualiza la instantánea; revisa los literales nativos y los indicadores de estilo/enlace. Las compilaciones normales requieren una instantánea coincidente y rechazan tipos duplicados o bases ausentes. Las regresiones unitarias y de Extension Host cubren etiquetas compuestas, propiedades/eventos heredados, valores de ubicación, sugerencias CSS y colores de selección. La validación de metadatos no valida la ejecución nativa. Los ancestros calificados `VS::Gui::Internal` se conservan para sugerencias heredadas del editor tras refactorizaciones de espacios de nombres nativos.

La extracción de metadatos acepta espacios en blanco del lenguaje entre `@` y los nombres de anotación, incluidos `@GuiWidget` y `@ GuiWidget`, con los mismos resultados de propiedades/eventos y herencia. Tras cambios de formato en el código fuente, vuelve a ejecutar `npm run schema:check`. Usa `npm run schema:update` cuando cambien los metadatos extraídos; `builtin.json` registra rutas fuente y metadatos, no hashes de contenido fuente.

## Distribución

Mantén los mensajes de la extensión GUI y las traducciones del manifiesto usando la [guía compartida de localización](../../../../../../../../Resources/Docs/Developer/es-ES/editors.md#vscode-localization). Conserva los ID de mensaje y los argumentos de formato existentes.

Empaqueta una etapa funcional que contenga el paquete compilado, manifiestos, recursos localizados, gramáticas, esquemas, iconos y avisos MIT; sin binarios nativos, herramientas de compilación, pruebas ni documentación para desarrolladores. Actualmente el JavaScript de ejecución de GUI no tiene dependencias de terceros; añadir una requiere actualizar los avisos. El archivo LICENSE del proyecto debe coincidir con el repositorio. Mantén alineados todos los idiomas registrados de interfaz y documentación. El empaquetado independiente de VSIX GUI sigue disponible; el empaquetador agregado de IDE registra GuiVSCode de forma independiente, compila su dependencia base y ejecuta la aceptación empaquetada con ambos archivos VSIX locales.

La revisión estática de regresiones cubre fronteras EOF/encabezado, rangos de valores numéricos, asignaciones con espacios, supresión de duplicados de comillas de cierre, comentarios XML en cuerpos incrustados y esquemas vacíos. Las URL CSS nativas se consumen una sola vez durante el análisis en caché de estilos, incluidos nombres en mayúsculas y escapes; las solicitudes de enlaces reutilizan esos rangos en lugar de volver a escanear cada tramo opaco. Preparar una tarea configurada puede consultar la versión de la CLI; la edición y el descubrimiento automático de tareas no inician comandos GUI. La aceptación nativa obtiene las tareas configuradas a través del proveedor registrado de VS Code para que las pruebas empaquetadas ejerciten la extensión instalada. Establece el parámetro opcional `VEROSCRIPT_GUI_TEST_ENVIRONMENT_PATH` en un entorno de paquetes preparado absoluto cuando los proveedores lo requieran. La cobertura de regresiones también incluye autocompletado de atributos para etiquetas personalizadas con nombres de miembros del prototipo de JavaScript. El perfil de pruebas aislado deshabilita las sugerencias basadas en palabras para que no oculten los resultados del complemento y usa un comando compatible de cierre de editor. La aceptación nativa requiere un Runtime coincidente y comprobación, compilación y vista previa exitosas.

Consulta [Mantenimiento de integración de editores](../../../../../../../../Resources/Docs/Developer/es-ES/editors.md#acceptance-evidence).

Utiliza el editor declarado en `package.json`; la dependencia GUI debe coincidir con la identidad de la extensión base. Distribuye el README raíz como página Details de la extensión, sin enlaces a archivos excluidos del repositorio. Solo `extension/readme.md` está exento del filtro de documentación de paquetes funcionales. La publicación en Marketplace requiere acceso a ese editor registrado y haber superado las puertas de aceptación; un cambio en el manifiesto no registra al editor.

[es-ES](../../User/es-ES/index.md) · [Documentación](../../README.md)
