# VeroScript GUI para IDE de JetBrains

## Instalar y configurar

Instala primero **VeroScript** y después un complemento **VeroScript GUI** compatible. Usa **Settings → Plugins → Install Plugin from Disk** y reinicia cuando se solicite. Para conocer las compilaciones de IDE compatibles y la configuración del Runtime, consulta la guía del complemento base más abajo.

Selecciona un Runtime de VeroScript coincidente en **Languages & Frameworks → VeroScript** siguiendo la
[guía del complemento base](../../../../../VeroScriptJetBrains/Resources/Docs/User/es-ES/index.md).
Instala y habilita `vs-gui` en el proyecto. Para ejecución y vista previa, instala
y habilita también los paquetes de backend compatibles que necesite la aplicación. Los complementos del IDE
no instalan estos paquetes. El resaltado local de marcado y estilos y las sugerencias integradas
funcionan sin Runtime.

## Editar marcado y estilos

Las sugerencias integradas cubren los 53 controles GUI integrados —incluidos `ListView`,
`TreeView`, `TableView`, `TableGroupHeader`, `ComboBox`, `TabView`, `Menu`,
`Dialog`, `ImagePreview`, `FormField`, `DatePicker`, `TimePicker`, `ColorPicker`,
`RichText`, `ToolBar`, `StatusBar`, `DockPanel` y `DockWorkspace`— con
propiedades heredadas de selección/ventanas emergentes, eventos personalizados y propiedades de estilo.
Configura los datos de elementos y la virtualización mediante la API de script GUI. Usa una
versión compatible de `vs-gui` que proporcione estos controles.

`.vswml` usa sintaxis GUI nativa; `.vswcss` es el lenguaje de estilos GUI. No son
HTML ni CSS sin restricciones. `bind:` y `on:` no requieren declaración `xmlns`.
El autocompletado ofrece controles integrados, propiedades heredadas, enlaces de getters,
eventos, propiedades de estilo y pseudoestados admitidos. Respeta mayúsculas/minúsculas y
la configuración de selección del primer elemento de Rider. Los valores `src` de directivas admiten navegación
suave por el sistema de archivos y autocompletado de rutas. Las rutas relativas usan el archivo declarante;
las rutas reconocidas como absolutas por el SO en ejecución usan su raíz del sistema de archivos.
Los separadores siguen ese SO; los caracteres literales de nombre de archivo como `?` permanecen intactos.
Las identidades opacas de recursos del host y las rutas con espacios circundantes recortados por el SDK o escapes de entidades (`&...;`)
no se tratan como rutas locales. Las referencias de rutas simples participan en los renombrados de
archivos/carpetas de Rider; los nombres insertados se escapan para el marcado.

Acepta un atributo con `=` o una propiedad de estilo con `:` para introducir su valor
sin duplicar la puntuación existente. Los valores existentes se conservan. Tab
sustituye el nombre completo, incluidos nombres con guiones y prefijos `bind:`/`on:`.

Los cuerpos en línea `<script>` y `<style>` tienen resaltado léxico, incluido
CDATA. Para edición semántica normal de VS, coloca el código en un archivo `.vs` externo y
referéncialo mediante `<script src="logic.vs" type="App::Logic" />`. Los scripts externos
conservan las funciones LSP del complemento base. La resolución de API GUI y la depuración
dependen de las herramientas nativas y del host configurados; el complemento no genera
enlaces ejecutables para LSP/DAP. La semántica de scripts/enlaces en línea,
los esquemas de widgets personalizados, el formateo y los diagnósticos automáticos del compilador no están
implementados por este complemento. Ejecuta **Check GUI** para la validación nativa.

Cuando el Runtime admite paquetes de proyecto y `vs-gui` está instalado y habilitado,
Rider envía los cambios no guardados de `.vswml` al servidor de lenguaje que analiza los
archivos `.vs` importadores. Esto actualiza el análisis de scripts antes de guardar. La edición local de marcado
sigue disponible con Runtimes anteriores.

Ejemplo de `page.vswml`:

```xml
<Stack Width="100%" Height="100%">
	<style src="page.vswcss" />
	<Text Text="Hello, VeroScript GUI!" />
</Stack>
```

Ejemplo de `page.vswcss`:

```css
:root {
    padding: 16px;
    gap: 12px;
    color: #edf4fc;
    background-color: #101927;
    font-size: 18px;
}
```

Consulta la [guía nativa del framework](../../../../../../../../Modules/Multimedia/VeroScriptGui/Resources/Docs/User/es-ES/Reference/Framework.md)
y [Showcase](../../../../../../../../Modules/Multimedia/VeroScriptGui/Resources/Examples/Showcase/page.vswml).
Los controles personalizados desconocidos no se marcan como no válidos simplemente por estar ausentes
del catálogo integrado de autocompletado.

## Comprobar, previsualizar y empaquetar

Haz clic derecho en una entrada local `.vswml`, `.vs` o `.vsapp` y abre **VeroScript GUI**.
`.vswcss` se comprueba mediante su entrada de marcado propietaria, no se ejecuta directamente.

| Tarea | Comportamiento |
| --- | --- |
| Check GUI | Llama a `gui-check`; comprueba/compila sin invocar el punto de entrada de la aplicación ni abrir una ventana de vista previa. |
| Preview GUI | Llama a `gui-preview`; ejecuta la entrada en una ventana nativa independiente. Detén desde Rider o cierra la ventana. |
| Configure GUI Application Baking | Abre una configuración de compilación. Revisa la salida `.vsapp` y los activos, luego usa Run para llamar a `gui-compile`. |

Comprobar o empaquetar código fuente puede ejecutar procesadores de compilación basados en scripts. Usa un
Runtime completo coincidente con su VM y habilita el paquete `vs-gui` instalado en el proyecto.
Estas tareas no requieren un proveedor JIT de ejecución.

El selector de ejecución puede crear una configuración **VeroScript GUI**. Las configuraciones producidas
por contexto se ofrecen para `.vswml`; la ejecución/depuración ordinaria de `.vs` permanece en el
complemento base. Actualmente las tareas GUI proporcionan **Run**, no un lanzamiento DAP consciente de GUI.
Para un dominio de depuración preparado por el host, usa el flujo de conexión documentado del complemento base.
La vista previa es explícita y no existe diseñador integrado en el editor; el Runtime
correspondiente admite instantáneas del inspector de solo lectura `gui-preview --inspect` y
recarga en caliente de `.vswcss` externos sin recompilar scripts.

## Detalles de configuración

- Las acciones contextuales heredan la plantilla de configuración GUI y limpian opciones que
  no se aplican a la tarea/entrada elegida. Se conserva una salida de empaquetado personalizada aplicable.
- Se heredan las opciones de Runtime, idioma y compilador del proyecto. El JSON de compilador
  específico de ejecución no cambia la configuración de edición. Las rutas heredadas conservan su
  origen de proyecto; las anulaciones relativas de ejecución usan el directorio de trabajo.
- Las entradas contextuales usan `$PROJECT_DIR$`. Deja el directorio de trabajo en blanco para la
  raíz del proyecto. Las referencias relativas a archivos dentro de ML/CSS usan su archivo fuente declarante.
- **Package environment** selecciona `--path`. Los campos de backend en blanco omiten la
  anulación y heredan los valores predeterminados del Runtime/paquete. `auto` delega la selección
  de proveedor al host nativo; `none` deshabilita el servicio. Deshabilitar un servicio de vista previa
  obligatorio informa un error. Un valor de backend explícitamente vacío almacenado en
  el entorno nativo significa `none`, a diferencia de un campo en blanco aquí. Instala y habilita
  los paquetes de backend compatibles necesarios en el entorno de proyecto seleccionado.
- La fábrica estándar `Context` recurre a `rmlui` solo cuando el constructor,
  la invocación y los valores predeterminados de fábrica no proporcionan ninguna elección GUI. Los valores explícitos `auto` y
  `none` se conservan. Estos seis campos de backend cubren servicios GUI; las opciones de ejecución
  VM/JIT son independientes.
- Check y Bake usan ejecución VM; Preview conserva los valores predeterminados nativos de ejecución.
- Las rutas de entrada almacenadas normalizan únicamente los separadores nativos; las barras invertidas en nombres de archivo POSIX permanecen literales.
- Los argumentos de vista previa siguen a `--`. El límite opcional positivo `int64` de fotogramas es
  solo para `.vswml`; en blanco o `0` significa ilimitado. Los scripts y artefactos `.vsapp`
  son propietarios de sus bucles de ejecución.
- El empaquetado acepta `.vswml` o `.vs`, una salida terminada en `.vsapp`, un nombre opcional
  y una matriz JSON de activos como `["assets/logo.png"]`. La salida no puede
  sobrescribir la entrada ni un activo listado. La salida predeterminada de la configuración está
  en `.tmp/gui/`; cámbiala para un artefacto persistente.
  Un nombre explícito de paquete comienza por una letra ASCII y tiene como máximo 255 caracteres usando
  `A–Z`, `a–z`, `0–9`, `.`, `_` o `-`.
- El entorno es un objeto JSON de valores de cadena. La herencia del entorno padre
  es configurable. Los errores nativos de código fuente proporcionan enlaces de línea cuando el archivo existe
  localmente. Los comandos de Runtime no compatibles y los fallos de proveedor permanecen visibles en
  la consola.

Con la herencia del entorno padre deshabilitada en Linux o macOS, establece un `XDG_CACHE_HOME` o `HOME` absoluto en el entorno de la configuración si el Runtime requiere un directorio de caché de paquetes.

<!-- docs-navigation -->

---

[Documentación para usuarios](../../../../../../../../Resources/Docs/User/es-ES/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
