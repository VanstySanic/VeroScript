# VSWML y VSWCSS

> Esta página describe el cargador nativo `FMarkupProgram`. Para importaciones ordinarias de VS, esquemas de anotaciones, constructores generados, propiedades/eventos personalizados y fábricas tipadas, consulta la [guía del framework](Framework.md). Las restricciones del adaptador nativo que se muestran a continuación se aplican a esa API de carga.

Utiliza la API pública en `VeroScriptGuiMarkup.h` para cargar marcado en un árbol `FWidget` con propiedades tipadas y eventos enrutados, y luego adjúntalo a un contexto existente. Se admiten texto, fuentes, imágenes, dibujo personalizado y controles básicos. El cargador nativo registra solo `Widget` por defecto; utiliza la ruta de compilación de VS consciente de esquemas para la biblioteca de controles integrada y sus propiedades/eventos tipados, o proporciona explícitamente fábricas de tipos nativos. El formato de marcado no requiere un backend concreto de disposición o gráficos.

## Carga

```cpp
#include "VeroScriptGuiMarkup.h"
#include <utility>

bool LoadMarkupUi(const std::string& Entry,
				  std::shared_ptr<VeroScript::Gui::FWidget>& OutRoot,
				  std::string& Error)
{
	using namespace VeroScript;
	Gui::FMarkupSource Source;
	Gui::FMarkupDiagnostic Diagnostic;
	if (!Gui::ReadMarkupFile({}, Entry, Source, Error))
	{
		return false;
	}
	Gui::FMarkupCompileOptions Options;
	Options.Read = Gui::ReadMarkupFile;
	auto Program = Gui::FMarkupProgram::Compile(Source, Options, Diagnostic);
	if (!Program)
	{
		Error = Diagnostic.Format();
		return false;
	}
	auto Root = Program->Create({}, Diagnostic);
	if (!Root)
	{
		Error = Diagnostic.Format();
		return false;
	}
	OutRoot = std::move(Root);
	Error.clear();
	return true;
}
```

Adjunta la raíz devuelta a un `FContext` existente con `SetRoot` y completa un `Update` exitoso antes de renderizar. La función de carga por sí sola no crea ninguna ventana, dispositivo ni backend.

El host elige la ruta de entrada. Las referencias internas `src` se resuelven en relación con el archivo declarante, independientemente del directorio de trabajo. Un `FMarkupReader` personalizado puede usar identidades opacas de módulo/recurso en su lugar. `GetDependencies` expone instantáneas inmutables de código fuente leídas por el frontend; las importaciones transitivas de VS siguen siendo responsabilidad de Core. La compilación no necesita ventana ni GPU. Cada `Create` produce widgets y estado de scripts independientes. Las instancias sobreviven al `Program` compilado. La recarga/recompilación mediante `FMarkupProgram::Create` es explícita y no proporciona recarga en caliente automática ni migración de estado; para la recarga en caliente de `.vswcss` externo entre contextos sin recompilar scripts, utiliza `FContext::SwitchResourceSnapshotAtomic`.

Las rutas del sistema de archivos pasadas como cadenas son UTF-8. Cuando las fuentes de MSVC o las definiciones de macros generadas contengan rutas no ASCII, compila esas fuentes con `/utf-8`.

## Marcado y componentes

- UTF-8, una raíz, sintaxis estilo XML sensible a mayúsculas y minúsculas, atributos entre comillas, comentarios, CDATA, cinco entidades XML con nombre y entidades numéricas. `bind:` y `on:` son integrados; no declares `xmlns`.
- Cualquier widget registrado puede ser la raíz de instancia ordinaria. Cada widget puede contener múltiples hijos; las etiquetas emparejadas y de autocierre son equivalentes.
- Directivas de raíz: múltiples `import`/`style`, como máximo un `script`. Las importaciones `.vswml` deben contener componentes; las importaciones `.vs` contienen script. Los estilos aceptan `src` o contenido en línea. Las directivas anidadas dentro de widgets se rechazan.
- Los nombres originales de propiedades y las marcas (`Mark`) funcionan, como `Width`/`width`, `HitTest`/`hit-test`; se rechazan grafías duplicadas para una misma propiedad. ML reserva `id` y `class` en minúsculas; los valores distinguen mayúsculas y minúsculas.
- Los atributos ordinarios son literales fijos. `bind:gap="ReadGap"` o `bind:gap="{ Count + 1 }"` instala un getter. `on:pointer-down="Increment"` o `on:pointer-down="{ Count = Count + 1; }"` instala un manejador. El código entre llaves utiliza expresiones/sentencias normales de VS.

```xml
<Widget id="root">
    <import src="card.vswml" />
    <style src="page.vswcss" />
    <preview-card id="first"><Widget Height="20px" /></preview-card>
    <PreviewCard id="second" />
</Widget>
```

```xml
<!-- card.vswml -->
<component type="Demo::PreviewCard" mark="preview-card" base="Widget">
	<template><Widget id="content" Height="40px" /></template>
	<style>:root { padding: 8px; } #content { background-color: #4080c0; }</style>
</component>
```

`type` es el nombre de tipo calificado de VS; su nombre corto y la marca opcional `mark` son etiquetas. Un componente tiene exactamente un `template`. `base` puede referirse a un componente ML importado o a una fábrica nativa registrada. Las plantillas y estilos se expanden de la base a la derivada; se rechazan plantillas/herencias recursivas. Esto es herencia de plantillas del frontend, no el protocolo completo arbitrario de exportación/herencia de clases VS/ML.

Las plantillas de componentes tienen ámbitos privados de ID, estilos y scripts. Las páginas ven las raíces de los componentes, no los elementos internos. `FMarkupProgram::Find(componentRoot, "content")` consulta el ámbito del componente. Los hijos añadidos en un sitio de uso conservan su ámbito declarante. Los hijos internos existentes de las fábricas nativas también son privados. Las llamadas nativas arbitrarias a `AddChild` después de la creación no añaden automáticamente pertenencia al ámbito ML. Los ID duplicados fallan, incluidos los cambios atómicos de ID.

## Estilos y propiedades

```css
:root { --space: 8px; layout: vertical; padding: 12px; gap: var(--space); }
preview-card { height: 80px; background-color: #203040; }
#first { padding: 10px 12px; }
Widget > .accent { width: 50%; }
preview-card:hover { background-color: #4080c0; }
```

Selectores: tipo original/Mark, `*`, `.class`, `#id`, compuestos, descendiente, `>`, listas separadas por comas; estados: `:root`, `:hover`, `:active`, `:focus`, `:focus-within`, `:disabled`, `:checked`, `:read-only`. Los estados se actualizan en `Update` después del despacho de entrada. Reenvía los eventos normalizados de cancelación, foco/ciclo de vida y restablecimiento de Platform; el restablecimiento de entrada limpia el estado de GUI.

Precedencia: valor predeterminado → tema → estilos de plantilla → estilos de uso → literal/getter local. Dentro de un ámbito, compara la especificidad de ID, clase/estado y tipo, y luego el orden en el código fuente. La precedencia de ámbito va antes que la especificidad entre ámbitos. `FMarkupProgram::SetTheme` establece o elimina el tema del entorno de ejecución de la instancia. `SetClasses`/`SetId` afectan a la siguiente actualización. Solo se aceptan propiedades habilitadas para estilo en CSS. Las propiedades base exponen enlaces de getter. El compilador usa esquemas `GuiProperty` para distinguir valores simples de propiedades `Attribute` enlazables en controles concretos.

| Nombres originales | Marcas CSS | Permitido en CSS |
| --- | --- | --- |
| Width, Height, Padding, Gap | width, height, padding, gap | Sí |
| Layout, Visibility, Opacity, Background | layout, visibility, opacity, background-color | Sí |
| HitTest, Enabled, Focusable | hit-test, enabled, focusable | No; solo configuración ML/local |

Las longitudes aceptan números, `px`/`dp`, porcentajes y `auto`, sujetas a la validación de la propiedad. `Padding` acepta de una a cuatro longitudes en píxeles no negativas. `Background` acepta RGB/RGBA hexadecimales, `rgb`/`rgba` y colores con nombre básicos, convirtiendo sRGB codificado a RGBA lineal nativo. El análisis no cambia la configuración regional del proceso. Las propiedades personalizadas heredan los valores calculados de su padre y admiten `var(--name, fallback)` con reserva anidada. Las variables faltantes, ciclos y tipos resultantes no válidos informan ubicaciones de origen. La herencia de variables ocurre dentro de un entorno de ejecución ML; los árboles creados por separado no comparten variables implícitamente. La tipografía se hereda como se describe a continuación; otras propiedades ordinarias no adquieren reglas de herencia de HTML.

Los selectores no admitidos, RCSS arbitrario, `!important`, reglas `@` y animaciones CSS `@keyframes`/fotogramas clave se diagnostican (la propiedad declarativa `transition` de VSWCSS es compatible en 0.6.1). Los controles/propiedades/eventos desconocidos y los nodos de texto sin procesar son errores. `Set` reemplaza un getter local; `Clear` elimina el origen local, exponiendo el estilo/valor predeterminado actual sin restaurar un getter antiguo. Los errores de getter hacen fallar la actualización.

## Scripts VS opcionales

Compila con `-DVEROSCRIPT_GUI_SCRIPTING=ON` y enlaza `VeroScript::GuiScript`. Reutiliza el objetivo `VeroScriptCpp` del host o encuentra el SDK de C++ Runtime correspondiente mediante `CMAKE_PREFIX_PATH`. El marcado y los estilos estáticos no necesitan dependencia de Core. Configura `FMarkupScriptOptions.Engine` como para la incrustación ordinaria de VS y luego pasa `MakeMarkupScriptFactory(options)` a `Program->Create`.

```xml
<Widget>
    <script><![CDATA[
    public:
        int64 Count = 0;
        @GuiMethod(Mark = "increment")
        void Increment()
        {
            Count = Count + 1;
        }
    ]]></script>
    <Widget id="bar" Height="32px"
            bind:width="{ VS::Gui::Length::Percent(20 + cast&lt;double&gt;(Count % 8) * 10) }"
            on:pointer-down="increment" />
</Widget>
```

El script en línea contiene miembros de clase. Las páginas reciben un objeto de estado independiente; el estado de componente deriva de `VS::Gui::Widget`, refiriéndose a la raíz nativa existente del componente. Construye todo el árbol, construye el estado del script y luego instala getters y eventos. Los constructores pueden consultar `elements` inicializados, pero la disposición y el montaje no están completos. Los enlaces se actualizan en cada `Update` siguiendo las reglas normales de caché/dependencia/solo lectura de Gui.

Una página ordinaria puede usar en su lugar `<script src="logic.vs" type="App::Logic" />`. El `context` generado es una instancia de esa clase. Los miembros públicos sin calificar se resuelven contra él, las variables locales ocultan normalmente y siguen aplicándose las reglas de acceso de VS. Las expresiones sin estado funcionan sin un bloque de script. Los hosts pueden proporcionar un `IMarkupScriptContext` como tercer argumento de `Create` en lugar de un bloque de script; ambos no pueden coexistir. Los componentes usan su propio contexto.

Los nombres integrados son `self`, `context`, `elements`; los manejadores también reciben `sender`, `event`, `arg0`/`arg1`. El contexto en línea es el estado actual; el `this` de un componente expone los métodos base `GetX`/`SetX`/`ClearX`. `elements.Find(id)` puede devolver nulo; `Require(id)` falla cuando falta. Las vistas retienen widgets débilmente. Los métodos getter/manejador con nombre requieren `@GuiMethod`; funcionan tanto el nombre original como la marca opcional `Mark`. Los nombres de anotaciones de GUI y los nombres de sus opciones ignoran mayúsculas y minúsculas ASCII. Los nombres de anotaciones de Core siguen distinguiendo mayúsculas y minúsculas por defecto; la reflexión `find_arguments(name)` sigue utilizando la grafía exacta del argumento almacenado. Los valores `Mark` siguen distinguiendo mayúsculas y minúsculas. Los manejadores enrutados aceptan cero argumentos, `Event`, el emisor `Widget`, o emisor más `Event`; las firmas incompatibles o ambiguas fallan. Los manejadores enrutados devuelven `void`. Los delegados personalizados `GuiEvent` conservan sus tipos declarados de parámetro y retorno a través de la ruta del compilador.

`Event` expone `Target`/`CurrentTarget`, `X`/`Y`/`DeltaX`/`DeltaY`/`Pressure`, `Type`/`Key`/`ScanCode`/`Button`/`Modifiers`/`Buttons`, `PointerId`/`DeviceId`/`WindowId`/`TimestampNanoseconds`, `Text`/`SelectionStart`/`SelectionLength`, `Repeat`/`Synthetic`. Los valores numéricos siguen los contratos de Platform. `StopPropagation`, `StopImmediatePropagation` y `PreventDefault` solo son válidos durante el despacho síncrono. Un evento retenido guarda datos de entrada y referencias débiles a widgets, no un marco de pila nativo prestado.

Las expresiones normales de la biblioteca estándar funcionan: tras importar `attribute.vs`, `{ Value.get() }` lee un `std::attribute<double>` y un evento puede llamar a `Value.set(...)` para la siguiente actualización. La localización y el formato usan llamadas ordinarias de VS y los servicios Core del host; `Text` y los controles editables están disponibles; no existe ninguna sintaxis implícita de claves de localización en ML. Enlaza texto a llamadas normales de localización/formato de Core.

Las directivas `import` de ML usan el lector suministrado; `ReadMarkupFile` solo resuelve referencias relativas al sistema de archivos. Para importar una biblioteca estándar mediante ML, proporciona un lector que la resuelva o realiza la importación normal de Core dentro de un archivo VS externo. La configuración de búsqueda de importaciones de Core no cambia implícitamente el lector de ML.

La configuración del motor conserva sus requisitos habituales de ciclo de vida de incrustación. Los catálogos `ModuleEnvironment` existentes se componen con los enlaces de Gui sin mutar el entorno publicado; los conflictos de identidad/nombre son errores. La compilación, creación, llamadas y destrucción son operaciones del hilo propietario. Si el estado del script se libera finalmente en otro hilo, llama a `CollectMarkupScripts` en su hilo de creación antes de cerrar el host.

Las fábricas nativas deben devolver widgets nuevos en el hilo propietario, incluidos todos los descendientes; se rechazan los nodos inicializados o que ya pertenecen a ML. En expresiones y bloques de enlace, `self`, `context`, `elements`, `sender`, `event`, `arg0` y `arg1` están reservados. Las variables locales, parámetros de lambda, enlaces de `foreach`/`catch` y alias de tipos locales no pueden redeclararlos.

## Alcance admitido

Están disponibles los esquemas `GuiWidget`/`GuiProperty`/`GuiEvent`, constructores, artefactos horneados, importaciones directas de ML y vista previa por CLI. Se proporcionan controles básicos, de colección y de navegación, incluidos diálogos modales. Los complementos opcionales del editor se documentan por separado. La CLI con GUI habilitado registra `gui-check`/`gui-compile`/`gui-preview`; los comandos y las fábricas tipadas se describen en la [guía del framework](Framework.md). La funcionalidad no admitida no recurre silenciosamente a HTML/RML.

Utiliza el [marcado de contador](../../../../Examples/Markup/counter.vswml), el [marcado de componente](../../../../Examples/Markup/card.vswml) y la [hoja de estilo compartida](../../../../Examples/Markup/layout.vswcss) como entradas. Estos ejemplos se incluyen con la documentación integrada de Resources; no asumas que un archivo funcional de SDK contiene un directorio de ejemplos.

## Validar un candidato o reemplazar una hoja de estilo desde C++

<a id="native-gui-validation"></a>

Utiliza un SDK de GUI cuya cabecera `VeroScriptGuiContext.h` declare `ValidateCandidate` y `ReplaceStyleSheet`. En el hilo propietario inactivo de GUI, llama a `ValidateCandidate` sobre el `FContext` activo. Prepara tu candidato en un contexto separado y llama a `Update` en ese contexto para comprobar su disposición. El árbol actual y sus suscripciones son de solo lectura durante la devolución de llamada. Las lecturas de propiedades en el árbol activo recuperan valores confirmados, incluidas las propiedades heredadas. Una propiedad sin valor confirmado informa `gui.binding_uninitialized`. Devolver `false` rechaza el candidato. Cambia tú mismo al nuevo contexto después de que la validación tenga éxito.

Para una actualización solo de estilos, compila el reemplazo con `FStyleSheet::Compile` o `CompileTyped` según corresponda, usando la identidad de origen original. Llama a `FContext::ReplaceStyleSheet(scope, sourceIdentity, replacement, error)` con el ámbito de declaración del adjunto. Para un ámbito de marcado, obténlo de su raíz mediante `GetDeclarationScope()`. El ámbito y la identidad deben identificar exactamente una hoja adjunta. El método valida la cascada de reemplazo antes de aceptarla, de modo que una hoja rechazada deja la actual en su lugar. Tras tener éxito, llama a `Update` antes de renderizar. Los widgets existentes se reutilizan y se aplican las reglas normales de disposición y foco.

## Texto, fuentes, imágenes y dibujo

`Text` es UTF-8 literal, nunca interpretado como RML. Utiliza `Text="..."` o un enlace de atributo de cadena; el texto de cuerpo ML sin procesar y el marcado mixto en línea siguen sin ser compatibles. Familia/tamaño/grosor/estilo de fuente, color/alineación de texto, espacios en blanco, elipsis, altura de línea, espaciado entre letras, dirección e idioma se heredan del padre a menos que se configuren localmente. `Direction` establece la dirección base del párrafo: `auto`/`ltr`/`rtl`. `auto` usa el primer carácter fuerte de cada párrafo, recurriendo a LTR; `Language` selecciona el idioma de modelado y no anula la dirección automática. RmlUi dispone segmentos de dirección mixta conservando valores UTF-8 lógicos y desplazamientos de selección por puntos de código. En ML `Direction="auto" Language="ar"` y en CSS `direction: auto; language: ar;` utilizan estas mismas propiedades; la alineación izquierda/derecha sigue siendo física.

Consulta [Contratos del framework GUI — Texto, fuentes, imágenes y dibujo](Framework.md#image-resources).

El contenido integrado de imagen y texto precede a los widgets hijos en la disposición predeterminada, en orden imagen/texto/hijos; cambiar propiedades o reconstruir el árbol conserva este orden.

Los getters de `Image`, `BackgroundImage` y `MaskImage` devuelven identidades/URL resueltas tanto para valores literales como enlazados, de modo que reenviarlos a otro módulo conserva el origen del recurso.

Consulta [Contratos del framework GUI — Texto, fuentes, imágenes y dibujo](Framework.md#compositor-properties).

[Framework](Framework.md)

| Propiedad | Marca CSS | Estilo |
| --- | --- | --- |
| Text, Image | text, image | No |
| FontFamily, FontSize, FontWeight, FontStyle | font-family, font-size, font-weight, font-style | Sí |
| TextColor, TextAlign, WhiteSpace, TextOverflow | color, text-align, white-space, text-overflow | Sí |
| LineHeight, LetterSpacing, Direction, Language | line-height, letter-spacing, direction, language | Sí |
| CornerRadius, ClipContent | border-radius, clip-content | Sí |
| BorderWidth, BorderColor | border-width, border-color | Sí |
| Cursor | cursor | Sí |
| BackgroundImage, MaskImage, BoxShadow | background-image, mask-image, box-shadow | Sí |
| Transform, Filter, BackdropFilter | transform, filter, backdrop-filter | Sí |

Consulta [Contratos del framework GUI — Texto, fuentes, imágenes y dibujo](Framework.md#native-resource-services).

Cursor: `VS::Gui::Cursor`; en ML `Cursor="pointer"`; en CSS `cursor: pointer`. Se hereda y admite enlaces `Attribute`. `Auto` selecciona el comportamiento del control y `None` oculta el cursor. Consulta [Framework](Framework.md) para servicios de puntero y notificaciones de límites de ventana.

## Colecciones declarativas, transiciones y recarga en caliente de CSS externo (0.6.1)

- **Colecciones virtualizadas declarativas**: `ListView`, `TableView` y `TreeView` admiten los atributos declarativos de colección ML `bind:items`, `item-template`, `row-height` y `overscan`, junto con atributos de selección múltiple (`selection-mode`, `selected-keys`, `on:selected-keys-changed`).
- **Foco, etiquetas y atributos modales**: Los widgets aceptan `label-for`, `tab-index` local y los atributos modales `initial-focus`, `default-action` y `cancel-action`. `Grid` acepta `column-tracks`, `row-tracks` y `breakpoints` en ML y VSWCSS.
- **Transiciones declarativas en VSWCSS y recarga en caliente de CSS externo**: VSWCSS admite `transition` (`FStyleTransition`) para propiedades de presentación animables (incluida `transform` 2D). Las hojas de estilo `.vswcss` externas referenciadas por `<style src="..." />` pueden recompilarse e intercambiarse entre uno o más contextos mediante `FContext::SwitchResourceSnapshot` / `FContext::SwitchResourceSnapshotAtomic` sin recompilar scripts.

<!-- docs-navigation -->

---

[GUI](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/es-ES/index.md)

[en-US](../../en-US/Reference/Markup.md) · [de-DE](../../de-DE/Reference/Markup.md) · [es-ES](Markup.md) · [fr-FR](../../fr-FR/Reference/Markup.md) · [it-IT](../../it-IT/Reference/Markup.md) · [ja-JP](../../ja-JP/Reference/Markup.md) · [ko-KR](../../ko-KR/Reference/Markup.md) · [pt-BR](../../pt-BR/Reference/Markup.md) · [ru-RU](../../ru-RU/Reference/Markup.md) · [zh-CN](../../zh-CN/Reference/Markup.md) · [zh-TW](../../zh-TW/Reference/Markup.md)
