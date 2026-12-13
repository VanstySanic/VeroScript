# Contrato de compilación y artefactos de WebAssembly

## Herramientas de compilación y verificación

Compila el motor con Emscripten y CMake. La versión verificada del SDK de Emscripten es `4.0.23`.
La verificación requiere Node.js 20 o posterior con npm y un navegador Chromium. La versión verificada de Node.js es `24.19.0`.

## Módulos de Emscripten

El destino CMake de WebAssembly enlaza `VeroScriptWebAssembly` con el núcleo y crea dos ejecutables
a partir del punto de entrada compartido del módulo: `veroscript-engine` con compatibilidad de entrada interactiva
y `veroscript-engine-fast` sin ella. Ambos integran `stdlib/` y
`localization/` en el sistema de archivos virtual.

Los módulos generados exportan funciones de asignación, consultas de versión de ABI de WebAssembly y
capacidad de hilos, creación/destrucción, selección de idioma, descubrimiento de catálogos,
ejecución/comprobación de código fuente, opciones de código fuente y puntos de entrada de contexto interactivo. La
lista de exportaciones forma parte del contrato generado del SDK.

## Generación de código fuente del SDK

La compilación copia el código fuente y las declaraciones de TypeScript en el directorio de salida de WebAssembly.
Los encabezados públicos nativos, las declaraciones TypeScript generadas y las pruebas de paridad
deben coincidir. Un archivo generado no debe editarse manualmente para ocultar una discrepancia.

Desde la raíz del repositorio, regenera las declaraciones con el aviso SPDX y sangría con tabuladores usando el comando siguiente. Después ejecuta `npm --prefix Extensions/Platform/WebAssembly/VeroScriptWebAssembly run typecheck` para verificar la paridad.

```sh
npm --prefix Extensions/Platform/WebAssembly/VeroScriptWebAssembly run generate:declarations
```

## Comprobaciones de publicación

La auditoría de artefactos requiere el conjunto completo de módulos interactivo/rápido, las declaraciones
generadas y el código fuente del SDK. Las pruebas de humo en navegador ejercitan la ejecución sin interfaz gráfica,
la entrada interactiva, el comportamiento del bucle de eventos, la ejecución en Web Worker y la terminación
de workers. Los presupuestos de tamaño son límites de revisión de publicación, no límites de ABI.

## Paridad de exportaciones y declaraciones

La lista de exportaciones de Emscripten generada debe incluir la consulta de capacidad de hilos,
consultas de idioma y catálogo, llamadas de opciones/contexto de código fuente, creación/ejecución/destrucción
de programas compilados, ejecución interactiva de programas y comprobación de contexto.
El enlace de TypeScript debe detectar por capacidades las exportaciones aditivas de programas compilados
para que los artefactos anteriores a esa capacidad sigan siendo utilizables sin
inventar operaciones no compatibles.

Las pruebas de navegador deben cubrir matrices prestadas de archivos virtuales, reutilización y
limpieza de manejadores de programa, estado nuevo por ejecución de programa, entrada interactiva mientras un programa está
suspendido, descubrimiento y selección de idioma, ciclo de vida de punteros de resultado y la
rama de capacidad de hilos. Ninguna de estas comprobaciones altera el contrato de versión del lenguaje o del bytecode.

## Espacio de trabajo de pila interactiva

El motor interactivo asigna una pila de guardado Asyncify de 1 MiB desde el montón Wasm cuando la ejecución se suspende y la libera tras restaurar la ejecución. Esto admite esperas de entrada dentro de llamadas anidadas a métodos vinculados. La reentrada nativa profunda sigue sujeta a la pila de llamadas del host. El motor rápido no tiene espacio de trabajo Asyncify.

La pila de guardado es independiente de la pila C/C++ de 16 MiB y conserva los marcos nativos cuando los métodos vinculados vuelven a entrar en la VM. Las puertas de publicación suspenden y restauran 32 llamadas anidadas a métodos vinculados dos veces en ejecución de código fuente y de programa compilado tanto con `vm` como con `mixed`. También verifican que el núcleo rechaza 128 reentradas nativas anidadas con `diag.call_stack_overflow` antes de solicitar entrada, y después vuelve a ejecutar correctamente el mismo programa con menor anidamiento en Node y Chromium.

<!-- docs-navigation -->

---

[Documentación para desarrolladores](index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/es-ES/index.md)

Idioma: [en-US](../en-US/build-and-artifacts.md) · [de-DE](../de-DE/build-and-artifacts.md) · [es-ES](build-and-artifacts.md) · [fr-FR](../fr-FR/build-and-artifacts.md) · [it-IT](../it-IT/build-and-artifacts.md) · [ja-JP](../ja-JP/build-and-artifacts.md) · [ko-KR](../ko-KR/build-and-artifacts.md) · [pt-BR](../pt-BR/build-and-artifacts.md) · [ru-RU](../ru-RU/build-and-artifacts.md) · [zh-CN](../zh-CN/build-and-artifacts.md) · [zh-TW](../zh-TW/build-and-artifacts.md)
