# VeroScript

<!-- locale-navigation -->

[English](../../../README.md) · [Deutsch](README.de-DE.md) · **Español** · [Français](README.fr-FR.md) · [Italiano](README.it-IT.md) · [日本語](README.ja-JP.md) · [한국어](README.ko-KR.md) · [Português](README.pt-BR.md) · [Русский](README.ru-RU.md) · [简体中文](README.zh-CN.md) · [繁體中文](README.zh-TW.md)

VeroScript es un lenguaje de scripting multiplataforma e integrable con compilador, biblioteca estándar, máquina virtual de bytecode independiente, JIT nativo opcional y herramientas de línea de comandos. Ofrece integración en C++, una ABI de procesos en C11, SDK para Python, C# y Java de escritorio, integraciones multilenguaje de escritorio y móvil, y un SDK para WebAssembly.

[Sitio web](https://veroscript.org/) · [Código fuente](https://github.com/VanstySanic/VeroScript)

<a id="releases"></a>

## Inicio rápido

VeroScript se encuentra en una fase temprana de desarrollo. Las nuevas versiones pueden introducir cambios incompatibles. Antes de actualizar, consulta las [notas de la versión](../Releases/es-ES/index.md) para conocer los cambios de compatibilidad y los pasos de migración necesarios.

1. Consulta las [descargas del Runtime](https://github.com/VanstySanic/VeroScript/releases) para tu sistema operativo y arquitectura de CPU. Si no hay ningún paquete adecuado disponible, consulta la [guía de compilación desde el código fuente](../../../VeroScriptInstaller/Resources/Docs/Developer/es-ES/build-and-bundle.md).
2. [Instala o extrae el Runtime](../../../VeroScriptInstaller/Resources/Docs/User/es-ES/index.md) y asegúrate de que `veroscript` esté disponible en `PATH`.
3. [Ejecuta tu primer script](../Tutorials/es-ES/getting-started/01-first-script.md) y comprueba que aparezca `Hello, World!` en el terminal.

## Plataformas

| Despliegue | Configuraciones objetivo |
| --- | --- |
| Runtime de escritorio y SDK principales | Windows (x86, x64, ARM64); Linux (x64, ARM64); macOS (x64, ARM64) |
| SDK y adaptadores de lenguajes anfitriones | C++, C (Interop), Python, C#, Java (JVM de escritorio), además de [JavaScript, TypeScript, Lua, Rust y Visual Basic](../User/es-ES/toolchain/source-adapters.md) |
| Integración móvil | Adaptadores nativos para Android e iOS, además de integración móvil para C#, Visual Basic, Python, JavaScript/TypeScript (React Native), Lua y Rust (experimental) |
| Navegadores y anfitriones WebAssembly | SDK de WebAssembly |

La disponibilidad de paquetes y el estado de validación varían según el producto y la versión. Consulta la [visión general de plataformas](../Overview/es-ES/index.md#cross-platform-deployment) para ver las guías, dependencias y capacidades de los backends correspondientes.

## Documentación

[Visión general](../Overview/es-ES/index.md) · [Guía de usuario](../User/es-ES/index.md) · [Tutoriales](../Tutorials/es-ES/index.md) · [Ejemplos](../../../VeroScript/Resources/Scripts/examples/README.md) · [Guía de desarrollo](../Developer/es-ES/index.md) · [Índice de documentación](../README.md) · [Notas de la versión](../Releases/es-ES/index.md) · [VeroScript 0.7.1](../Releases/es-ES/0.7.1.md)

## Repositorio

El runtime, las herramientas, los servicios opcionales y las integraciones de lenguajes, plataformas y editores se mantienen conjuntamente. Cada módulo de uso independiente dispone de su propio README en el código fuente; las guías detalladas se mantienen en el directorio `Resources/Docs` del módulo correspondiente.

[Estructura del código fuente](../source-layout.md) · [Normas de contribución](../Standards/es-ES/README.md) · [Mantenimiento de versiones](../../../VeroScriptInstaller/Resources/Docs/Developer/es-ES/release-validation.md#release-source-preparation)

## Enfoque de desarrollo

La gran mayoría del código de este proyecto se ha desarrollado con asistencia de IA. La persona responsable del mantenimiento se encarga de la gestión del proyecto, el seguimiento de incidencias y las decisiones de publicación.

VeroScript también aspira a ser un lenguaje de scripting adecuado para la autoría asistida por IA y la iteración rápida, y fomenta la experimentación con el vibe coding.

## Licencia

El código propio de VeroScript se publica bajo la [Licencia MIT](../../../LICENSE). Se permite el uso comercial, la modificación y la redistribución. Las copias o partes sustanciales del software, incluidas las distribuciones binarias, deben conservar el aviso de derechos de autor y el texto de la licencia. El código fuente modificado no requiere una etiqueta de cambios independiente.

Los paquetes de distribución incluyen el aviso completo en `LICENSE`. Una aplicación de un solo archivo puede incrustar el aviso y mostrarlo mediante una vista o un comando de licencia; un identificador SPDX o un enlace web por sí solos no sustituyen el aviso.

Los componentes de terceros conservan sus propias licencias. Consulta los [avisos de terceros](../../Licenses/README.md).
