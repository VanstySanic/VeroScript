# Documentación técnica del núcleo de VeroScript

[Backends de VM reemplazables](vm-backends.md)

Este directorio documenta el núcleo del lenguaje y su implementación nativa. Está dirigido a mantenedores y autores de módulos. No es un tutorial del lenguaje ni un manual de usuario del tiempo de ejecución. Los encabezados públicos y las pruebas definen el contrato soportado; este documento registra la arquitectura y las reglas que deben permanecer visibles cuando cambia la implementación.

## Canalización

El núcleo es propietario de la interfaz frontal del lenguaje, el AST, los diagnósticos, el cargador de módulos, el preprocesador, el compilador semántico, el bytecode, la VM, la generación de código, el JIT, los paquetes, la reflexión, los enlaces con el host, la serialización externa, la concurrencia, la depuración, la recarga en caliente y la selección de configuración regional. La canalización normal es:

1. Resolver archivos de origen, superposiciones, importaciones y entradas de paquete.
2. Tokenizar y preprocesar conservando las ubicaciones de origen.
3. Analizar sintácticamente declaraciones, expresiones, instrucciones, tipos y metadatos en el modelo AST público.
4. Realizar análisis semántico, resolución de tipos, gestión de sobrecargas y genéricos, comprobaciones de propiedad/ciclo de vida y comprobaciones de visibilidad de módulos.
5. Emitir bytecode y metadatos de depuración, y luego enlazar la información de paquetes/módulos.
6. Ejecutar a través de la VM o de un backend JIT seleccionado por política.

Un fallo en cualquier etapa debe conservar los diagnósticos estructurados y las ubicaciones de origen; no debe producir silenciosamente un programa distinto.

## Invariantes en tiempo de ejecución

`VeroScriptVm`, `FValue`, los identificadores de objetos y contenedores, los valores de función, los valores del host y las referencias forman un único modelo de propiedad. La destrucción, las referencias, los eventos de mutación, la serialización externa y los invocables retenidos deben preservar la identidad y el ciclo de vida de los objetos. Una devolución de llamada de mutación de contenedor observa una mutación completada; una excepción procedente de la devolución de llamada no revierte la mutación.

Las variables globales de script y los campos estáticos de clase están aislados por trabajador nativo. Los canales son la capacidad sincronizada explícita entre trabajadores. Los registros de tareas y los identificadores de tarea son locales al trabajador. Las restricciones del hilo creador sobre sesiones e invocables retenidos forman parte del contrato de integración.

## Backends de ejecución

Consulte [Arquitectura del núcleo y canalización de compilación — Selección de backend](architecture-and-pipeline.md#core-vm-ownership).

## Límites públicos y privados

`Public/` es la superficie de inclusión nativa soportada. `Private/` contiene el compilador, el analizador sintáctico, la VM, el JIT y detalles de implementación. Los consumidores externos y los adaptadores de lenguaje deben utilizar los encabezados públicos. Un pequeño conjunto de destinos de integración en el árbol de código fuente, herramientas e implementación AOT recibe rutas de inclusión privadas explícitamente desde CMake; se trata de dependencias amigas revisadas, no de una API instalada ni soportada, y la lista permitida no debe crecer de manera informal.

El SDK nativo de C++ es un contrato de biblioteca estática acoplado a la compilación: los consumidores recompilan con los encabezados, biblioteca, arquitectura, tiempo de ejecución e identidad de compilación exactos. No se promete compatibilidad binaria de diseño C++ entre compilaciones. La ABI de proceso estable es la superficie C11 `VeroScriptInterop`. Los cambios en diseños C++ públicos, valores de enumeración, formatos de bytecode, registros de enlace con el host, identificadores de diagnóstico o metadatos de paquete siguen requiriendo revisión de compatibilidad.

## Localización y recursos

El núcleo carga los catálogos de tiempo de ejecución y herramientas desde la raíz compartida de recursos de localización y utiliza nombres de directorio BCP 47 canónicos. El descubrimiento de configuraciones regionales se basa en directorios y catálogos; el número de configuraciones regionales no es una constante en tiempo de compilación. Los identificadores de origen, identificadores de diagnóstico, claves JSON, nombres de API, rutas, valores de versión y ejemplos de código son tokens técnicos y no se localizan.

## Sesión, paquetes y enlaces con el host

La superficie pública de sesión separa la carga de código fuente/archivos/paquetes, la compilación sin confirmación, la confirmación de un módulo compilado, la ejecución, la limpieza y la recarga. La recarga respaldada por archivos conserva la ruta de origen de recarga; las superposiciones de código fuente no crean una ruta de recarga. La carga de paquetes valida la forma de aplicación o biblioteca antes de convertirla en el módulo cargado. La recarga en caliente es opcional y conserva el estado que la implementación marca explícitamente como recargable; una recarga fallida restaura el estado pendiente de reversión en lugar de sustituir el módulo en funcionamiento por un resultado parcial.

El registro de enlaces con el host se prepara a través del catálogo: funciones nativas, tipos del host, plantillas e instanciaciones de tipos genéricos del host, miembros, operadores, devoluciones de llamada de clonación, tipos heredables, enumeraciones con ámbito y factorías de subclases se validan antes de su uso. La reflexión enumera tipos cargados, campos, métodos de instancia, funciones libres, variables globales, enumeraciones e interfaces sin exponer estructuras privadas del compilador.

El cargador de módulos también es un límite de integración público. Las rutas de importación, importaciones implícitas, raíces de búsqueda de la biblioteca estándar, superposiciones de origen, definiciones `-D`, macros predefinidas, nombres de tipos del host, política de importaciones circulares y política de acceso de todo el proyecto son entradas explícitas. Los ajustes normalizados del preprocesador contribuyen a la huella digital del origen. Añadir una raíz de biblioteca estándar puede fusionar un árbol hermano `localization/`, de modo que una biblioteca estándar empaquetada y sus diagnósticos permanezcan como una sola unidad de recursos en lugar de dos rutas sin relación.

Los metadatos del bytecode son más que instrucciones ejecutables. El formato de módulo conserva interfaces, enumeraciones con ámbito, metadatos de declaración, indicadores de parámetros por referencia, esquemas de captura de cierres, regiones de excepciones, rangos de inicializadores globales, propiedad de paquetes, declaraciones exportadas y módulos de plantillas incrustados. Estos registros respaldan la reflexión, la recarga en caliente, la carga de paquetes sin código fuente y las herramientas; una optimización de generación de código no debe descartarlos cuando el comportamiento correspondiente sea observable.

## Páginas detalladas

- [Arquitectura del núcleo y canalización de compilación](architecture-and-pipeline.md)
- [Ejecución, estado y paquetes del núcleo](execution-and-state.md)
- [JIT y concurrencia del núcleo](jit-and-concurrency.md)
- [Compilación y recursos en tiempo de ejecución del núcleo](build-and-assets.md)

## Gobernanza de ejecución y observabilidad del JIT

La VM expone la gobernanza cooperativa de ejecución mediante `FExecutionLimits`, `FExecutionControl` y `FScriptCapabilities`. Los límites de instrucciones y de tiempo real utilizan cero para ejecución ilimitada. La cancelación es cooperativa: `RequestCancel` marca el objeto de control compartido, pero no puede finalizar a la fuerza una devolución de llamada nativa o gestionada que ya se esté ejecutando en el hilo del host.

La política de capacidades controla efectos secundarios de la biblioteca estándar tales como operaciones de archivos, entorno, consola y tareas. Una restricción activa debe ser aplicada por la VM en lugar de ser omitida por código JIT. El backend solicitado es `Vm`, `Mixed` o `Jit`; la conexión de un depurador, los rangos de inicialización retenidos, la limpieza acotada y la gobernanza de ejecución que requiere aplicación por el intérprete seleccionan la ruta efectiva de VM.

La política de JIT y `FJitStats` son contratos públicos de observabilidad. Las estadísticas distinguen la actividad de compilación, caché, despacho, respaldo/fallo, presupuesto, tipo de entrada y ruta rápida. Una compilación no soportada es una decisión normal de respaldo, no un diagnóstico del lenguaje, salvo que la propia ejecución falle.

## Actualizaciones del modelo del compilador

El modelo de analizador sintáctico y compilador conserva ahora modificadores de tipo estático y miembros de datos estáticos como variables globales de respaldo propiedad del módulo. El acceso estático se resuelve a través de la jerarquía de tipos declarantes y las interfaces, mientras que las instanciaciones genéricas reciben su propio almacenamiento estático sustituido. Las restricciones de tipo estático son reglas semánticas aplicadas por el compilador, no una convención del emisor.

El AST también conserva metadatos de captura de lambdas, parámetros y límites de tipos genéricos, alias, anotaciones de declaración y rangos de origen necesarios para diagnósticos y herramientas. Cualquier ruta de reducción que consuma el AST debe preservar estas identidades y ubicaciones de origen; las formas de captura o genéricos no soportadas deben fallar explícitamente en lugar de aproximarse.

## Fuente de verdad

Utilice `Public/`, el árbol de responsabilidades correspondiente en `Private/`, el destino CMake del núcleo, pruebas enfocadas de tiempo de ejecución/compilador/VM/JIT y los recursos desplegados de biblioteca estándar y localización. Actualice este documento con cada cambio en comportamiento semántico, política de ejecución, propiedad, ABI pública, formato de bytecode/paquete, diagnósticos o carga de recursos en tiempo de ejecución.

- [Recursos de localización y despliegue](localization-and-resources.md)

- [Contrato de implementación de memoria gestionada](memory-runtime.md)

- [Procesamiento de compilación y metadatos de código fuente](compile-processing.md)
- [Extensiones de compilación de scripts](script-compile-extensions.md)

- [Contrato en tiempo de ejecución de i18n de aplicaciones](i18n-runtime.md)

- [Entornos de módulos y extensiones nativas](module-environments.md)

<!-- docs-navigation -->

---

[Documentación para desarrolladores](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/es-ES/index.md)

Idioma: [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
