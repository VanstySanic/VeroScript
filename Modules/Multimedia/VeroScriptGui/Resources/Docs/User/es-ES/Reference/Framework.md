# Contratos del framework GUI

## Alcance

El framework incluye árboles de widgets nativos y de scripts, ámbitos de declaración, generación de esquemas, compilación ML/CSS, fábricas tipadas, enlaces/eventos, Context/Application, temas, animación básica de presentación, instantáneas de fotogramas i18n y horneado sin conexión de aplicaciones. Se proporcionan controles básicos, de colección y de navegación, incluidos diálogos modales. Los complementos opcionales del editor se documentan por separado.

Esta referencia sigue el código fuente actual de Gui. Cuando utilices un SDK instalado, elige proveedores que coincidan con el contrato y la compilación de GUI de ese SDK.

## Compilación de scripts

Registra los enlaces nativos de GUI y configura el motor antes de la compilación. El framework se importa implícitamente. `VeroScript::Gui` nativo y `VS::Gui` de scripts son API independientes.

Una CLI con GUI habilitado configura automáticamente las dependencias del framework de scripts cuando la compilación ordinaria o `--check` necesita características de GUI. Los programas GUI existentes no necesitan ninguna opción adicional. Las tareas explícitas `gui-*` y `ConfigureGuiScriptEngine` nativo mantienen su importación implícita del framework.

Una variable, campo o parámetro llamado `Gui` por sí solo no importa el framework. Las referencias a espacios de nombres, anotaciones GUI, macros e importaciones que no pueden inspeccionarse conservan su comportamiento de importación requerido o conservador.

```cpp
@GuiWidget(Mark="frame")
export class Frame : public VS::Gui::Widget
{
public:
	Frame()
	{
		part = VS::Gui::Widget::Create();
		AddInternalChild(part);
	}
	@GuiMethod(Mark="advance")
	void Advance()
	{
		SetAmount(GetAmount() + 1);
	}
private:
	void OnAmountChanged()
	{
		part.SetGap(GetAmount());
	}

	@GuiProperty(Style, Mark="amount")
	std::attribute<double> Amount = std::attribute<double>(2);
	VS::Gui::Widget part;
};

void main()
{
	Frame frame = Frame::Create().Amount(4)[{
		VS::Gui::Widget::Create().Id("content")
	}];
}
```

GUI registra los nombres de anotaciones para coincidencia sin distinción de mayúsculas y minúsculas ASCII; su procesador de compilación también reconoce nombres de parámetros sin distinciones de mayúsculas y minúsculas ASCII. Los nombres de anotaciones de Core distinguen mayúsculas y minúsculas por defecto. La reflexión mediante `find_arguments(name)` sigue coincidiendo exactamente con la grafía del parámetro almacenado, incluso para anotaciones de GUI. Los valores `Mark`/`Id`, las etiquetas/atributos ML y los identificadores CSS siguen distinguiendo mayúsculas y minúsculas. Funcionan tanto los nombres de declaración originales como los valores opcionales `Mark`. ML usa `id` y `class` en minúsculas.

Los constructores mantienen configuraciones independientes y toman instantáneas de los arreglos de hijos. La conversión crea un widget nuevo, aplica su plantilla, luego la configuración del llamador y después la sincronización inicial. Los constructores pueden crear hijos internos. La evaluación de getters y los ganchos de cambio se difieren hasta que se completa la configuración. El contenido externo reemplaza solo los hijos externos.

Cada tipo de widget declarante tiene su propio ámbito de nombres interno. `elements.Find`/`Require` se resuelven dentro de ese ámbito. Los ámbitos de componentes anidados existentes permanecen privados. Las páginas ordinarias poseen un estado de script interno separado y devuelven el tipo raíz real de la etiqueta. `elements.Find("part")` devuelve `nullptr` cuando no se encuentra ningún widget; `elements.Require("part")` asegura que la búsqueda tenga éxito.

`AddInternalChildren(values)` añade hijos privados de componente en un solo lote, en orden de entrada. Úsalo cuando un componente cree varios widgets internos. `AddInternalChild` añade un hijo al final y `PrependInternalChild` coloca uno antes de los demás hijos internos. Reemplazar el contenido redactado con `SetChildren` conserva los hijos internos. Realiza los cambios estructurales fuera de los getters de propiedades.

## ML y CSS compilados

`page.vswml` puede importar el tipo `Frame` mostrado arriba:

```xml
<Widget Layout="Vertical">
    <import src="frame.vs" />
    <style src="page.vswcss" />
    <script><![CDATA[
    public:
        double Counter = 3;
        @GuiMethod(Mark="read-amount")
        double ReadAmount() const { return Counter; }
        @GuiMethod void Increment() { Counter++; }
    ]]></script>
    <frame id="card" class="card"
           bind:amount="read-amount"
           on:pointer-down="Increment">
        <Widget id="extra" Height="20px" />
    </frame>
</Widget>
```

`page.vswcss`:

```css
:root { padding: 12px; gap: 8px; }
.card { amount: 5; }
.card:hover { background-color: #335577; }
```

El enlace tiene prioridad sobre el valor `amount` del estilo. Los elementos hijos siguen siendo contenido normal. El evento modifica el estado de la página; una actualización posterior de GUI vuelve a evaluar el enlace. `bind:` y `on:` son prefijos integrados sin declaraciones `xmlns`. Las propiedades simples aceptan solo literales fijos; las propiedades `Attribute` también aceptan getters con nombre o enlaces `{ expression }`.

Los manejadores con nombre usan `GuiMethod`; los eventos de delegado personalizados usan `GuiEvent`. Los manejadores enrutados nativos aceptan cero argumentos, `Event`, un emisor compatible, o emisor más `Event`. Los eventos personalizados conservan sus tipos declarados de retorno y parámetros. Los bloques de eventos en línea usan `{ statements }`; los atributos no reconocidos y el CSS no admitido se diagnostican.

## Propiedades, actualizaciones y ciclo de vida

Las fuentes son valores predeterminados de tipo, estilos, valores/enlaces locales y una presentación de animación independiente. `SetX` reemplaza un enlace local; `ClearX` elimina la configuración local y muestra el estilo/valor predeterminado actual. Un getter opcional sin valor continúa con la siguiente fuente; las excepciones hacen fallar la actualización.

Los getters se evalúan en rondas seguras de sincronización y se almacenan en caché por ronda/revisión. Fuera de esas rondas, las propiedades enlazadas devuelven el último valor confirmado. La recursión en la misma propiedad y la mutación desde un getter fallan. Los ganchos de cambio personalizados confirman su caché solo tras completarse con éxito.

La inicialización se ejecuta en los hijos antes que en los padres y se completa una vez por instancia; el montaje se ejecuta en los padres antes que en los hijos; el desmontaje se ejecuta en los hijos antes que en los padres. Los cambios de estado desde ganchos de montaje se sincronizan antes de la disposición; los cambios desde ganchos de disposición se sincronizan en el siguiente `Update`. Las notificaciones de disposición fallidas y no entregadas permanecen pendientes para una actualización posterior; las notificaciones exitosas no se repiten sin otro cambio de disposición. Las devoluciones de llamada de disposición pueden leer la geometría actual completa, mientras que la entrada y el renderizado requieren una actualización exitosa.

`Context.Update` recibe segundos transcurridos monotónicamente crecientes. `Post` es seguro para hilos; las devoluciones de llamada aceptadas y su limpieza se ejecutan en el hilo propietario, en lotes estables. El trabajo publicado por trabajo se ejecuta en una actualización posterior. Las ediciones estructurales durante la evaluación o el ciclo de vida deben publicarse mediante `Post`.

El cierre rechaza nuevas operaciones incluso si la limpieza del backend necesita un reintento. Las referencias finales liberadas en otro hilo se retiran; llama a la recolección de `Context`/`Application`/adaptador en el hilo creador antes de cerrar el host.

`Application` convierte las excepciones de limpieza del proveedor en errores y retiene los recursos sin terminar y su arrendamiento de bombeo de eventos. El `Close` explícito puede reintentarse; la limpieza fallida durante la liberación final se reintenta mediante `CollectRetired` en el hilo propietario.

## Temas, animación y localización

`Context.SetTheme` acepta CSS tipado; `ClearTheme` lo elimina. Los temas son la capa de estilo más baja dentro de cada ámbito de declaración, incluidos los ámbitos sin hojas de estilo locales. Los estilos locales y los valores de setter conservan la prioridad. Los candidatos de estilo no válidos no publican una ronda de estilos parcial.

Los métodos nativos `Animate`/`StopAnimation`/`GetPresentation` y los de scripts `AnimateX`/`StopXAnimation`/`GetPresentedX` admiten `Width`, `Height`, `Padding`, `Gap`, `Opacity` y `Background`. Los extremos de longitud deben compartir una unidad distinta de `auto`. `AnimationOptions` proporciona `Duration`, `Delay`, `MaxStep`, `Easing` y `HoldEnd`. El tiempo comienza en la siguiente muestra; los widgets desconectados se pausan. Al finalizar se muestra el valor base actual a menos que esté establecido `HoldEnd`. `GetX` continúa devolviendo la propiedad base.

`Context.SetLocalization` adjunta un contexto i18n de Core. `GetLocalizationSnapshot` devuelve la vista inmutable capturada una vez al inicio del fotograma de GUI. Los cambios de idioma o proveedor se vuelven visibles en el siguiente fotograma. Las descripciones de texto y los argumentos tipados de Core se conservan; Gui no analiza sintaxis ICU ni trata cadenas como claves de localización.

## Fábricas y recursos

Importa un recurso ML antes de cargar su fábrica:

```cpp
import "page.vswml";
using namespace VS::Gui;

void main()
{
	auto factory = VS::Gui::LoadFactory<VS::Gui::Widget>("page.vswml");
	VS::Gui::Widget page = factory.Create();
}
```

`LoadFactory` valida el tipo raíz solicitado antes de la construcción. Una página no tiene contexto, tiene un contexto externo automático o requiere un contexto proporcionado. Estos modos no se pueden combinar. Los componentes se usan a sí mismos como contexto. Los contextos proporcionados se empaquetan actualmente por su tipo estático exacto; realiza la conversión ascendente al tipo declarado antes de pasar un objeto derivado.

Un host puede declarar contextos de negocio obligatorios y códecs de valores en `FGuiCompilationConfiguration`. Los analizadores de literales/estilos son funciones VS visibles ordinarias de cadena al tipo de valor declarado; el perfil inmutable participa en la identidad de compilación.

Las referencias del sistema de archivos son relativas al módulo ML/CSS/VS declarante. Las identidades opacas de recursos de Core conservan proveedor/módulo/grupo/ruta y usan `ReadResource`. Nunca se normalizan como rutas del sistema de archivos. Las entradas faltantes participan en el registro de dependencias de Core.

`BakeGuiApplication` produce una imagen interna de aplicación Core, conservando los metadatos de GUI. Los consumidores de imágenes nativas usan `ReadPackage`, `RegisterGuiArtifactBindings` y `LoadPackage` de `Session` con esa imagen. El comando `gui-compile` utiliza además el servicio Application para envolverla en un contenedor ZIP `.vsapp` estándar; carga ese contenedor mediante `FApplication` / `LoadApplication` de `Session`. La compilación y carga de contenedores requiere soporte de Application. La comprobación y vista previa de código fuente siguen disponibles sin ese servicio de contenedor.

`CompileGuiSource`/`CompileGuiFile` usan el compilador completo sin ejecutar inicializadores de usuario ni crear ventanas/dispositivos. Para la carga directa de imágenes nativas, llama a `RegisterGuiArtifactBindings` antes de `Session::LoadPackage`. El manifiesto de recursos conserva la búsqueda relativa al llamador tras eliminar código fuente/depuración; los scripts y estilos horneados no necesitan archivos fuente, mientras que los activos externos siguen requiriendo sus proveedores.

La API nativa anterior `FMarkupProgram` sigue siendo compatible con perfiles nativos y `IMarkupScriptContext` opcional. Utiliza la ruta del compilador para tipos de componentes VS exportados, constructores generados y esquemas personalizados de propiedades/eventos.

## Backends y entrada

`Application` acepta fábricas independientes de Platform, Graphics y Gui. Un host con ventanas existentes usa `Context` directamente. Una fuente de eventos tiene un único bombeo. `MakeRegisteredServiceFactories` puede crear estas fábricas a partir de proveedores nativos coincidentes de Core; el proveedor de GUI devuelve `IBackendService`.

El proveedor RmlUi retiene su arrendamiento de servicio propiedad de Core mientras exista un backend o una limpieza diferida. El host que carga es propietario de Core. Los recursos del backend nunca cierran el dispositivo ni el destino prestados.

`Visibility` y `HitTest` son independientes. `Hidden` conserva la disposición y oculta su subárbol; `Collapsed` tiene disposición vacía. La entrada usa la misma geometría confirmada y orden que el renderizado. El enrutamiento toma una instantánea de la ruta de ancestros/escuchadores; los escuchadores desconectados o eliminados se omiten. Los métodos de control de eventos solo son válidos durante el despacho; los eventos retenidos conservan instantáneas de entrada.

Las coordenadas nativas usan unidades GUI. `SetWindowMetrics` convierte la entrada de ventana por densidad/`DisplayScale`; el dibujo usa `DisplayScale`. Actualiza las métricas tras cambios de tamaño en píxeles o de escala de pantalla. No asumas que la densidad equivale a la escala de la interfaz de usuario.

La validación en Windows/Linux no certifica la ejecución en macOS, Android, iOS ni navegadores. Esos destinos necesitan sus propias comprobaciones de entorno de ejecución, renderizado, fuentes/entrada y despliegue.

## Tareas de CLI y host

Utiliza el Runtime coincidente en un proyecto con `vs-gui` habilitado. Los comandos GUI disponibles son `gui-check INPUT`, `gui-compile INPUT --output app.vsapp` y `gui-preview INPUT [--frames N] [--inspect] [-- SCRIPT_ARGS]`. `check`/`compile` no ejecutan inicializadores ni crean servicios de interfaz de usuario. Un límite de fotogramas solo está disponible para el bucle de vista previa ML generado; las entradas VS controlan su propio ciclo de vida.

`--platform-backend`, `--graphics-backend` y `--gui-backend` preceden al comando/script y también se aplican a aplicaciones de scripts ordinarias. Las opciones explícitas de scripts anulan las elecciones de invocación o entorno. Una opción vacía hereda; `auto` pide a la fábrica seleccionar un proveedor disponible; `none` deshabilita un servicio. Deshabilitar plataforma, GUI o gráficos mientras el renderizado está habilitado es un error. Los hosts nativos sin selección predeterminada para un servicio conservan `sdl3`/`sdl3`/`rmlui` como reservas convencionales. `--backend` conserva su significado de VM/JIT.

Coloca las opciones de backend de GUI antes de las opciones que cargan el entorno de paquetes; la CLI rechaza una selección posterior de backend una vez preparado ese entorno.

Los hosts de incrustación usan `CreateCommandLineService`, reteniendo el `Owner` de registro hasta que desaparezcan los descriptores prestados. `SetEngineOptions`/`SetRuntimeServices` proporcionan entradas de invocación; `RegisterBindings`/`ConfigureEngine` preparan la ejecución ordinaria, y `UseArtifact` instala el manifiesto de recursos horneado. Evita almacenar un entorno propietario de este registro de nuevo en su propio estado.

El módulo opcional `VeroScriptGuiToolsModule` solo reenvía a la CLI del host y a los servicios tipados de tareas GUI; nunca enlaza otro Core. Su consulta estática es `veroscript_gui_tools_query`. Una CLI con comandos GUI integrados ya es propietaria de ese registro.

El esquema distingue los delegados directos de las definiciones enrutadas nativas, fases y acciones predeterminadas. El estilo no otorga soporte de animación: las seis asignaciones de presentación nativas llevan identidades de interpolación, mientras que las propiedades personalizadas no tienen interpolación implícita ni asignación de presentación.

Las elecciones de backend también deben preceder a las opciones que cargan el entorno de paquetes. El host las pasa a la selección de proveedores de paquetes antes de publicar el entorno. `check`/`preview` aceptan entradas `.vsapp` de GUI horneadas además de código fuente. Un adaptador que encuentra `HasHostRegistration` reutiliza el registro de comandos del host.

Ejemplo de código fuente compartido: [main.vs](../../../../Examples/Framework/main.vs), [page.vswml](../../../../Examples/Framework/page.vswml), [page.vswcss](../../../../Examples/Framework/page.vswcss).

## Texto, fuentes, imágenes y dibujo

El texto y las fuentes utilizan FreeType 2.13.3 y HarfBuzz 10.4.0. La fuente latina regular Lato incrustada sin modificar está disponible como `Vero Sans`; escrituras adicionales requieren fuentes proporcionadas por la aplicación y caras de reserva. `Context.LoadFont(source, family)` carga una cara antes de actualizar el árbol; la sobrecarga de seis argumentos añade grosor, cursiva, reserva e índice de cara de colección. Los bytes de fuente permanecen retenidos hasta que se cierre el último contexto de RmlUi.

`Text` es UTF-8 literal, nunca interpretado como RML. Utiliza `Text="..."` o un enlace de atributo de cadena; el texto de cuerpo ML sin procesar y el marcado mixto en línea siguen sin admitirse. Familia/tamaño/grosor/estilo de fuente, color/alineación de texto, espacios en blanco, elipsis, altura de línea, espaciado entre letras, dirección e idioma se heredan del padre a menos que se configuren localmente. `Direction` establece la dirección base del párrafo: `auto`/`ltr`/`rtl`. `auto` resuelve el primer carácter fuerte de cada párrafo, con LTR como reserva; `Language` solo selecciona modelado sensible al idioma. El backend RmlUi resuelve segmentos bidireccionales Unicode antes del modelado y reordena cada línea mostrada. El texto almacenado permanece en su orden UTF-8 lógico original; la alineación izquierda/derecha conserva su significado físico.

<a id="image-resources"></a>

`Image` carga una imagen de contenido. `BackgroundImage` acepta `url(...)` y degradados lineales/radiales/cónicos, incluidos degradados repetidos. Las imágenes relativas se resuelven desde su origen VS/ML/CSS, incluidos getters de atributos diferidos. Los hosts nativos configuran `FResourceReader` y opcionalmente `FImageDecoder`; los píxeles decodificados usan sRGB RGBA8 con alfa directo. Los formatos admitidos dependen del [servicio Image](../../../../../../VeroScriptImage/Resources/Docs/User/es-ES/index.md) seleccionado; consulta [Stb](../../../../../../Backend/VeroScriptStb/Resources/Docs/User/es-ES/index.md) para `image/stb`. SVG y las imágenes animadas necesitan un decodificador/reproductor adecuado del host.

El contenido integrado de imagen y texto precede a los widgets hijos en la disposición predeterminada, en orden imagen/texto/hijos; cambiar propiedades o reconstruir el árbol conserva este orden.

Los getters de `Image`, `BackgroundImage` y `MaskImage` devuelven identidades/URL resueltas tanto para valores literales como enlazados, de modo que reenviarlos a otro módulo conserva el origen del recurso.

<a id="compositor-properties"></a>

`CornerRadius`, `ClipContent`, `Transform`, `Filter`, `BackdropFilter`, `MaskImage` y `BoxShadow` utilizan la misma ruta de propiedad/enlace/estilo. El backend seleccionado determina las operaciones de composición admitidas y los límites de recursos; consulta [composición y recursos de RmlUi](../../../../../../Backend/VeroScriptRmlUi/Resources/Docs/User/es-ES/index.md#composition-resources) para el proveedor RmlUi.

Sobrescribe `OnPaint(PaintContext canvas)` para dibujo local al contenido después del fondo del elemento y antes de sus hijos. `FillRect`, `DrawLine`, `DrawImage`, `PushClip`/`PopClip` y `GetWidth`/`GetHeight` están disponibles en VS; `FPaintContext` nativo acepta además mallas indexadas y transformaciones. Los recortes usan coordenadas fijas de contenido; las transformaciones del lienzo afectan a la geometría posterior. El lienzo expira al volver de la devolución de llamada y no puede retenerse ni usarse para mutar propiedades/árbol de GUI. Se requieren recortes equilibrados. Las mallas de GPU grabadas se reutilizan cuando los comandos permanecen sin cambios.

Para activos portables, usa `FGuiAssetOptions` con `BakeGuiApplication`, o repite `gui-compile main.vs --output app.vsapp --asset image.png --asset font.ttf`. Las rutas listadas se resuelven desde el directorio de trabajo del comando; las referencias dentro de VS/ML/CSS permanecen relativas al módulo. Los activos dinámicos no listados siguen necesitando su proveedor del host. La instalación del SDK incluye los avisos de FreeType, HarfBuzz, SheenBidi/Unicode, stb y Lato.

```cpp
@GuiWidget
export class CanvasView : public VS::Gui::Widget
{
protected:
	void OnPaint(VS::Gui::PaintContext canvas) override
	{
		canvas.FillRect(8, 8, 80, 24, VS::Gui::Color(0, 0.4, 1, 1));
		canvas.DrawLine(8, 40, 88, 40, 2, VS::Gui::Color(1, 1, 1, 1));
	}
};
// String attribute getters may call std::i18n using the frame's localization snapshot.
VS::Gui::Widget title = VS::Gui::Widget::Create().Text("Hello, VeroScript!").FontSize(24);
```

```xml
<Widget>
    <style>
        .title { font-size: 24px; color: #ffffff; }
        .surface { border-radius: 12px; clip-content: true;
                   background-image: linear-gradient(90deg, #173b70, #438bd0); }
    </style>
    <Widget class="title" Text="Hello, VeroScript!" />
    <Widget class="surface" Width="240px" Height="80px" />
    <Widget Image="assets/logo.png" />
</Widget>
```

<a id="native-resource-services"></a>

VeroScriptImage y VeroScriptFont definen interfaces comunes de recursos. VeroScriptStb proporciona `image/stb`; VeroScriptFontBackend proporciona `font/font-backend` y el servicio independiente `text-layout/font-backend`. Los hosts nativos de GUI inyectan imágenes y fuentes mediante `FBackendOptions.Images` / `Fonts` / `TextLayouts`. Utiliza un conjunto de host y SDK que admitan los contratos Font y `text-layout` seleccionados; instala los paquetes de servicio/backend requeridos junto con sus avisos.

`ApplicationOptions.FontBackend` y `TextLayoutBackend` seleccionan los servicios de forma independiente. Los valores vacíos heredan las elecciones del host/CLI (`--font-backend`, `--text-layout-backend`); `auto` delega la selección del proveedor y `none` deshabilita ese servicio opcional. Los hosts nativos sin selección predeterminada para un servicio usan `font-backend` como reserva convencional. Los hosts nativos proporcionan `FApplicationFactories.Font`/`TextLayout` o instancias `Fonts`/`TextLayouts`. Selecciona proveedores compatibles con la compilación de Gui instalada. Los contratos de servicio Font y `text-layout` en este código fuente son `0.1.2` y `0.1.0`, respectivamente. Mantén activos los servicios de fuente/disposición mientras existan sus contextos y cierra todos los contextos antes de reemplazar la configuración compartida. Pasa el servicio de disposición seleccionado como primer argumento a `FTextLayout::Create`.

## Controles básicos

`ProgressBar`, `Slider` y `ScrollBar` acotan `GetActualValue` a los últimos límites configurados antes de calcular `GetNormalizedValue`. Esto también cubre cambios de rango que aún no se han sincronizado; los rangos no válidos siguen haciendo fallar la sincronización.

La biblioteca integrada `VS::Gui` incluye `Text`, `Image`, `Border`, `Spacer`, `Separator`, `Stack`, `Overlay`, `Button`, `CheckBox`, `ToggleSwitch`, `ProgressBar`, `Slider`, `ScrollBar`, `ScrollView`, `TextBox` y `TextArea`. Cada uno sigue siendo un `Widget` con hijos externos. `Stack` utiliza `Layout=Vertical/Horizontal`; `Overlay` superpone sus hijos. `Border` añade `BorderWidth` y `BorderColor`. `TextBox`/`TextArea` usan `Value` para texto editable; el `Text` heredado sigue siendo contenido de visualización opcional.

Utiliza los mismos constructores generados, atributos, eventos y ML/CSS que para widgets personalizados. `Button` expone `Clicked` y `Click`; `CheckBox`/`ToggleSwitch` exponen `Checked`, `CheckedChanged` y `Toggle`. Los controles numéricos exponen `Value`, `Minimum`, `Maximum`, `Step`, `PageSize` y `Vertical`. `Step=0` es continuo. Los rangos no válidos o no finitos hacen fallar la sincronización. Los valores no enlazados se normalizan dentro del rango; las fuentes enlazadas permanecen intactas y `GetActualValue` devuelve el valor normalizado renderizado. `ProgressBar` es de solo lectura. `Slider`/`ScrollBar` informan `ValueChanged` solo para entrada del usuario.

La entrada del usuario actualiza una propiedad no enlazada y emite su evento tipado. Una propiedad enlazada mantiene su getter y emite el candidato mediante el mismo evento; el código de aplicación actualiza su modelo si acepta ese candidato. Los setters programáticos y las actualizaciones ordinarias de enlaces no emiten eventos de cambio de usuario. Las propiedades de atributo declaradas con `@GuiProperty` exponen `IsXBound()`. Los eventos heredados de `ToggleSwitch` y `TextArea` conservan sus firmas de emisor `CheckBox`/`TextBox`. Las devoluciones de llamada deben retener otros widgets débilmente cuando sea necesario para evitar ciclos de propiedad.

La activación por ratón/táctil requiere una liberación coincidente dentro del control. Los gestos capturados se cancelan al restablecer, eliminar, ocultar o deshabilitar. Los botones admiten Espacio/Intro; Tab/Mayús+Tab siguen el orden elegible del árbol. Los rangos admiten flechas, Inicio/Fin y RePág/AvPág. `PreventDefault` enrutado suprime la acción predeterminada correspondiente del control. Los estilos admiten `:checked` y `:read-only` además de `hover`/`active`/`focus`/`disabled`.

`ScrollView` admite rueda, desplazamiento táctil y desplazamiento por teclado. `ScrollX`/`ScrollY` son desplazamientos lógicos solicitados; `GetActualScrollX/Y` y `GetScrollWidth/Height` leen la última geometría completada. `ScrollTo` reemplaza explícitamente los enlaces locales. El recorte, las pruebas de impacto y el renderizado usan la misma geometría desplazada. `ScrollBar` puede conectarse mediante `ValueChanged`; no se impone la composición automática de barras de desplazamiento.

La edición de texto usa el editor de texto real del backend, con selección, navegación/edición por clústeres de grafemas extendidos UAX #29 de Unicode 17.0.0 (alineado con SheenBidi 3.0.0), desplazamientos lógicos `Select(start,end)` por puntos de código UTF-8, portapapeles, deshacer/rehacer acotado (128 instantáneas, 8 MiB por historial), edición de una o varias líneas, modo solo lectura, marcador de posición y preedición/confirmación de IME. `TextChanged` informa el texto confirmado; `Submitted` se envía al pulsar Intro en `TextBox`. `Select(start,end)` usa un final exclusivo y desplazamientos lógicos por puntos de código, incluso cuando una selección abarca varios intervalos visuales. La navegación con flechas, las pruebas de impacto de puntero y la colocación del cursor IME usan las mismas líneas visuales dispuestas; Retroceso/Suprimir conservan el orden lógico de borrado. Deshacer, los cambios de foco y la reconstrucción preservan el extremo activo de la selección y la afinidad visual del cursor. Cada valor de texto está limitado a 1 MiB UTF-8. `Application` proporciona sus servicios de ventana/portapapeles; los hosts con `Context` incrustado instalan `FTextInputServices`. Los fallos del portapapeles se informan y la edición se revierte. El IME físico, la accesibilidad y las plataformas de destino adicionales requieren validación o implementación independiente.

Otros backends deben declarar capacidades de desplazamiento/edición de texto e implementar los contratos correspondientes antes de aceptar esos controles.

Ejemplos ejecutables: [ML/CSS](../../../../Examples/Controls/main.vs), [página](../../../../Examples/Controls/page.vswml), [estilos](../../../../Examples/Controls/page.vswcss), [construcción en código](../../../../Examples/Controls/code.vs).

`Checked`, `Value`, los límites/paso de rango, `ReadOnly` y los desplazamientos de scroll son propiedades de datos/configuración establecidas en código o ML. Los estilos configuran apariencia y orientación; los selectores de estado solo leen el estado del control. `TextBox` elimina saltos de línea y tabulaciones de valores de una línea no enlazados; `GetActualValue` lee texto normalizado sin reemplazar una fuente enlazada.

Los extremos de rango siguen siendo alcanzables cuando `Step` no divide exactamente el intervalo. Los arrastres táctiles de `Slider`/`ScrollBar` tienen prioridad sobre el desplazamiento de ancestros. `Select` usa índices confirmados de puntos de código UTF-8; una selección sin foco se conserva hasta recibir foco, y una selección válida cancela la preedición. Reemplazar texto o cambiar el tipo de editor limpia deshacer/rehacer incluso durante una reconstrucción del árbol. La biblioteca completa de controles añade coste de compilación de código fuente; usa el horneado con `gui-compile` para evitar la compilación de código fuente al iniciar la aplicación.

`ScrollWidth`/`Height` describen extensiones de contenido sin relleno, por lo que restar el viewport de contenido da el rango de desplazamiento real del backend. Para UI de scripts incrustada, entra en la sesión una vez por fotograma y llama a `Context.Update` o `Application.Tick`/`Run` desde esa entrada de script. `FScriptServices.Invoke` es una reserva para devoluciones de llamada individuales impulsadas por el host e incurre en coste adicional de entrada a la sesión. La ruta `Context` solo nativa es independiente de este puente de scripts.

```cpp
// Assign gui during application initialization.
VS::Gui::Context gui = nullptr;
void UpdateGui(double elapsedSeconds)
{
	gui.Update(elapsedSeconds);
}
```

```cpp
auto result = session.CallFunction("UpdateGui", {elapsedSeconds});
```

Para entradas independientes de `VeroScriptSession::CallFunction`, habilita el estado persistente de sesión con `session.SetHotReloadEnabled(true)` antes de la inicialización. De lo contrario, el C++ Runtime proporciona a cada entrada variables globales de módulo nuevas. Ejecutar `Application.Run`/`Tick` desde una entrada de script ya comparte el estado de esa entrada.

Cuando un desplazamiento de scroll solicitado supera el rango actual de contenido, la entrada de rueda, teclado y táctil comienza desde el desplazamiento acotado; varios eventos antes de la siguiente disposición siguen acumulándose. Retirar el dispositivo de ratón o táctil que posee un arrastre de selección de texto finaliza ese arrastre sin cancelar la pulsación activa de otro dispositivo. La entrada de rueda pasa a un ancestro desplazable cuando el contenedor interno no puede moverse; un delta cero no emite cambio. La limpieza por retirada de dispositivo sigue liberando la captura si el servicio de entrada de texto del host devuelve un error o lanza una excepción, e informa de ese fallo.

## Disposición, selección, entrada numérica y controles flotantes

`Grid` dispone los hijos en columnas de igual ancho (`Columns`, `int64`, 1–4096), en orden de declaración. `Gap` separa filas y columnas. El ancho de los hijos lo determina la cuadrícula; la altura de la fila sigue al hijo más alto. Los hijos colapsados no ocupan celdas. `Wrap` usa flujo horizontal por defecto y salta al ancho del contenido; usa `Layout=Vertical` con una altura restringida para flujo vertical. Estos contenedores reutilizan relleno, propiedad de hijos y estilos de `Widget`. Además de columnas de igual ancho (`Columns`), `Grid` admite pistas y expansiones responsivas de 0.6.1 (`FGridTrack`, `FGridBreakpoint`, `column-tracks`/`row-tracks`, `breakpoints`, `ColumnSpan`/`RowSpan`).

`Splitter` acepta hasta dos hijos ordinarios. `Value` es la fracción del primer panel respecto a la extensión disponible tras restar `DividerSize` (valor predeterminado 6). `Minimum`/`Maximum` restringen esta fracción dentro de [0,1]; `Step` toma por defecto 0.01. `Vertical=false` divide izquierda/derecha, `true` divide arriba/abajo. El eje de división anula el tamaño de los paneles y el eje transversal rellena el viewport de contenido. El arrastre del divisor por puntero/táctil y los controles de teclado de rango emiten `ValueChanged(Splitter,double)`. `ReadOnly` impide cambios del usuario. Los hijos flotantes adicionales no cuentan como paneles.

`RadioGroup.SelectedKey` es propietario de la selección. Cada `RadioButton` descendiente requiere una `Key` no vacía, única dentro de su `RadioGroup` más cercano; los grupos anidados son independientes. Una `SelectedKey` vacía o sin coincidencia no selecciona nada. `RadioButton` expone `IsChecked()`, `Select()`, `Focus()` y `Selected(RadioButton)`; el grupo emite `SelectionChanged(RadioGroup,string)`. Espacio/Intro y la activación por puntero seleccionan una opción; las teclas de flecha mueven el foco y la selección entre opciones elegibles, dando la vuelta en los extremos. La configuración programática no emite eventos de usuario. Una `SelectedKey` enlazada permanece enlazada y recibe eventos candidatos.

`NumberBox` expone `double Value`/`Minimum`/`Maximum`/`Step` (valores predeterminados 0/0/100/1), `ReadOnly`, `Placeholder`, `Focus()`, `Select()`, `GetActualValue()`, `ValueChanged(NumberBox,double)` y `Submitted(NumberBox,double)`. La edición conserva borradores incompletos. Intro o cambiar el foco confirma un número decimal/exponencial finito, lo acota y aplica `Step`; un borrador no válido restaura el último valor aceptado. Arriba/Abajo cambia el valor en `Step` (o 1 si `Step=0`); Escape descarta el borrador. El análisis y la visualización canónica utilizan un punto decimal independiente de la configuración regional. Formatea por separado etiquetas localizadas mediante los servicios de formato de Core existentes. `PasswordBox` hereda de `TextBox`, conservando `Value`, selección, IME y tipos de emisor `TextChanged`/`Submitted`, mientras el backend enmascara los caracteres mostrados. `GetValue`/`GetActualValue` siguen devolviendo el texto real.

`Popup` es un hijo flotante no modal anclado debajo de su padre lógico. Conserva la propiedad lógica, los enlaces y el enrutamiento de eventos, pero su elemento de backend se traslada a la capa del documento, por encima del contenido ordinario y fuera del recorte de los ancestros. `OffsetX`/`OffsetY` ajustan la posición; el espacio disponible del viewport la acota y puede situarla por encima del ancla. `Width`/`Height`, relleno, borde, fondo e hijos usan estilos normales. `Open` es `false` por defecto. Escape cierra el popup elegible superior; `DismissOnOutside` es `true` por defecto y consume la pulsación de puntero que lo descarta. `OpenChanged(Popup,bool)` informa del cierre por el usuario; un `Open` enlazado mantiene su fuente. El foco es explícito; al cerrar se restaura el widget elegible previamente enfocado cuando el foco estaba dentro de ese popup. Escape cancela primero una composición IME activa. La entrada modal y el confinamiento de foco se habilitan con `Modal=true`; `Dialog` proporciona ese valor predeterminado.

`ToolTip` reutiliza el posicionamiento de `Popup`, permanece no interactivo y sigue el hover sobre su padre tras `Delay` (valor predeterminado 0.5 segundos). `AutoOpen` es `true` por defecto; establécelo en `false` para controlar explícitamente el `Open` heredado. Salir del padre o restablecer el estado del ratón oculta una sugerencia automática. Los descendientes de `ToolTip` también quedan excluidos de entrada y foco. `IsActuallyOpen()` lee el estado más reciente del framework. La visibilidad, las pruebas de impacto y el estado flotante se combinan de forma coherente.

Los mismos esquemas `@GuiWidget`/`@GuiProperty`/`@GuiEvent` generan constructores y soporte ML/CSS. `Columns`, `DividerSize`, `Vertical`, `OffsetX`/`OffsetY` y `Delay` son propiedades de estilo; valores, claves, `Open` y política de enlace se configuran en código/ML. Los backends que implementan estos controles declaran `bExtendedControls=true`.

Ejemplos: [entrada](../../../../Examples/AdditionalControls/main.vs), [ML](../../../../Examples/AdditionalControls/page.vswml), [CSS](../../../../Examples/AdditionalControls/page.vswcss).

El contenido literal `Image`/`Text` participa como celdas antes de los hijos redactados. `Splitter` tiene una altura predeterminada de 120 unidades.

El divisor se acota a la extensión de división disponible cuando el contenedor es más pequeño que `DividerSize`. Las devoluciones de llamada de `RadioGroup` observan la selección actualizada completa; una devolución de llamada puede seleccionar otra opción sin un evento `Selected` obsoleto de la solicitud original. `NumberBox` también confirma su borrador cuando se pierde el foco de la ventana o el estado de entrada. Una confirmación fallida conserva su error original incluso si la limpieza de entrada del host también falla; la limpieza se reintenta en un `Update` posterior cuando el host se recupera. La entrada numérica acepta como máximo un signo inicial.

Al reemplazar `FTextInputServices`, el fallo al detener el servicio antiguo conserva ese servicio y el foco lógico para reintentarlo. Los cambios de foco revalidan el contexto y el destino tras las devoluciones de llamada de confirmación numérica, ya que esas devoluciones pueden cerrar el contexto o eliminar el destino.

## Visibilidad del foco y errores en devoluciones de llamada

Tras la disposición, Tab/Mayús+Tab y `Focus()` usan la última geometría completada para revelar el destino en `ScrollView` ancestros con el menor movimiento necesario, de dentro hacia fuera. Los controles sobredimensionados no oscilan entre bordes. El contenido flotante no desplaza a sus ancestros lógicos. `Scrolled` se emite solo cuando un desplazamiento debe cambiar; las propiedades de scroll enlazadas mantienen su getter y la aplicación acepta desplazamientos candidatos mediante el evento. La geometría refleja el cambio en el siguiente `Update`. El foco por puntero no desplaza el contenedor, manteniendo estacionario el control pulsado bajo el puntero.

Las llamadas directas a `Activate`/`Focus` y el despacho de entrada comparten el manejo de excepciones de devoluciones de llamada. Las excepciones estándar y otras excepciones se convierten en errores `gui.callback_exception` en lugar de escapar de una interfaz que devuelve error. Los valores ya confirmados y los efectos secundarios de la aplicación no se revierten; gestiona el error antes de reintentar.

El framework retiene las últimas coordenadas de ventana de cada ratón y vuelve a realizar pruebas de impacto tras la disposición. Los estilos hover y los `ToolTip` automáticos se actualizan en un `Update` posterior sin sintetizar eventos de entrada de puntero. La cancelación, retirada de dispositivo, restablecimiento de entrada, pérdida de foco y cierre descartan las posiciones correspondientes, evitando hover obsoleto cuando los controles se mueven bajo un ratón estacionario.

## Cursores de ratón y captura

`Cursor` es una propiedad `VS::Gui::Cursor` heredada y habilitada para estilo. Los constructores de código y `SetCursor` aceptan un valor o `std::attribute<VS::Gui::Cursor>`; ML acepta `Cursor="pointer"` y CSS acepta `cursor: pointer`. `ClearCursor()` expone la fuente heredada o de estilo. Un `Auto` explícito vuelve a seleccionar el comportamiento del control.

`Auto` usa una mano para botones, casillas, interruptores, botones de opción, deslizadores y barras de desplazamiento; un cursor de texto para entradas de texto/número/contraseña; y el cursor de redimensionamiento apropiado solo sobre un divisor de `Splitter`. El contenido ordinario usa la flecha. Los controles deshabilitados usan la flecha salvo que se estilizen explícitamente, por ejemplo `:disabled { cursor: not-allowed; }`. El contenido hijo usa su ancestro interactivo; el contenido trasladado a portal no adquiere el cursor automático de su ancla.

Valores: `Auto`, `Default`, `Text`, `Wait`, `Crosshair`, `Progress`, `ResizeNWSE`, `ResizeNESW`, `ResizeEW`, `ResizeNS`, `Move`, `NotAllowed`, `Pointer`, `None`. Las marcas CSS son `auto`, `default`, `text`, `wait`, `crosshair`, `progress`, `nwse-resize`, `nesw-resize`, `ew-resize`, `ns-resize`, `move`, `not-allowed`, `pointer`, `none`. `None` oculta el cursor. El gráfico de Showcase demuestra una anulación con `crosshair`.

`Application` conecta el cursor y la captura de ratón mediante las capacidades anunciadas de Platform. Los hosts incrustados pueden proporcionar `FContext::SetPointerServices(FPointerServices, Error)`; las devoluciones de llamada se ejecutan en el hilo propietario y no deben mutar el estado de GUI. Sin estos servicios opcionales, la disposición y el enrutamiento interno de puntero siguen funcionando. Los cambios de cursor se almacenan en caché y comienzan solo tras entrada de ratón; la entrada táctil nunca solicita captura de ratón.

El arrastre con ratón retiene su cursor y la captura de ventana fuera del área cliente. La liberación, cancelación, retirada de dispositivo, restablecimiento de foco/ciclo de vida y cierre liberan el estado correspondiente. Las actualizaciones de disposición/estilo también refrescan un cursor estacionario. `MouseEntered`/`MouseLeft` de Platform son notificaciones a nivel de ventana, expuestas como eventos raíz `mouse-entered`/`mouse-left`; salir limpia el estado de hover y `ToolTip` sin cancelar un arrastre ni el foco de teclado. Los hosts externos reenvían estas notificaciones además de los eventos ordinarios de puntero.

Los errores y excepciones de servicio se devuelven mediante la API normal de errores. Una adquisición fallida de captura revierte la captura lógica. Las actualizaciones fallidas de cursor se reintentan en `Update`; el reemplazo de servicio y `Close` conservan la limpieza sin terminar para reintento. Desadjuntar restaura un cursor visible predeterminado y libera la captura propiedad de este contexto.

La sincronización de captura se ejecuta antes de la evaluación de cursor, de modo que un error de cursor no puede impedir la liberación de la captura nativa de ratón. Un host que solo proporcione `SetMouseCapture` no evalúa `Cursor` para ese servicio. Las operaciones públicas de puntero mantienen vivo el contexto durante las devoluciones de llamada del host, incluso cuando el host suelta su última referencia.

Si la ventana nativa ya se ha cerrado, `Application` trata la desactivación de entrada, liberación de captura y restauración del cursor visible predeterminado como limpieza completada. Las solicitudes para activar entrada o aplicar otro cursor siguen fallando.

`Application.Run` trata `WaitMilliseconds` como el intervalo máximo de fotograma en inactividad (16 ms por defecto), restando el tiempo anterior de actualización y renderizado antes de esperar; los eventos pendientes siguen despertándolo antes. `Tick` no añade espera y lo planifica el host. Las propiedades nativas sin configurar omiten el sondeo de scripts; los atributos configurados mantienen su semántica normal de sincronización. Los valores directos y `Clear` desacoplan el enlace correspondiente.

`Run(beforeUpdate)` y `Tick(beforeUpdate)` invocan la devolución de llamada antes de la sincronización de GUI, normalmente tras la entrega de entrada. Cuando la raíz aún no tiene disposición, una actualización de arranque antes de la entrega de entrada también la invoca; por tanto, la devolución de llamada puede ejecutarse dos veces durante el primer paso. Usa la sobrecarga de `Run` para actualizaciones de animación/modelo con el presupuesto existente de espera de eventos; `Tick` sigue siendo un paso único sin temporización. Las excepciones se propagan normalmente y la actualización de la vista raíz sigue ejecutándose durante la limpieza.

Los getters enlazados, incluidos los lectores opcionales que no devuelven valor, se evalúan en cada ronda de sincronización requerida. Los setters directos y `Clear` reemplazan o eliminan el enlace local. Las notificaciones de cambio se confirman solo tras un gancho exitoso; los ganchos fallidos pueden reintentarse en una actualización posterior. Los valores de propiedades personalizadas conservan el comportamiento normal de copia del lenguaje.

GUI hereda la configuración de ejecución del host. Utiliza `--backend=vm` o `--jit-backend="/path/to/Jit" --backend=jit`, colocando estas opciones antes de `gui-preview`. Los hosts C++ establecen `FEngineConfig.ExecutionBackend` y `JitBackendFactory` (de `LoadJitBackend`). La ejecución mixta sin fábrica JIT, depuración, inicialización retenida y limpieza acotada usan la VM. Las funciones ordinarias en una sesión persistente pueden usar el backend JIT seleccionado. Comprueba el valor de retorno de `VeroScriptSession::ApplyConfig` y propaga su motivo de rechazo antes de cargar código fuente.

Los paquetes de lanzamiento son `vs-gui` y `vs-rmlui`. Selecciona un conjunto coincidente de paquetes para tu destino usando sus manifiestos de lanzamiento. Gui fija Platform/Graphics/Image/Font; RmlUi fija Gui. Los backends siguen siendo seleccionables. Los consumidores nativos usan `find_package(VeroScriptGui)`; los consumidores de scripts añaden `COMPONENTS Bindings` y los prefijos coincidentes de Core/C++ Runtime. La entrada de compatibilidad `VeroScriptGuiFramework` sigue disponible.

## Contratos de scripts y host

Los tipos de valor cerrados de propiedades y eventos conservan los argumentos de plantilla de tipo y escalares de Core, incluidos `bool`, enteros de ancho fijo y enumeraciones. El código fuente generado conserva el tipo entero exacto y su rango, decodifica tipos anidados en contenedores integrados, referencias y firmas de función, y conserva el orden de dimensiones de arreglos nativos. `GuiWidget` requiere una clase cerrada y no estática en ámbito de espacio de nombres; se rechazan las declaraciones de widgets locales y anidadas. `GuiMethod` y los ganchos de cambio de propiedades también deben ser métodos de instancia sin plantillas; no se aceptan parámetros de plantilla de tipo ni de valor.

`CompileGuiSource`/`File` conservan `FCompileOptions.ConstantEvaluationLimits` y usan la evaluación `constexpr` de Core. Los atributos dinámicos siguen muestreándose en las rondas normales de sincronización de GUI.

`Context.Post` mantiene vivas las devoluciones de llamada publicadas y sus capturas hasta su ejecución o descarte. Los objetos capturados pueden permanecer vivos hasta que se ejecute la limpieza diferida. `Context.SetFocus` entrega notificaciones de controles de forma síncrona.

`TextArea` conserva CR, LF, CRLF, NEL (U+0085), separador de línea (U+2028) y separador de párrafo (U+2029) lógicos; cada terminador crea un salto duro mostrado, y CRLF se consume conjuntamente con Retroceso/Suprimir. Las selecciones por puntos de código y el texto del portapapeles siguen contando y conservando la secuencia original. Los controles de una sola línea eliminan estos separadores. Las tabulaciones conservan su comportamiento de filtrado existente; los espacios en blanco del marcador de posición se normalizan para su visualización sin cambiar el valor.

La afinidad del cursor distingue posiciones visuales iniciales/finales en límites direccionales. La navegación horizontal avanza por clústeres de grafemas extendidos UAX #29 de Unicode 17.0.0, cruza líneas suaves en la dirección base del párrafo y entra por el borde visual correspondiente, incluso en líneas que contienen solo un segmento de dirección opuesta. Esta política no promete un comportamiento idéntico al de cada editor del sistema. Los cursores internos exactos de ligaduras siguen siendo una capacidad independiente.

Las devoluciones de llamada de servicios de entrada de texto del host pueden consultar el estado de GUI. Las mutaciones de `Context` y widgets montados, el reemplazo de servicios y `Close` se rechazan hasta que la devolución de llamada regrese.

Recompila `GuiScript` y los proveedores nativos con los SDK coincidentes de Core y C++ Runtime tras cambios en la ABI pública de Core o en el diseño de bytecode. Las cadenas coincidentes de versión de producto por sí solas no establecen compatibilidad binaria; el bytecode empaquetado debe regenerarse para el diseño coincidente.

El importador bajo demanda de la CLI inspecciona pequeñas interfaces de macros `.vslib` locales antes de añadir el framework GUI. Las declaraciones ordinarias de biblioteca y las macros que no son de GUI no requieren otra importación del framework; las macros de GUI y las importaciones opacas conservan la ruta conservadora. Esto evita repetir una declaración empaquetada de la biblioteca estándar.

## Enlaces de notificación y lotes

`Observable<T>.Get()/Set()` almacena datos observables. `Set` notifica solo cuando `==` detecta un valor cambiado; llama al método heredado `Notify()` tras modificar el contenido de un objeto mutable. `ChangeSignal.Notify()` también representa entradas mantenidas por otro servicio. Usa `AsBinding()` para un observable, o `Binding<T>(getter, inputs)` para un cálculo con un arreglo explícito de señales. Las señales no son un seguimiento automático de campos arbitrarios de scripts. Las llamadas repetidas a `AsBinding` reutilizan un enlace activo mediante una caché débil, sin retener un ciclo fuente/enlace.

Los getters de notificación deben ser de solo lectura y listar cada entrada cambiante. Los resultados se almacenan en caché por revisiones de entrada, incluidos los resultados opcionales vacíos, y una instancia compartida de `Binding` calcula una sola vez para sus consumidores. `Binding<T>::FromAttribute(attribute, inputs)` integra explícitamente un atributo existente en este contrato de notificación; dependencias desconocidas, tiempo y expiración de propietario débil siguen necesitando señales adecuadas. Los enlaces directos `std::attribute<T>` conservan su comportamiento existente de sondeo y reserva.

Las notificaciones repetidas se agrupan en una cola nativa de fuentes sucias; cada widget afectado se despierta una vez por publicación. `BindingUpdates.Batch(work)` admite anidamiento y difiere el trabajo de GUI a la siguiente actualización segura; los datos en sí cambian inmediatamente. No revierte asignaciones cuando `work` lanza una excepción. `Context.Update`, `Application.Tick` y `Application.Run` no pueden ejecutarse dentro de un lote. La construcción de widgets conserva el orden normal de inicialización y ciclo de vida hijo/padre.

La cola se publica después de que cada servicio de fotograma haya capturado su instantánea. La sincronización de widgets existente lee los atributos afectados; los valores calculados sin cambios no emiten ganchos de cambio ni invalidan propiedades nativas. Las entradas de instantánea de fotograma necesitan señales emitidas tras la captura; los datos de fotograma no observables deben usar atributos dinámicos ordinarios. Las actualizaciones programáticas no emiten eventos de entrada del usuario. `SetX`/`ClearX` desconectan la suscripción anterior, e `IsXBound` conserva su semántica de atributo. La eliminación o liberación final desconecta suscripciones; el desmontaje conserva la configuración. Los getters fallidos conservan el último valor confirmado y usan la ruta existente de reintento del ciclo de vida. `FromAttribute` captura la configuración del atributo suministrado; reemplazar el atributo original más tarde no reemplaza este enlace. `FromAttribute` mantiene el sondeo de reserva para que los atributos predeterminados y estilos nativos puedan cambiar independientemente; su resultado de getter suministrado sigue almacenándose en caché por revisiones de notificación.

Los mismos setters están disponibles en VS, constructores generados y código VS dentro de `.vswml`. Las expresiones `bind:` existentes mantienen su semántica de sondeo; `.vswcss` sigue siendo una capa de estilo. Las notificaciones y el vaciado pertenecen al hilo propietario de GUI.

```cpp
auto amount = VS::Gui::Observable<double>(0.25);
VS::Gui::ProgressBar bar = VS::Gui::ProgressBar::Create().Value(amount.AsBinding());

// Setters need a mutable value capture; read-only getters do not.
VS::Gui::BindingUpdates::Batch([amount]() mutable -> void
{
	amount.Set(0.4);
	amount.Set(0.6);
});
// The next Context.Update/Application.Tick commits 0.6 once.

array<VS::Gui::ChangeSignal> inputs = {amount};
VS::Gui::Binding<string> caption = VS::Gui::Binding<string>([amount]() -> string
{
	return to_string(amount.Get());
}, inputs);
VS::Gui::Text label = VS::Gui::Text::Create().Text(caption);
```

## Colecciones, navegación y diálogos

`ListView` acepta `ListItem`; `TreeView` acepta `TreeItem` anidados. Ambos proporcionan selección única mediante la cadena `SelectedKey`, `GetActualSelectedKey()`, `FindItem(key)`, `Select(key)`, `Activate(key)` y los eventos tipados `SelectionChanged` / `ItemActivated`. La `Key` de un elemento recurre a `Id` y luego a su ordinal; usa claves estables explícitas para datos cambiantes. Los modelos vacíos o sin coincidencia no seleccionan nada. `Select` solicita una selección por clave; `Activate` requiere además un elemento interactivo. La liberación de puntero o Intro/Espacio activan; flechas e Inicio/Fin navegan. En árbol, Izquierda/Derecha colapsan/expanden o entran/salen de una rama. `Expanded` admite atributos, `IsActuallyExpanded()` lee el candidato actual y `ExpandedChanged(TreeItem,bool)` informa de solicitudes. Colapsar conserva las instancias hijas y sus propias propiedades `Visibility`.

`TableView` usa `TableColumn` y `TableRow`. Una columna tiene `Key`, `ColumnWidth` (píxeles positivos) y `Sortable`; una fila tiene una celda widget ordinaria por columna y una clave estable. El código puede usar `SetColumns(array<TableColumn>)`, `SetRows(array<array<string>>)`, `GetCellText` / `SetCellText` y `SortBy(columnKey,ascending)`. La ordenación es estable, por orden ordinal de texto UTF-8, y conserva identidades de fila y selección; no infiere reglas de intercalación numérica ni de configuración regional. `AutoSort` es `true` por defecto para clics en encabezados. Los eventos incluyen `ColumnClicked`, `Sorted`, `SelectionChanged` e `ItemActivated`. Es una tabla de widgets de selección única, con virtualización opcional de fuente de datos y sin edición tipo hoja de cálculo. Las llamadas masivas `SetChildren` / `SetRows` evitan reconstruir el índice tras cada inserción individual.

`ComboBox` acepta hijos `ListItem` y proporciona `SelectedKey`, `Open`, `Placeholder`, `DropDownHeight`, `Select`, `SetItems`, `GetList`, `RequestOpen` y eventos de selección/apertura. Es propietario de su `Text` mostrado, usando el `Text` del elemento seleccionado o `Placeholder`. `TabView` acepta páginas `TabItem` con `Key`/`Title`. Una selección inicial no enlazada elige la primera página habilitada; `Select` la cambia y lanza `SelectionChanged(TabView,string)`. Las páginas permanecen montadas; el contenido inactivo se suprime por separado de la `Visibility` redactada. Los encabezados admiten Izquierda/Derecha/Inicio/Fin.

`Menu` contiene `MenuItem`, cuyos hijos forman submenús. `Command` identifica una acción; `Checkable` / `Checked` admiten acciones marcables. `Invoked` informa del comando en el elemento y en el menú. Los submenús usan portales abajo/derecha, navegación por teclado y Escape; una sola pulsación de puntero externa cierra toda la cadena activa y se consume. `Invoke`, `OpenMenu` y `CloseMenu` reutilizan la misma ruta de interacción. Los menús nativos del sistema operativo y el registro de aceleradores son responsabilidades independientes del host.

`Popup` sigue siendo no modal por defecto. `Placement` acepta `below`, `right` o `center`; `MatchAnchorWidth` es opcional. `DismissOnEscape` puede deshabilitar el cierre con Escape. `GetDismissReason()` lee `escape`, `outside` o una cadena vacía para solicitudes explícitas. `Dialog` tiene por defecto `Modal=true`, posicionamiento centrado y `DismissOnOutside=false`. Usa `Show()` y `Close(result)` en el bucle de aplicación existente; `Closed(Dialog,string)` informa una solicitud/resultado de cierre. Bloquea el foco de puntero/teclado del fondo, confina la navegación con Tab y restaura el foco previo elegible. No inicia un bucle de eventos anidado. Los candidatos de enlace `Open` conservan su fuente y se restauran en la siguiente sincronización.

Todos los controles usan los constructores, atributos, eventos y ML/CSS existentes. Los constructores usan `.OnClicked(handler)`; las instancias usan `.AddClicked(handler)` y los métodos `AddXxx` correspondientes. `SetChildren` en widgets compuestos apunta al contenido redactado; `GetChildren` y las consultas de padre conservan el árbol real, y `GetContentChildren` devuelve el contenedor de contenido redactado. Los cambios estructurales se realizan fuera de getters y ganchos de actualización, o mediante `Context.Post`. Consulta el [ejemplo completo](../../../../Examples/CompositeControls/main.vs), su [ML](../../../../Examples/CompositeControls/page.vswml) y su [CSS](../../../../Examples/CompositeControls/page.vswcss). `Grid` usa por defecto columnas de igual ancho mediante `Columns` y admite pistas y expansiones responsivas de 0.6.1 (`FGridTrack`, `FGridBreakpoint`, `column-tracks`/`row-tracks`, `ColumnSpan`/`RowSpan`); los anchos independientes de tabla usan `TableColumn.ColumnWidth`.

`MenuItem.IsActuallyChecked()` lee el candidato de entrada actual; las solicitudes consecutivas lo alternan hasta que la sincronización restaure un modelo `Checked` enlazado. `Dialog.Closed` usa una instantánea del resultado tomada antes de las devoluciones de llamada `OpenChanged`, incluidas las devoluciones que reabren el diálogo.

Las listas y tablas respaldadas por datos admiten virtualización automática de altura fija: `ListView.SetVirtualItems(labels, rowHeight=28, overscan=2)` y `TableView.SetVirtualRows(rows, rowHeight=28, overscan=2)` crean y reciclan solo las filas del viewport. `SetVirtualItemText(index,text)` y `SetCellText(key,column,text)` actualizan los datos almacenados, incluidas las filas fuera de pantalla. `SetVirtualSource(keys,rowHeight,factory,overscan=2)` admite filas personalizadas con clave: la fábrica recibe `(string key, CollectionItem recycled)` y devuelve la misma fila o un reemplazo no adjunto (`TableView` requiere `TableRow`). Debe restablecer por completo el estado perteneciente a la clave anterior. `RefreshVirtualItems()` vuelve a enlazar las filas visibles; `SetVirtualOrder(keys)` conserva todas las claves para ordenación externa. Las tablas virtuales integradas conservan la ordenación estable de texto; las fuentes personalizadas gestionan `ColumnClicked` y suministran su orden.

`GetItemCount()` cuenta filas lógicas; `GetItems()`, `GetRealizedItemCount()` y `FindItem()` describen filas realizadas. La selección sobrevive al reciclaje; usa `ScrollToItem(key)` para revelar una clave fuera de pantalla. Las filas enfocadas, pulsadas o capturadas permanecen realizadas hasta que finaliza la propiedad de la entrada. La realización se ejecuta en la fase diferida segura de `Context.Update`; los cambios descubiertos por primera vez durante la disposición se realizan en la siguiente actualización. Las filas tienen una altura fija de caja de borde y recortan su contenido; el relleno personalizado de fila debe caber en esa extensión. Las claves no pueden estar vacías y deben ser únicas, `overscan` va de 0..256 y la extensión total de filas está limitada a 16,777,216 píxeles lógicos. El reemplazo/ordenamiento de fuentes no puede ocurrir dentro de su fábrica ni de un getter. Los fallos de fábrica se propagan y pueden reintentarse en una actualización posterior; las filas devueltas transfieren su propiedad a la vista. Los hijos redactados existentes, `SetItems` y `SetRows` mantienen su comportamiento original de ciclo de vida de widgets. También se admiten filas virtuales de altura variable y virtualización de `TreeView` (`SetVirtualTree`).

Una solicitud `ScrollToItem` realizada antes de la primera disposición se corrige cuando se conoce el viewport real; un desplazamiento explícito posterior tiene prioridad.

## Valores predeterminados de backend de Context

Para `VS::Gui::Context("", width, height)` usando el puente estándar de fábrica de aplicación, gana un backend explícito del constructor; de lo contrario se usa la elección de invocación y luego el valor predeterminado de la fábrica de aplicación/entorno. Si ninguno proporciona una elección, GUI recurre a `rmlui`. Una devolución de llamada de consulta de backend del host que devuelva una cadena vacía deja esa capa sin especificar; no deshabilita el servicio. Un `auto` o `none` explícito sigue siendo explícito y no se reemplaza por `rmlui`. La configuración de entorno que almacena un valor de backend vacío se normaliza a `none`, según se describe en las reglas comunes de selección. Una fábrica `Context` personalizada del host es propietaria de su propio manejo de nombres de backend.

<a id="context-callback-reentrancy"></a>

## Restricciones de devoluciones de llamada de Context

Mantén los cambios de configuración de `Context` fuera de las devoluciones de llamada invocadas al reemplazar temas, servicios de fotograma, servicios de puntero o servicios de entrada de texto. Se rechaza la configuración recursiva del mismo `Context`. Utiliza `Post` para programar trabajo posterior en el hilo propietario.

## Interacciones de escritorio, controles, multiventana y extensibilidad (0.6.1)

- **Puntos de entrada públicos, instantáneas de recursos y servicios de plataforma (`GUI-01..06`, `PLAT-01..12`)**:
  - **C++ y host**: `FContext::SwitchResourceSnapshot` y `FContext::SwitchResourceSnapshotAtomic` prevalidan los recursos requeridos y los reemplazos de hojas de estilo antes de confirmar atómicamente (con reversión completa en caso de fallo), habilitando recarga en caliente de `.vswcss` externo sin recompilar scripts (`GUI-27`). `FContext::SetFileDialogServices` enruta diálogos asíncronos Abrir/Guardar/Carpeta por generación del proveedor, ID de ventana, tipo de diálogo y `RequestId`, gestionando limpiamente cancelación, cierre de ventana y proveedores no disponibles. `MakeRegisteredServiceFactories` reenvía `ServiceConfiguration`/`ServiceResources` y respeta la prioridad de `ReadResource`. `FContext::RegisterCommand` hace cumplir el ciclo de vida de las devoluciones de llamada de comandos y garantiza que un `Scope` débil expirado nunca degrade a ámbito global de ventana.
  - **Script (`VS::Gui`)**: `Context::ShowFileDialog(FileDialogOptions, callback)` entrega `FileDialogResult` (`RequestId`, `Kind`, `Status`, `Paths`, `FilterIndex`, `Error`); los widgets reciben `DropFiles` de múltiples archivos (con coordenadas lógicas opcionales, reserva de ventana y ámbito modal). `Context` también expone `RegisterCommand`, `UnregisterCommand`, `ExecuteCommand`, `OpenContextMenu`, `GetContextMenuTarget` y consultas/acciones de plataforma de escritorio (`HasClipboardFormat`, `SetClipboardFiles`/`GetClipboardFiles`, `GetWindowState`, `MaximizeWindow`, `RestoreWindow`, `SetWindowFullscreen`, `GetDisplayScale`, `GetSystemTheme`, `IsReducedMotionEnabled`/`IsHighContrastEnabled`, `OpenLocalFile`, `RevealLocalFile`, `GetSupportedPrintFormats`, `PrintFile`, `ShowNotification`, `DismissNotification`, `StartFileDragOut`, `CaptureInspectorSnapshotJson`).
- **Selección múltiple verificada, foco, animaciones y controles de formulario (`GUI-07..12`)**:
  - `ListView`, `TableView` y `TreeView` exponen selección múltiple virtualizada verificada (`SelectionMode` = `"single"`/`"multiple"`, `SelectedKeys`, `GetActualSelectedKeys()`, `SelectedKeysChanged`) respaldada por `FMultiSelectionModel` con claves lógicas, preservando la compatibilidad con `SelectedKey` de selección única.
  - Los widgets admiten `label-for` (`LabelFor`), `tab-index` local (`TabIndex`), `initial-focus`/`default-action`/`cancel-action` modales, `ResolveDescription` y `ToolTip` por foco de teclado (`OpenOnFocus`). Los controles incluyen `CheckBox` de tres estados (`ThreeState`, `Indeterminate`, `IndeterminateChanged`), `ProgressBar` indeterminado (`Indeterminate`), `ComboBox` con búsqueda (`Searchable`) y `FormField`. Las animaciones admiten `OnComplete` (`AnimationOutcome::Completed` / `Cancelled` / `Replaced`).
- **Tablas, virtualización, cuadrícula responsiva, gestos y entorno de trabajo (`GUI-13..21`)**:
  - `TableView` añade redimensionamiento/reordenación de columnas, edición de celdas en línea (`Editable`, `TableCellEditEvent`), ordenación tipada, filtrado (`SetFilterText`, `SetRowFilter`, `ClearFilter`, `GetFilteredRowCount`), agrupación (`GroupBy`, `TableGroupHeader`) y columnas fijadas (`Pinned`, `PinColumn`, `IsColumnPinned`, `GetPinnedColumns`).
  - La virtualización añade filas de altura variable, virtualización de `TreeView` (`SetVirtualTree`, `VirtualTreeNode`, `VirtualTreeData`) y atributos declarativos de colección ML (`bind:items`, `item-template`, `row-height`, `overscan`).
  - `Grid` añade pistas y expansiones responsivas (`FGridTrack`, `FGridBreakpoint`, `ColumnTracks`, `RowTracks`, `Breakpoints`, `ColumnSpan`/`RowSpan`).
  - Las animaciones de transformación 2D (`FTransform2D`) incluyen pruebas de impacto inversas; `ImagePreview` admite pellizco/rotación táctil (`PinchGesture`); VSWCSS admite `transition` declarativo (`FStyleTransition`). Controles adicionales incluyen `DatePicker`, `TimePicker`, `ColorPicker`, `RichText` (`TextSpan`), `ToolBar`, `StatusBar`, `DockPanel` y `DockWorkspace` (`SerializeLayout`/`RestoreLayout`).
- **Multiventana, DnD, accesibilidad, herramientas, imágenes y extensiones (`GUI-22..29`, `PLAT-03/05`, `IMG-01/02`)**:
  - `Gui::FApplication` multiventana (`CreateWindow`, `CloseWindow`, `GetContext(windowId)`, `GetWindowCount`, `CreateTrayIcon`) y `Application::CreateWindow`/`CloseWindow`/`GetContextByWindowId` en scripts.
  - DnD por puntero/teclado en ventana (`FInWindowDragDropSession`, `MoveItemByKey`) y migración de paneles entre ventanas (`FCrossWindowPanelMigrator`).
  - Instantánea semántica de accesibilidad (`FContext::CaptureAccessibilitySnapshot`, `PerformAccessibilityAction`) y puente COM UI Automation en Win64 (`FWin32UiaBridge`, devolviendo `gui.uia_unavailable` en sistemas que no son Windows).
  - Instantáneas de inspector de solo lectura (`FContext::CaptureInspectorSnapshot`, `gui-preview --inspect`) y grabación/reproducción determinista de regresiones (`FGuiRecorder`, `FGuiReplayer`).
  - Puente dinámico de extensiones `vs-gui-*` (`VeroScriptGuiExtensionBridge.h`: `FGuiExtensionHostBridge`, `FGuiExtensionRegistry`, `veroscript_gui_extension_query`), pintado de texturas externas compartidas (`VeroScriptGuiExternalTexture.h`: `FExternalTextureSurface`, `FPaintContext::DrawTexture`), despertar del bucle del host en reposo (`FContext::SetWakeupCallback`), decodificación SVG estática en el host (`IMG-01`), reloj de reproducción de GIF animados (`FAnimatedImagePlayer`, `IMG-02`) y edición de clústeres de grafemas O(1) UAX #29 de Unicode 17.0.0 (`FONT-01`).

<!-- docs-navigation -->

---

[GUI](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/es-ES/index.md)

[en-US](../../en-US/Reference/Framework.md) · [de-DE](../../de-DE/Reference/Framework.md) · [es-ES](Framework.md) · [fr-FR](../../fr-FR/Reference/Framework.md) · [it-IT](../../it-IT/Reference/Framework.md) · [ja-JP](../../ja-JP/Reference/Framework.md) · [ko-KR](../../ko-KR/Reference/Framework.md) · [pt-BR](../../pt-BR/Reference/Framework.md) · [ru-RU](../../ru-RU/Reference/Framework.md) · [zh-CN](../../zh-CN/Reference/Framework.md) · [zh-TW](../../zh-TW/Reference/Framework.md)
