# Documentación técnica de la CLI de VeroScript

`VeroScriptCli` es una capa delgada de procesos. Proporciona los puntos de entrada `veroscript`,
`veroscript-lsp` y `veroscript-dap` sin volver a implementar el
compilador, la VM, la API de incrustación de C++ ni la semántica del servicio de lenguaje.

## Responsabilidades del proceso

La CLI gestiona el análisis de argumentos, el despacho de comandos, los flujos a nivel de proceso, la orquestación de REPL y
modo de vigilancia, la selección de fuentes/archivos, la búsqueda de entorno y recursos del SDK,
la política de códigos de salida y los puntos de entrada de los procesos LSP/DAP. Los módulos core, sesión de C++, AOT y
Tooling siguen siendo la fuente del comportamiento del lenguaje.

Las opciones de comandos, los nombres de subcomandos, las variables de entorno, los códigos de salida, los ID de diagnóstico
y los formatos de salida son superficies de compatibilidad. No deben traducirse
ni modificarse únicamente para mejorar la redacción.

## Recursos en tiempo de ejecución

Los procesos independientes deben localizar la biblioteca estándar con la versión coincidente y
los catálogos de localización. La resolución de recursos debe seguir siendo reubicable y no debe
utilizar silenciosamente copias obsoletas del directorio de compilación. Un recurso faltante o incompatible es un
fallo de inicio o configuración, no un respaldo con idioma vacío.

## Puntos de entrada de protocolo

Los puntos de entrada LSP y DAP delegan el comportamiento del protocolo en `VeroScriptTooling`. La CLI
debe preservar el entramado de flujos, el orden de las solicitudes, la cancelación, la separación entre stderr y stdout
y el comportamiento de salida del proceso esperado por esos servicios.

## Detalles de comandos y recursos

El punto de entrada ordinario despacha las operaciones de compilación, comprobación, ejecución y gestión de paquetes;
el proceso de REPL y vigilancia añade la orquestación interactiva de fuentes y cambios de archivos.
`VeroScriptLspMain` y `VeroScriptDapMain` son puntos de entrada de proceso exclusivos de protocolo
y delegan el comportamiento del lenguaje en `VeroScriptTooling`. La CLI no debe
crear una segunda implementación de Session, del depurador ni del estado del espacio de trabajo.

El resolutor de rutas de la CLI debe preservar la distinción entre una raíz de código fuente, una
raíz del SDK, un directorio `bin`, el directorio de la biblioteca estándar y el
directorio de localización. Un ejecutable descubierto y sus recursos deben proceder de una
instalación compatible; el respaldo mediante variables de entorno y `PATH` es un comportamiento de descubrimiento,
no una licencia para mezclar versiones.

## Páginas detalladas

- [Contrato de procesos y recursos de la CLI](process-and-assets.md)

## Fuente de verdad

Utilice `Private/`, el destino CMake de la CLI, las pruebas de procesos, las API públicas de Tooling y
las pruebas básicas de empaquetado/SDK. Actualice este documento cuando haya cambios en el despacho de comandos,
la búsqueda de recursos, el comportamiento de flujos, las variables de entorno, los códigos de salida o
los límites de procesos LSP/DAP.

## Inicialización de proyectos

`Private/VeroScriptCliProject.cpp` implementa `project init` como creación local de archivos en C++17,
sin cargar entornos de paquetes ni invocar la compilación. Utiliza
la creación exclusiva de archivos para preservar los archivos existentes ante llamadas concurrentes y
reserva el comando `project` en el registro nativo de la CLI. La prueba de proceso
`VeroScriptProjectInitCliTests` cubre rutas, ejecución repetida,
conflictos, creación concurrente y recuperación ante fallos de escritura. Se registra únicamente
para compilaciones nativas; cuando los servicios de compilación están presentes, también compila
y ejecuta la aplicación generada y el ejemplo de proyecto documentado. Mantenga las
plantillas de proyecto y compilación alineadas con sus esquemas `0.1.1` existentes; la inicialización
no fabrica bloqueos de dependencias ni estado de instalación.
La conversión de rutas UTF-8 admite tanto C++17 como C++20; la regresión de CMake de empaquetado
compila el inicializador independiente en ambos modos tratando las advertencias como errores.

<!-- docs-navigation -->

---

[Documentación para desarrolladores](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/es-ES/index.md)

Idioma: [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
