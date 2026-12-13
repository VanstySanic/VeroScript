# Documentación técnica del instalador de VeroScript

`VeroScriptInstaller` contiene la implementación multiplataforma de instalación, reparación,
desinstalación, lotes y diseño de paquetes. Este documento está dirigido a
mantenedores y autores de herramientas de publicación. Para los comandos de usuario final, consulte la
[guía de instalación y distribución](../../User/es-ES/index.md).

## Propiedad de módulos

El módulo se divide en cuatro capas:

- `Core/` gestiona los archivos de lotes, manifiestos, metadatos de paquetes, validación, seguridad
  de rutas, información de plataforma, reintentos y el motor de instalación.
- `App/` gestiona la aplicación gráfica de Avalonia, el progreso/informes y la localización
  de la interfaz de usuario.
- `Tool/` gestiona el punto de entrada de línea de comandos para lotes y compilación.
- `Tests/` verifica los contratos del núcleo, la interfaz de usuario, los lotes y el empaquetado.

El núcleo debe seguir siendo utilizable sin la aplicación gráfica. El texto de la interfaz de usuario,
la presentación del progreso y el cableado de procesos no deben ser necesarios para validar un
manifiesto ni para realizar una operación segura en el sistema de archivos.

## Invariantes de lotes y manifiestos

Los archivos de lotes, las definiciones de productos, los manifiestos de paquetes y los manifiestos del instalador
deben validarse antes de la extracción o el reemplazo. Las rutas se validan respecto a
la raíz prevista; el recorrido de directorios, el escape absoluto, el contenido ajeno inesperado y
las entradas de paquete ambiguas deben fallar de forma segura. Las operaciones de sistema de archivos reintentables no deben
convertir una operación parcial en un éxito notificado.

Las operaciones de instalación, reparación y desinstalación deben ser idempotentes cuando el contrato
público lo prometa. El reemplazo atómico, la limpieza, el comportamiento de reversión y el
informe de fallos deben documentarse a partir de la implementación del núcleo y las pruebas.

## Integración de plataforma

La integración de rutas en Windows y Unix son implementaciones independientes detrás de la interfaz
del núcleo. Las actualizaciones de PATH, la configuración del shell, los permisos y el descubrimiento de
plataforma deben preservar las reglas específicas de cada plataforma; no los normalice en
una única operación de cadena insegura.

## Registro de instalación y detalles de reversión

La instalación se prepara por componente y escribe un registro de instalación que
rastrea las raíces de componentes, los archivos propios, la identidad del producto, la huella digital del manifiesto
y cualquier mutación de `PATH` en tiempo de ejecución. La reparación requiere la identidad exacta del paquete del instalador,
la versión del producto, la plataforma, la arquitectura y la huella digital del manifiesto
que describe el registro. La desinstalación elimina únicamente los archivos registrados y las entradas de PATH propias;
los archivos que no pertenecen a la instalación se conservan.

Las raíces de destino no deben superponerse con la carga útil protegida del instalador ni entre
sí, y los destinos administrados y sus ancestros se comprueban en busca de enlaces.
La reubicación valida el registro existente, los registros hermanos, la seguridad del destino
y la propiedad antes de preparar el traslado. Los fallos anteriores a la confirmación activan la reversión;
los fallos de limpieza posteriores a la confirmación conservan los diarios para un intento posterior de limpieza sin
notificar la instalación completada como fallida. `LoadRecordAsync` lee el registro de instalación y el estado de transacción sin modificarlos. Seleccione Recuperar instalación en el asistente o ejecute el comando `recover --record <path>` de Tool del instalador para recuperar explícitamente una transacción pendiente.

Los instaladores formales actuales contienen componentes funcionales; la documentación y los ejemplos se distribuyen a través de Resources. Los manifiestos y registros heredados pueden contener todavía componentes auxiliares para reparación/desinstalación, pero el asistente gráfico los excluye de nuevas selecciones y rechaza selecciones que dependan de componentes no disponibles. Registre los componentes realmente instalados en lugar de inferirlos a partir del árbol fuente actual.

## Localización y recursos de publicación

Los catálogos fuente de la interfaz de usuario pertenecen a este módulo bajo `App/Resources/Localization/<culture>/`. El instalador incrusta estos catálogos JSON en su ensamblado de aplicación. Los nombres de cultura deben ser etiquetas BCP 47 canónicas calificadas. La selección y el respaldo en inglés se controlan por catálogo. Las claves de recursos, campos de protocolo, nombres de enumeraciones, opciones de comandos, rutas, valores de versión e ID de diagnóstico son identificadores técnicos y deben conservar su grafía.

## Páginas detalladas

- [Ciclo de vida y seguridad del instalador](lifecycle-and-safety.md)
- [Contrato de compilación y lotes del instalador](build-and-bundle.md)
- [Procedimiento de validación de publicaciones](release-validation.md)

## Fuente de verdad

Utilice `Core/`, `App/`, `Tool/`, los archivos de proyecto, las pruebas de lotes/manifiestos y las pruebas
básicas de empaquetado. Actualice este documento siempre que cambien el diseño de archivos, el esquema de manifiestos,
la política de seguridad de rutas, el comportamiento de reversión, la integración de plataforma, el ciclo de vida de instalación
o la localización del instalador.

- [Automatización del instalador](automation.md)

- [Diseño de publicación y reglas de distribución](release-layout.md)

[Propiedad y recuperación de asociaciones de archivos](file-associations.md)

<!-- docs-navigation -->

---

[Documentación para desarrolladores](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/es-ES/index.md)

Idioma: [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
