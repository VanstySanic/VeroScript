# GUI

Gui es propietario de los árboles de widgets, constructores, atributos, eventos y ML/CSS. RmlUi es una implementación de disposición y renderizado seleccionada por separado.

- [Integración del framework y RmlUi](Reference/Framework.md)
- [Marcado y estilos](Reference/Markup.md)

`vs-gui` / `vs-rmlui`. CMake: `VeroScriptGui` / `VeroScriptRmlUi`; VS: `VS::Gui`.

[VS Code](../../../../../../../Extensions/Editor/VSCode/VeroScriptGuiVSCode/Resources/Docs/User/es-ES/index.md) · [JetBrains GUI](../../../../../../../Extensions/Editor/JetBrains/VeroScriptGuiJetBrains/Resources/Docs/User/es-ES/index.md)

`gui-compile` requiere soporte de Application y produce el contenedor de aplicación ZIP `.vsapp` estándar. Contiene el descriptor de inicio y la imagen GUI horneada, incluidos sus metadatos de recursos y los activos incrustados explícitamente. La comprobación/vista previa de GUI y los comandos ordinarios check/run/inspect de la CLI leen el mismo contenedor. Para ejecutar un `.vsapp` de GUI en el Runtime independiente, instala y habilita `vs-gui` y los paquetes de backend compatibles requeridos en el entorno del proyecto. Recompila los archivos `.vsapp` de GUI sin procesar anteriores. Los backends siguen la política de selección de servicios del entorno instalado; las opciones del host, proyecto y comando pueden anularla. Los editores no codifican RmlUi de forma fija. [Gestor de paquetes](../../../../../../../VeroScriptPackageManager/Resources/Docs/User/es-ES/index.md)

[Tutoriales: Colecciones, navegación y diálogos](../../../../../../../Resources/Docs/Tutorials/es-ES/toolchain/24-gui-collections.md)

Las reglas unificadas de selección automática, explícita y deshabilitada se documentan en [Selección de backend de servicios](../../../../../../../VeroScript/Resources/Docs/User/es-ES/introduction.md#backend-selection).

## Interacciones de escritorio, controles, multiventana y extensibilidad (0.6.1)

- **Arrastre de archivos de escritorio, diálogos de archivos asíncronos y servicios de plataforma**: Platform, SDL3 y GUI admiten `DropFiles` de múltiples archivos (con coordenadas lógicas opcionales, reserva a nivel de ventana, ámbito modal y arrastre de texto independiente), diálogos asíncronos con padre para Abrir/Guardar/Carpeta (`Context::ShowFileDialog`, `FileDialogOptions`, `FileDialogResult`) con enrutamiento por generación del proveedor/ventana/tipo/requestId, y conexión de servicios de escritorio de `Context` (portapapeles tipado, estado de ventana, escala de pantalla, tema del sistema, movimiento reducido/alto contraste, abrir/mostrar/imprimir archivo, bandeja, barra de menús nativa, notificaciones y arrastre saliente de archivos).
- **Comandos, foco, controles y selección múltiple verificada**: Comandos y atajos en ventana (respetando consumo de teclas, IME, ámbito débil expirado y ámbito modal), menús contextuales por clic derecho/teclado, etiquetas de formulario (`label-for`), `tab-index` local, `initial-focus`/`default-action`/`cancel-action` modales, selección múltiple virtualizada verificada (`SelectionMode`, `SelectedKeys`, `SelectedKeysChanged`) en `ListView`, `TableView` y `TreeView` (conservando compatibilidad con `SelectedKey` de selección única), `OnComplete` de animaciones (`Completed`/`Cancelled`/`Replaced`), `CheckBox` de tres estados, `ProgressBar` indeterminado, `ComboBox` con búsqueda, `FormField`, `ToolTip` por foco de teclado (`OpenOnFocus`) y `ResolveDescription`.
- **Tablas, virtualización, cuadrícula responsiva, gestos y controles de entorno de trabajo**: Redimensionamiento/reordenación de columnas de `TableView`, edición de celdas en línea, ordenación/filtrado/agrupación tipada y columnas fijadas; filas virtuales de altura variable, virtualización de `TreeView` (`SetVirtualTree`) y atributos declarativos de ML `bind:items`/`item-template`/`row-height`/`overscan`; `Grid` responsivo para formularios (`FGridTrack`, `FGridBreakpoint`, `ColumnSpan`/`RowSpan`); animaciones de transformación 2D con pruebas de impacto inversas, pellizco/rotación táctil en `ImagePreview` (`PinchGesture`) y `transition` declarativo en VSWCSS; `DatePicker`, `TimePicker`, `ColorPicker`, `RichText`, `ToolBar`, `StatusBar`, `DockPanel` y `DockWorkspace` (`SerializeLayout`/`RestoreLayout`).
- **Multiventana, DnD, accesibilidad, herramientas, CSS externo y extensiones**: `Gui::FApplication` multiventana, DnD por puntero/teclado en ventana (`FInWindowDragDropSession`) y migración de paneles entre ventanas (`FCrossWindowPanelMigrator`), instantánea semántica de accesibilidad (`CaptureAccessibilitySnapshot`) y puente UIA en Win64 (`FWin32UiaBridge`), `gui-preview --inspect` y sincronización con JetBrains GUI, grabación/reproducción determinista de regresiones (`FGuiRecorder`/`FGuiReplayer`), `SwitchResourceSnapshot` / `SwitchResourceSnapshotAtomic` atómicos con recarga en caliente de `.vswcss` externo sin recompilar scripts, puente de extensiones dinámico `vs-gui-*` (`VeroScriptGuiExtensionBridge.h`), pintado de texturas externas compartidas (`FExternalTextureSurface`, `FPaintContext::DrawTexture`) y `FContext::SetWakeupCallback`, además de edición de grafemas O(1) UAX #29 de Unicode 17.0.0.

- **Módulos opcionales de extensión GUI (`vs-gui-media`, `vs-gui-cef`, `vs-gui-webview`)**: Se instalan de forma independiente sobre el puente dinámico de extensiones `vs-gui-*` (`OFF` por defecto en CMake para que las compilaciones base de GUI permanezcan ligeras): `vs-gui-media` (`VeroScriptGuiMedia`, respaldado por `VeroScriptMedia` + `VeroScriptMediaGStreamer`) proporciona widgets de reproducción multimedia; `vs-gui-cef` (`VeroScriptGuiCEF`, respaldado por `VeroScriptCEF`) proporciona renderizado Chromium fuera de pantalla con pintado de texturas externas compartidas y puente JS; `vs-gui-webview` (`VeroScriptGuiWebView`, respaldado por `VeroScriptWebView` + `VeroScriptWebViewBackend`) proporciona vistas web nativas del sistema operativo (WebView2 en Windows, WKWebView en macOS, WebKitGTK en Linux).

<!-- docs-navigation -->

---

[Documentación de usuario](../../../../../../../Resources/Docs/User/es-ES/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
