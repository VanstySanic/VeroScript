# Documentación técnica de VeroScript Python

Este directorio documenta el grupo del lenguaje Python para mantenedores y autores de enlaces. Describe contratos de código fuente y binarios; no es un tutorial de usuario de Python. La sintaxis de Python, la sintaxis de VeroScript, los nombres de API, los nombres de módulos, las opciones de comandos, las claves JSON y los diagnósticos permanecen exactamente como están escritos en el código fuente.

## Propiedad de los módulos

El grupo contiene cinco módulos:

- `VeroScriptPython` es el adaptador de CPython sobre la ABI C estable de Interop. Gestiona sesiones, valores tipados, contenedores, paquetes, callbacks, reflexión, invocables retenidos, serialización y clases del host respaldadas por Python.
- `VeroScriptPythonAot` emite código fuente Python independiente o un paquete fuente de varios archivos. La salida generada no carga la VM, la biblioteca compartida Interop ni la extensión de CPython.
- `VeroScriptPythonFrontend` analiza estáticamente el subconjunto admitido de declaraciones tipadas de Python 3.11 sin importar ni ejecutar los módulos de entrada.
- `VeroScriptPythonBindGen` convierte las declaraciones del frontend en metadatos de Binding Catalog y referencias de API por entrada.
- `VeroScriptPythonTranspiler` reduce el subconjunto tipado de Python admitido a VeroScript y valida el código fuente generado con el compilador real.

## Límite de las herramientas estáticas

Frontend, BindGen y Transpiler son herramientas estáticas. No deben importar, ejecutar ni usar efectos secundarios en tiempo de ejecución de un módulo de entrada. Las características dinámicas no admitidas, firmas sin tipos, semántica de precisión arbitraria que no pueda preservarse, comportamiento asíncrono, reflexión y herencia no admitida deben fallar explícitamente en lugar de aproximarse.

El modo proyecto resuelve el grafo completo de módulos suministrado antes de generar salida. El diseño relativo de paquetes, nombres de módulos, importaciones, mapas de origen, referencias de API y entradas de manifiesto deben permanecer mutuamente coherentes. Las salidas se preparan y confirman con reversión de mejor esfuerzo; el reemplazo no debe ocurrir tras un fallo de análisis, reducción, resolución de importaciones o validación final del compilador.

## Límite de tiempo de ejecución y código generado

El adaptador de CPython libera el GIL durante el trabajo nativo cuando la implementación lo permite y lo vuelve a adquirir para los callbacks de Python. Las restricciones del hilo creador, la propiedad de invocables retenidos, la reentrada de callbacks y la sincronización del estado compartido de Python forman parte del contrato público. Un callback de trabajador no debe invocar una operación de sesión confinada al hilo creador.

El tiempo de ejecución AOT independiente conserva la semántica de enteros, contenedores, excepciones, módulos y concurrencia de VeroScript únicamente para el subconjunto ejecutable documentado. Los trabajadores generados utilizan hilos del sistema operativo, aíslan las variables globales y campos estáticos del script y conservan la identidad de los canales como mecanismo explícito de compartición sincronizada.

## Detalles de objetos y artefactos de Python

Los principales objetos de tiempo de ejecución son `Session`, `Value`, `Package`, identificadores de invocables retenidos, `HostParameter` y objetos de registro de clases/funciones del host. Una sesión debe cerrarse explícitamente en su hilo creador. Los contenedores `Value` utilizan tipos de elementos explícitos para que los contenedores vacíos y de ancho reducido no dependan de la inferencia de tipos de Python; la iteración y `keys()`/`values()`/`items()` devuelven instantáneas propietarias. Los callbacks del host y los callbacks de mutación tienen reglas distintas de excepciones y concurrencia, y el estado propiedad de callbacks debe proporcionar su propia sincronización.

El paquete AOT contiene un manifiesto y archivos de tiempo de ejecución de compatibilidad. El reemplazo prepara primero los archivos y solo se permite en un directorio regular vacío o en uno que contenga un manifiesto de Python AOT de VeroScript estructuralmente válido sin contenido ajeno; los archivos `__pycache__` reconocidos del intérprete son el único contenido generado adicional tolerado. Se rechazan los enlaces finales y los junctions de Windows; la ruta de salida puede estar brevemente ausente durante la confirmación, y un fallo intenta restaurarla. El programa generado utiliza el intérprete de Python del usuario y no busca ni empaqueta un SDK de Python.

## Empaquetado y control de versiones

El wheel y la distribución fuente deben incluir la extensión nativa correspondiente, la biblioteca Interop, los archivos fuente Python, la información de tipos, la biblioteca estándar y los activos de localización. `VeroScriptVersion.h` es la fuente autoritativa de versión semántica; los metadatos del paquete y la versión importada del tiempo de ejecución deben coincidir.

El modo proyecto del frontend emite un artefacto AST por entrada más un manifiesto de proyecto. El modo proyecto de BindGen emite un Binding Catalog fusionado, una referencia de API por entrada y `bindgen.manifest.json`. El modo proyecto del transpilador conserva el diseño relativo de paquetes, resuelve las importaciones relativas al proyecto suministradas, emite mapas de origen y escribe `transpile.manifest.json` únicamente tras validar el grafo completo. Una importación fallida, un módulo duplicado, una declaración ambigua o una comprobación final fallida del compilador deben dejar intacta la salida anterior.

## Páginas detalladas

- [Tiempo de ejecución y herramientas estáticas de Python](runtime-and-tools.md)
- [AOT y empaquetado de Python](aot-and-packaging.md)
- [Cadena de herramientas y contrato de paquetes de Python](toolchain-and-packaging.md)

## Fuente de verdad

Usa los paquetes fuente de Python, el código del adaptador nativo, el AST del frontend, las pruebas del generador y del transpilador, los archivos CMake, los metadatos de paquetes y las herramientas de validación de distribución como fuente de verdad. Actualiza este documento cada vez que cambie un subconjunto admitido, una regla de concurrencia, un artefacto generado, un diseño de paquete o un mapeo de ABI.

[Python en Android e iOS](mobile.md)

<!-- docs-navigation -->

---

[Documentación para desarrolladores](index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/es-ES/index.md)

Idioma: [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
