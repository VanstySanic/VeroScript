# Guía de lanzamiento de Core 0.2.1

Esta guía cubre los cambios en el código fuente de Core 0.2.1 y los productos asociados. Cada producto tiene su propia versión y puede publicarse en un calendario distinto. Comprueba las [descargas](https://github.com/VanstySanic/VeroScript/releases) y el manifiesto de publicación del producto y destino que utilizas antes de actualizar. La tabla registra las versiones de productos asociadas a Core 0.2.1.

## Cambios para autores de scripts

- Los mapas y conjuntos, incluidas las variantes ordenadas y las variantes que permiten claves duplicadas, pueden usar instancias de clases de script como claves. Los alias de una misma instancia comparten clave. Las instancias distintas con campos iguales mantienen claves distintas. Se rechazan las claves nulas y de tipo interfaz. Consulta las [reglas de claves de contenedores](../../../../VeroScript/Resources/Docs/User/es-ES/language-basics/containers.md).
- `yield;`, `yield value;` y `await expression` admiten suspensión controlada por el anfitrión cuando `Session` de C++ lo habilita y la VM seleccionada lo admite. Las llamadas ordinarias de ejecución de la CLI y de Interop siguen siendo síncronas. `task.await()` sigue siendo una llamada bloqueante. Consulta las [reglas del lenguaje](../../../../VeroScript/Resources/Docs/User/es-ES/standard-library/concurrent.md#host-driven-coroutines) y el [tutorial de anfitrión C++](../../Tutorials/es-ES/standard-library/09-concurrency-and-events.md#host-driven-coroutine-example).
- `context.declarations(target, module, owner)` filtra declaraciones en procesadores de tiempo de compilación. `context.has_top_level_function(name)` comprueba si existe una función de nivel superior en el módulo actual. Consulta la [guía de extensiones del compilador](../../../../VeroScript/Resources/Docs/User/es-ES/standard-library/compiler.md).

## Antes de actualizar

1. Instala un conjunto compatible de herramientas, SDK y proveedores nativos para tu destino. Usa encabezados y bibliotecas de la misma compilación, con arquitectura y configuración de runtime de C++ compatibles.
2. Vuelve a comprobar las fuentes `.vs` y recompila cachés `.vsbc`, aplicaciones `.vsapp` y bibliotecas `.vslib` con la cadena de herramientas correspondiente. Regenera las salidas AOT que despliegues. Core y el bytecode usan `0.2.1` en esta versión. Las ABI de C de Interop y de WebAssembly permanecen ambas en `0.1.1`. Consulta [versionado y compatibilidad](../../../../VeroScript/Resources/Docs/User/es-ES/language-reference/versioning.md).

## Productos y herramientas

| Producto | Versión registrada | Qué leer |
| --- | --- | --- |
| Runtime | 0.2.1 | [Cambios en CLI, depuración y despliegue de aplicaciones](runtime-0.2.1.md) |
| Core SDK | 0.2.1 | [Inspección de declaraciones e integración de compilación](../../../../VeroScript/Resources/Docs/Releases/es-ES/0.2.1.md) |
| C++ SDK | 0.2.1 | [Corrutinas de Session, recarga y valores del anfitrión](../../../../Extensions/Language/Cpp/Resources/Docs/Releases/es-ES/0.2.1.md) |
| Interop SDK | 0.2.1 | [ABI de C, claves de objeto y propiedad de sesión](../../../../VeroScriptInterop/Resources/Docs/Releases/es-ES/0.2.1.md) |
| Bytecode VM | 0.2.1 | [Capacidad de suspensión y selección de backend](../../../../Modules/Execution/VeroScriptBytecodeVm/Resources/Docs/Releases/es-ES/0.2.1.md) |
| AsmJit | 0.2.1 | [Ejecución nativa y diagnósticos](../../../../Modules/Execution/VeroScriptAsmJit/Resources/Docs/Releases/es-ES/0.2.1.md) |
| C# SDK | 0.2.1 | [Ciclo de vida administrado, NuGet y salida AOT](../../../../Extensions/Language/CSharp/Resources/Docs/Releases/es-ES/0.2.1.md) |
| GUI | 0.2.1 | [Importaciones de marcado, reutilización de fotogramas y animación](../../../../Modules/Multimedia/VeroScriptGui/Resources/Docs/Releases/es-ES/0.2.1.md) |
| RmlUi | 0.2.1 | [Edición de texto y manejo de entrada](../../../../Modules/Multimedia/Backend/VeroScriptRmlUi/Resources/Docs/Releases/es-ES/0.2.1.md) |
| Python SDK | 0.2.1 | [Guía del SDK](../../../../Extensions/Language/Python/Resources/Docs/User/es-ES/index.md). El código fuente protege valores retenidos durante llamadas nativas y gestiona claves de objeto de forma coherente en [Python AOT](../../../../Extensions/Language/Python/Resources/Docs/User/es-ES/aot.md). |
| WebAssembly SDK | 0.2.1 | [Guía del SDK](../../../../Extensions/Platform/WebAssembly/Resources/Docs/User/es-ES/index.md). El JSON de resultado sustituye UTF-8 no válido por `U+FFFD`. Despliega cargador, Wasm, enlaces y declaraciones de la misma compilación. |
| Extensiones VS Code | 0.2.1 cada una | Depuración preparada en [VeroScript](../../../../Extensions/Editor/VSCode/VeroScriptVSCode/CHANGELOG.md#021) y tareas con rutas absolutas sin espacio de trabajo activo tanto en VeroScript como en [VeroScript GUI](../../../../Extensions/Editor/VSCode/VeroScriptGuiVSCode/CHANGELOG.md#021). |
| Complementos JetBrains | 0.2.1 cada uno | [VeroScript](../../../../Extensions/Editor/JetBrains/VeroScriptJetBrains/Resources/Docs/User/es-ES/index.md) añade modos de depuración preparada para anfitriones compatibles. [VeroScript GUI](../../../../Extensions/Editor/JetBrains/VeroScriptGuiJetBrains/Resources/Docs/User/es-ES/index.md) mejora la validación de nombres de aplicación y la navegación de diagnósticos. |
| Resources | 0.2.1 | La [guía de usuario y tutoriales](../../User/es-ES/index.md) y los ejemplos de script tienen una distribución Resources independiente para uso sin conexión. |

Consulta el índice de publicación para los productos disponibles en tu destino. Comprueba las versiones de dependencias, ABI e identidad de compilación registradas en cada paquete.

Consulta la [guía de instalación](../../../../VeroScriptInstaller/Resources/Docs/User/es-ES/index.md) para el producto que necesitas. Los módulos opcionales tienen sus propias entradas de distribución y requisitos de destino. Los adaptadores de Android e iOS están registrados en la versión `0.2.1`.

---

[Notas de la versión](index.md)

<!-- locale-navigation -->

[English](../en-US/core-0.2.1.md) · [Deutsch](../de-DE/core-0.2.1.md) · **Español** · [Français](../fr-FR/core-0.2.1.md) · [Italiano](../it-IT/core-0.2.1.md) · [日本語](../ja-JP/core-0.2.1.md) · [한국어](../ko-KR/core-0.2.1.md) · [Português](../pt-BR/core-0.2.1.md) · [Русский](../ru-RU/core-0.2.1.md) · [简体中文](../zh-CN/core-0.2.1.md) · [繁體中文](../zh-TW/core-0.2.1.md)
