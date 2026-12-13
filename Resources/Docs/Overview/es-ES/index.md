# Visión general integrada de VeroScript

[Código fuente en GitHub](https://github.com/VanstySanic/VeroScript)

Esta visión general conecta el lenguaje, las herramientas, los SDK de lenguajes anfitriones y las guías de mantenimiento por tarea. Sigue las referencias de cada módulo para ver semántica detallada, API y límites; aquí se mantienen las relaciones entre módulos y las rutas de lectura.

<a id="cross-platform-deployment"></a>

## Despliegue multiplataforma

| Despliegue | Configuraciones objetivo | Guía |
| --- | --- | --- |
| Runtime y SDK de escritorio | Windows (x86, x64, ARM64); Linux (x64, ARM64); macOS (x64, ARM64) | [Instalación y distribución](../../../../VeroScriptInstaller/Resources/Docs/User/es-ES/index.md) |
| Integración móvil | Adaptadores nativos Android e iOS, además de integración móvil para C#, Visual Basic, Python, JavaScript/TypeScript, Lua y Rust (experimental) | [SDK móvil](../../../../Extensions/Platform/Mobile/VeroScriptMobile/Resources/Docs/User/es-ES/index.md) |
| Navegador / WebAssembly | WebAssembly | [SDK de WebAssembly](../../../../Extensions/Platform/WebAssembly/Resources/Docs/User/es-ES/index.md) |

Elige un paquete de publicación para tu sistema operativo y arquitectura de CPU. La disponibilidad de paquetes y el estado de validación varían según el producto y la versión; consulta las notas de cada plataforma para ver dependencias, backends disponibles y requisitos de despliegue.

## Elige una ruta de lectura

| Objetivo | Comienza aquí | Continúa con |
| --- | --- | --- |
| Escribir y ejecutar scripts | [Introducción](../../../../VeroScript/Resources/Docs/User/es-ES/introduction.md) → [Fundamentos del lenguaje](../../../../VeroScript/Resources/Docs/User/es-ES/language-basics/index.md) | [CLI](../../../../VeroScriptCli/Resources/Docs/User/es-ES/index.md), [Biblioteca estándar](../../../../VeroScript/Resources/Docs/User/es-ES/standard-library/index.md), [Índice de ejemplos](../../../../VeroScript/Resources/Docs/User/es-ES/examples.md) |
| Instalar, actualizar o distribuir | [Instalación y distribución](../../../../VeroScriptInstaller/Resources/Docs/User/es-ES/index.md) | [Paquetes](../../../../VeroScriptCli/Resources/Docs/User/es-ES/packages.md), [Referencia de la CLI](../../../../VeroScriptCli/Resources/Docs/User/es-ES/index.md) |
| Integrar scripts en un anfitrión | Selecciona un SDK más abajo | [Límites de Interop](../../../../VeroScriptInterop/Resources/Docs/User/es-ES/index.md), [Cadena de herramientas e integración](../../User/es-ES/toolchain/index.md) |
| Editar, diagnosticar y depurar | [Referencia de la CLI](../../../../VeroScriptCli/Resources/Docs/User/es-ES/index.md) | [LSP](../../../../VeroScriptTooling/Resources/Docs/User/es-ES/lsp.md), [Depuración](../../../../VeroScriptTooling/Resources/Docs/User/es-ES/debugging.md), [Localización de diagnósticos](../../../../VeroScript/Resources/Docs/User/es-ES/localization.md) |
| Desarrollar o mantener la implementación | [Ruta de lectura para desarrolladores](#developer-reading-path) | [Todas las guías de desarrollo](../../Developer/es-ES/index.md) |

Confirma los componentes y versiones instalados antes de elegir un backend de ejecución, enlaces del anfitrión o configuración de paquetes. Los comandos y ejemplos de SDK requieren los componentes correspondientes; la documentación de referencia no sustituye las comprobaciones de compilación y aceptación en tiempo de ejecución.

## Selecciona un SDK de anfitrión

| Anfitrión | Referencia de usuario | Entrada de mantenimiento |
| --- | --- | --- |
| C++ nativo | [SDK de C++](../../../../Extensions/Language/Cpp/Resources/Docs/User/es-ES/index.md) | [Módulos C++](../../../../Extensions/Language/Cpp/Resources/Docs/Developer/es-ES/index.md) |
| ABI de C o anfitrión personalizado | [SDK de Interop](../../../../VeroScriptInterop/Resources/Docs/User/es-ES/index.md) | [ABI y ciclo de vida](../../../../VeroScriptInterop/Resources/Docs/Developer/es-ES/abi-and-lifetime.md) |
| CPython | [SDK de Python](../../../../Extensions/Language/Python/Resources/Docs/User/es-ES/index.md) | [Módulos Python](../../../../Extensions/Language/Python/Resources/Docs/Developer/es-ES/index.md) |
| .NET / C# | [SDK de C#](../../../../Extensions/Language/CSharp/Resources/Docs/User/es-ES/index.md) | [Módulos C#](../../../../Extensions/Language/CSharp/Resources/Docs/Developer/es-ES/index.md) |
| JVM de escritorio / Java | [SDK de Java](../../../../Extensions/Language/Java/Resources/Docs/User/es-ES/index.md) | [Módulo Java](../../../../Extensions/Language/Java/Resources/Docs/Developer/es-ES/index.md) |
| JavaScript / TypeScript (Node.js y React Native) | [Adaptadores de lenguajes — JavaScript / TypeScript](../../User/es-ES/toolchain/source-adapters.md#javascript) | [Mantenimiento de adaptadores](../../Developer/es-ES/source-adapters.md#javascript) |
| Lua 5.4 (Escritorio y móvil) | [Adaptadores de lenguajes — Lua](../../User/es-ES/toolchain/source-adapters.md#lua) | [Mantenimiento de adaptadores](../../Developer/es-ES/source-adapters.md#lua) |
| Rust (Escritorio y móvil) | [Adaptadores de lenguajes — Rust](../../User/es-ES/toolchain/source-adapters.md#rust) | [Mantenimiento de adaptadores](../../Developer/es-ES/source-adapters.md#rust) |
| Visual Basic (.NET escritorio y móvil) | [Adaptadores de lenguajes — Visual Basic](../../User/es-ES/toolchain/source-adapters.md#visual-basic) | [Mantenimiento de adaptadores](../../Developer/es-ES/source-adapters.md#visual-basic) |
| Android e iOS (Móvil nativo) | [SDK móvil](../../../../Extensions/Platform/Mobile/VeroScriptMobile/Resources/Docs/User/es-ES/index.md) | [Módulo móvil](../../../../Extensions/Platform/Mobile/VeroScriptMobile/Resources/Docs/Developer/es-ES/index.md) |
| Navegador / WebAssembly | [SDK de WebAssembly](../../../../Extensions/Platform/WebAssembly/Resources/Docs/User/es-ES/index.md) | [Módulo WebAssembly](../../../../Extensions/Platform/WebAssembly/Resources/Docs/Developer/es-ES/index.md) |

Consulta el contrato del SDK elegido para valores, identificadores, callbacks, hilos y liberación de recursos. Los subconjuntos de código fuente admitidos, las restricciones AOT y los entornos objetivo están definidos en la documentación de cada módulo; el nombre de un lenguaje por sí solo no establece compatibilidad.

<a id="developer-reading-path"></a>

## Ruta de lectura para desarrolladores

1. Lee [Arquitectura y canalización de Core](../../../../VeroScript/Resources/Docs/Developer/es-ES/architecture-and-pipeline.md) y [Ejecución y estado](../../../../VeroScript/Resources/Docs/Developer/es-ES/execution-and-state.md) para conocer los límites de compilación, ejecución y estado; continúa con [JIT y concurrencia](../../../../VeroScript/Resources/Docs/Developer/es-ES/jit-and-concurrency.md) si trabajas en backends o concurrencia.
2. Sigue los límites de anfitrión a través de [Interop](../../../../VeroScriptInterop/Resources/Docs/Developer/es-ES/index.md), [Sesiones C++](../../../../Extensions/Language/Cpp/Resources/Docs/Developer/es-ES/session.md) y las guías de adaptadores de lenguaje correspondientes.
3. Sigue los límites de herramientas a través de [CLI](../../../../VeroScriptCli/Resources/Docs/Developer/es-ES/index.md) y [Protocolos de Tooling](../../../../VeroScriptTooling/Resources/Docs/Developer/es-ES/architecture-and-protocols.md).
4. Antes de publicar, revisa [Compilación y recursos](../../../../VeroScript/Resources/Docs/Developer/es-ES/build-and-assets.md), [Compilación y empaquetado del instalador](../../../../VeroScriptInstaller/Resources/Docs/Developer/es-ES/build-and-bundle.md) y [Procedimiento de validación de publicación](../../../../VeroScriptInstaller/Resources/Docs/Developer/es-ES/release-validation.md).

Los resultados de validación anteriores solo se aplican a su código fuente, artefactos y entornos registrados. Sigue el [Procedimiento de validación de publicación](../../../../VeroScriptInstaller/Resources/Docs/Developer/es-ES/release-validation.md) para compilaciones de producto, comprobaciones de integridad y registros de aceptación en tiempo de ejecución; conserva las evidencias en directorios de salida ignorados.

## Documentación y publicación

Usa la [entrada de usuario](../../User/es-ES/index.md) para el mapa completo de módulos. La propiedad de la documentación, el mantenimiento localizado, los comandos de validación y el empaquetado `All`/`User` se mantienen en la [guía de mantenimiento de la documentación](../../Developer/es-ES/index.md).

Los enlaces y anclas de los documentos publicados funcionan sin conexión; las referencias al código fuente y sitios externos requieren conexión a la red. Usa la colección `User` para guías de uso y tutoriales, y `All` para guías de mantenimiento y normas. Ninguna colección incluye `History`.

[Documentación de usuario](../../User/es-ES/index.md) · [Documentación de desarrollo](../../Developer/es-ES/index.md)

<!-- locale-navigation -->

Idioma: [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
