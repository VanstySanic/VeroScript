# Desarrollo del complemento GUI de JetBrains

## Propiedad y dependencia

El [descriptor del complemento](../../../META-INF/plugin.xml) es propietario de la identidad del complemento y de la dependencia obligatoria del complemento base. El proyecto base de VeroScript proporciona la resolución del Runtime, la configuración del compilador y el resaltado léxico de VS; sus clases no se reempaquetan. La [dependencia de proyecto localPlugin de Gradle](https://plugins.jetbrains.com/docs/intellij/tools-intellij-platform-gradle-plugin-dependencies-extension.html#local-plugin) proporciona desarrollo, pruebas e integración en el sandbox del IDE. Los dos ZIP de instalación permanecen separados.

Utiliza JDK/JVM 21, Gradle 9.5.0, Kotlin 2.4.0 y IntelliJ Platform Gradle plugin
2.19.0. SDK: Rider 2026.1.2, compilación mínima `261.24374.151`, rama superior
`262.*`. Otras ramas requieren su propia verificación. No se incluye ningún ejecutable nativo ni
proveedor. La licencia MIT raíz se incluye como `META-INF/LICENSE`;
los avisos del wrapper de Gradle están en `Resources/Licenses`.

## Diseño y contratos

`gui-compile` produce el contenedor estándar de aplicación `.vsapp`. Check y Preview
lo pasan a la CLI nativa, que lee el contenedor y el bytecode de Core.
Utiliza juntos el Runtime, las bibliotecas de VM y los proveedores GUI coincidentes.

- `language/`: analizadores léxicos independientes de marcado/estilos sensibles a mayúsculas y PSI plano;
  sin inspecciones de espacios de nombres XML ni semántica CSS de navegador. El resaltado por capas
  reutiliza el analizador léxico base de VS para script en línea y el analizador léxico GUI para estilo en línea.
- `GuiMarkupModel`: datos estructurales en caché por archivo para autocompletado, referencias de
  código fuente y documentación. No realiza comprobación de tipos. No se inicia ningún escaneo recursivo del espacio de trabajo,
  comprobación nativa automática ni vista previa durante la edición. Las utilidades al escribir
  se omiten por encima de 1 MiB y con múltiples cursores.
- `Resources/Catalog/gui.json`: sugerencias integradas procedentes de metadatos fuente de GUI.
  Regenéralo con `python Resources/Tools/update-catalog.py`; revisa su diff.
  Los hashes fuente exponen desviaciones; este catálogo no sustituye a `FGuiSchema`.
  Los esquemas personalizados desconocidos son validados por la herramienta nativa y nunca rechazados por
  esta lista finita. Preserva las grafías Original/Mark y los enlaces/eventos heredados.
  La extracción sigue importaciones locales desde `VeroScriptGui.vs`, incluidos archivos de soporte
  transitivos. Los valores Mark omitidos usan nombres de declaración. Los límites de clase y
  los comentarios/literales enmascarados mantienen independientes los metadatos de cada declaración.
  El esquema de catálogo 2 preserva el `qualifiedName` de cada declaración, incluidos los ámbitos
  `VS::Gui::Internal`. La búsqueda y la documentación de widgets usan ese nombre;
  los nombres hoja y los alias Mark siguen disponibles. Genera y empaqueta el catálogo
  junto con su consumidor.
- `run/`: hereda la configuración base de Runtime/idioma/compilador y luego resuelve cada ruta
  respecto a su origen. El orden en la CLI es: opciones globales de compilador/entorno incluido
  `--path`, opciones de backend GUI, tarea `gui-*`, opciones de tarea y luego `--` y argumentos
  de script de vista previa. Preserva `--asset` repetidos y límites de fotogramas `int64`.
- Check/compile no ejecutan la inicialización de scripts. Preview es propietario de un proceso nativo;
  el manejador de procesos de Rider proporciona detención/terminación. Los ID de backend son opcionales.
  No existe un adaptador de lanzamiento DAP consciente de GUI. La conexión a un host ya preparado es
  responsabilidad del complemento base. Los enlaces de consola archivo/línea no reinterpretan
  las columnas nativas en puntos de código ML como desplazamientos UTF-16.

La extracción de metadatos acepta espacios en blanco del lenguaje entre `@` y los nombres de anotación, incluidos `@GuiWidget` y `@ GuiWidget`, con los mismos resultados de propiedades/eventos y herencia. Los cambios de hash fuente siguen requiriendo actualizar y revisar el catálogo aunque sus tipos expuestos no cambien.

## Verificación y publicación

Invariantes del editor: cada analizador léxico es propietario de sus tokens de lenguaje y respeta rangos
acotados de escaneo, incluidos marcadores de cierre parciales. Los cuerpos en línea se detienen en la siguiente
frontera raw/CDATA sin buscar repetidamente en el resto del archivo. Un caso de regresión de conteo de lecturas
de código fuente garantiza el escaneo lineal independientemente de la velocidad de la máquina.
El autocompletado consume las confirmaciones `=`/`:`,
conserva los valores existentes y sustituye el nombre completo con Tab. Las referencias locales simples `src`
usan `GuiStringLiteralManipulator` para renombrado/edición de rutas; escapa el marcado insertado
y conserva las comillas sin cerrar. Las rutas con entidades escapadas permanecen fuera de la navegación
local. Las rutas nativas absolutas se resuelven desde la raíz del SO y se revinculan con el
prefijo nativo completo, en lugar de la semántica de raíz de proyecto del SDK. Las rutas relativas
conservan el contexto de su archivo declarante. La conversión de rutas de raíz de proyecto del SDK está deshabilitada.
Normaliza únicamente los separadores nativos, preservando las barras invertidas literales de POSIX. La decodificación
de referencias conserva caracteres `?` en nombres de archivo y la normalización NFC de macOS del SDK.
La revinculación relativa mantiene el comportamiento del SDK: cuando no puede formarse una ruta relativa, el
texto de referencia permanece sin cambios. Los traslados entre volúmenes/sistemas de archivos requieren revisión
y aceptación independientes; no se anuncian como compatibilidad automática de migración.
Los destinos de documentación rechazan instantáneas editadas; la documentación de estilos
se restringe a tokens de propiedad. Las acciones contextuales limpian opciones incompatibles de plantilla de
tarea/entrada y conservan salidas personalizadas aplicables. El comprobador estático
examina entradas propias en lugar de cachés o sandboxes del SDK de Gradle.

Desde este directorio de módulo:

```sh
python -B Resources/Tests/test_catalog.py
python -B Resources/Tools/check-static.py
./gradlew :test :verifyPluginProjectConfiguration :verifyPluginStructure :buildPlugin
./gradlew :veroscript:buildPlugin
./gradlew :verifyPlugin
```

Windows: `gradlew.bat`; POSIX: `bash ./gradlew` si es necesario. Un SDK instalado puede
seleccionarse con `-PlocalIdePath=/absolute/path/to/Rider`. Las rutas de tareas raíz evitan
la selección involuntaria de todas las tareas de prueba hermanas. Las salidas son archivos separados
`VeroScriptGuiJetBrains-0.7.1.zip` y el ZIP del complemento base. El empaquetador agregado de IDE
registra GuiJetBrains de forma independiente, compila su complemento base y verifica ambos
ZIP locales juntos frente a sus propias versiones. Los comandos anteriores siguen
disponibles para compilaciones de desarrollo independientes.

Cuando el complemento base no está publicado, `:verifyPlugin` por sí solo no puede resolver su
dependencia obligatoria desde Marketplace. Valida ambos ZIP juntos con la CLI oficial de
Plugin Verifier: coloca sus rutas absolutas en líneas separadas en `plugins.txt`
y ejecuta el comando siguiente. Esto proporciona el complemento base local para la resolución
de dependencias; valida ambos resultados notificados antes de publicar.

```sh
java -jar /absolute/path/to/verifier-cli.jar check-plugin @/absolute/path/to/plugins.txt /absolute/path/to/Rider
```

Las pruebas cubren reinicios del analizador léxico y ediciones incompletas, herencia de catálogo y restricciones
de estilos, orígenes de rutas portables, validación de fotogramas/entradas, orden de opciones de CLI,
separación de argumentos, activos, sobrescrituras, persistencia, registro y todos los paquetes de recursos registrados.
Las pruebas con entorno de pruebas del SDK no sustituyen la aceptación real en Rider. Prueba Check/Compile/Preview
reales con un Runtime habilitado para GUI para ML/VS/artefactos, reubicación, proveedores instalados,
rutas con espacios/no ASCII, cancelación/Stop y enlaces de error nativos en cada SO de destino.
Confirma el resaltado en línea, el autocompletado/primera selección, comillas/etiquetas, navegación `src`
y comportamiento normal de `.vs` con ambos complementos instalados.

Consulta [Mantenimiento de integración de editores](../../../../../../../../Resources/Docs/Developer/es-ES/editors.md#acceptance-evidence).

Los entornos de prueba del editor inicializan soluciones de carpetas normales de Rider mediante un módulo SDK
incluido solo para pruebas y usan archivos locales reales. ReSharper se deshabilita únicamente en la
JVM de pruebas; la guarda contra daños en configuración del SDK usa los valores predeterminados inicializados de Rider.

La interfaz interactiva de Rider, Preview/Stop en ventana real, la reubicación, otros sistemas operativos
y la integración con un host real siguen requiriendo aceptación por separado. Estos
resultados se aplican al entorno probado y no establecen esos casos restantes.

Mantén sincronizados los paquetes de interfaz localizados y los idiomas paralelos de Usuario/Desarrollador. El manifiesto
del módulo está registrado en el catálogo compartido; ejecuta las comprobaciones de publicación de documentación
al actualizar la documentación.

[Guía de usuario](../../User/es-ES/index.md) ·
[Estándares](../../../../../../../../Resources/Docs/Standards/es-ES/GENERAL.md)

## Invocación de Check/Bake y rutas guardadas

`GuiCommand.arguments()` antepone `--backend=vm` para `check` y `compile`, antes de que `--path` pueda preparar un entorno de paquetes, de modo que se suprime la selección de JIT de ejecución para esas tareas. Preview no emite ninguna anulación de backend de ejecución ni de JIT y conserva los valores predeterminados nativos. Los campos de backend GUI siguen siendo selecciones de servicio independientes. `GuiCommand.persist()` convierte únicamente `java.io.File.separatorChar` en `/` en rutas almacenadas relativas al proyecto; preserva las barras invertidas literales en nombres de archivo POSIX. Mantén pruebas de regresión para orden de opciones, proveedores omitidos/auto/none/personalizados tras la persistencia de configuración y recorridos completos de nombres de archivo nativos. Verifica el comportamiento de rutas en cada SO de destino; los resultados en Windows no validan el comportamiento en POSIX.

[SDK de Rider](../../../../../VeroScriptJetBrains/Resources/Docs/Developer/es-ES/index.md#rider-platform-sdk)

<!-- docs-navigation -->

---

[Documentación para desarrolladores](../../../../../../../../Resources/Docs/Developer/es-ES/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
