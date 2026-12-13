# Documentación técnica de VeroScript WebAssembly

Este directorio documenta el SDK de WebAssembly sin interfaz gráfica. Está vinculado a
`VeroScriptWebAssembly.h`, `VeroScriptWebAssemblyC.h`, los enlaces de TypeScript, la compilación
con Emscripten y las pruebas en navegador. No documenta un editor, una aplicación HTML, un framework
CSS ni un producto frontend.

## Superficies públicas

El módulo WebAssembly tiene tres superficies relacionadas:

- La API de C++ `VeroScript::WebAssembly::FRuntime` es el envoltorio orientado a la implementación.
- La ABI de C de WebAssembly expone manejadores opacos de runtime, estructuras de resultado, entradas de
  archivos virtuales, selección de idioma, descubrimiento de catálogos disponibles y operaciones de ejecución.
- El módulo TypeScript generado y sus archivos de declaración constituyen la superficie del SDK
  orientada al navegador y deben mantener la paridad con los contratos de C y C++.

El runtime de WebAssembly depende del núcleo del lenguaje, la API de host de C++ y los activos
compartidos de biblioteca estándar y localización. No debe introducir un segundo contrato
de versión del lenguaje o del bytecode.

## Políticas de ejecución

Consulta [ABI de WebAssembly, artefactos y contrato de publicación — Capacidades de programa y entrada](release-contract.md#web-execution-policy).

La línea base publicada no anuncia hilos de trabajo a nivel de script. Un
script sin acotar se detiene terminando su Web Worker propietario. La entrada interactiva
suspende el runtime mientras el proveedor espera entrada; solo puede haber una
ejecución interactiva activa por módulo Wasm.

## Reglas de artefactos y enlaces

La biblioteca estándar y los catálogos de localización están integrados en el sistema de archivos
virtual generado. El conjunto de artefactos de publicación, las declaraciones generadas y las
comprobaciones de paridad de enlaces forman un único contrato. Un cambio en `VeroScriptWebAssemblyC.h`,
los enlaces de TypeScript, los campos de resultado, los nombres de backend, las etiquetas de idioma o los nombres de
archivos generados requiere actualizar conjuntamente las pruebas de paridad y de navegador.

La selección de idioma utiliza etiquetas BCP 47 canónicas descubiertas desde los catálogos
integrados. La implementación no debe codificar de forma fija el número de idiomas
admitidos. Las claves de catálogo, los identificadores de API, los nombres de backend, los diagnósticos y
los valores de versión nunca se traducen.

## Detalles de la API del runtime

`createVeroScriptRuntime()` crea el runtime compatible con Asyncify para entrada interactiva,
mientras que `createFastVeroScriptRuntime()` es la fábrica preferida de baja latencia
cuando toda la entrada se proporciona de antemano. `runSource` es síncrono tras la creación
del módulo; `runSourceInteractive` devuelve una promesa y mantiene suspendido el estado de la VM/script
mientras el proveedor espera entrada. Solo puede haber una ejecución interactiva activa
en un módulo Wasm. Las excepciones del proveedor rechazan la promesa después de que el
runtime salga de su espera de entrada de forma segura.

`runSource` acepta una etiqueta de archivo, superposiciones opcionales de código fuente, entrada estándar,
argumentos de script y un backend seleccionado. Se admiten los puntos de entrada `void main(string[]
args)` e `int main(string[] args)`; un resultado entero distinto de cero sigue siendo
una ejecución correcta y se devuelve como `exitCode`. Se rechaza la entrada con NUL incrustado.
Spawn no forma parte de la línea base publicada en navegador, por lo que un intento de
hilo de trabajo de script informa el diagnóstico estructurado de fallo en lugar de colgar el
módulo Wasm.

Cuando el artefacto anuncia `supportsCompiledPrograms`, `compileSource` analiza
y compila un grafo de código fuente una vez y devuelve un `VeroScriptProgram` propio.
Las llamadas repetidas a `run` usan un estado de ejecución nuevo reutilizando el programa
compilado; `runInteractive` solo está disponible en el artefacto compatible con Asyncify.
Los programas deben eliminarse antes que su runtime, y la eliminación del runtime libera
cualquier manejador de programa restante. La compatibilidad con programas compilados es una capacidad
del artefacto, no una nueva versión de bytecode ni del lenguaje.

## Páginas detalladas

- [Runtime y enlaces de WebAssembly](runtime-and-bindings.md)
- [ABI de WebAssembly, artefactos y contrato de publicación](release-contract.md)
- [Contrato de compilación y artefactos de WebAssembly](build-and-artifacts.md)

## Manejadores de runtime y programa en la ABI de C

El manejador de runtime de la ABI de C está controlado por un solo llamador a la vez. El puntero
devuelto por una llamada que produce resultados pertenece al runtime hasta la siguiente
operación que sustituya ese resultado o hasta la destrucción del runtime. Durante una espera
de entrada Asyncify, los getters con estado y las operaciones de texto no están disponibles;
los hosts deben reintentar una vez finalizada la llamada interactiva.

vero_web_supports_threads informa si el artefacto se compiló con
concurrencia de scripts respaldada por pthread. El artefacto predeterminado de navegador utiliza en su lugar
Web Workers independientes para programas concurrentes. Esta capacidad es independiente
de los indicadores del SDK supportsInteractiveInput y supportsCompiledPrograms.

Los puntos de entrada de contexto aceptan pares prestados de ruta/código fuente de archivo virtual. El
punto de entrada de compilación crea un manejador de programa propiedad del runtime; run_program y
run_program_interactive reutilizan su módulo compilado con estado de ejecución nuevo.
vero_web_destroy_program libera ese manejador y debe llamarse antes de descartar un
runtime propietario de programas cuando se requiera limpieza determinista.

## Fuente de verdad

Utiliza los encabezados públicos de WebAssembly, `Bindings/`, la implementación nativa de WebAssembly, los
scripts de compilación de Emscripten, la auditoría de artefactos, las comprobaciones de paridad de declaraciones, las pruebas de humo
y las pruebas de navegador como fuente de verdad. Este documento debe actualizarse con cualquier cambio en la
ABI de WebAssembly, artefactos generados, política de ejecución, proveedor de entrada, cancelación o
empaquetado de activos.

<!-- docs-navigation -->

---

[Documentación para desarrolladores](index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/es-ES/index.md)

Idioma: [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
