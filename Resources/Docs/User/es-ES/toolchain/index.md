# Cadena de herramientas

La cadena de herramientas de VeroScript abarca la comprobación y ejecución de scripts, la creación de paquetes, la depuración, la generación AOT, los catálogos de enlaces, la integración con anfitriones y los SDK para navegadores y anfitriones multilenguaje.

## Mapa de documentación

- [Índice de ejemplos](../../../../../VeroScript/Resources/Docs/User/es-ES/examples.md): ejemplos ejecutables organizados por lenguaje, biblioteca estándar y cadena de herramientas.
- [SDK de C++](../../../../../Extensions/Language/Cpp/Resources/Docs/User/es-ES/index.md): integración nativa, enlaces del anfitrión, AOT, frontend C++, BindGen y Transpiler.
- [Herramienta de línea de comandos](../../../../../VeroScriptCli/Resources/Docs/User/es-ES/index.md): ejecución, comprobación, rutas de importación, macros, backends y variables de entorno.
- [Paquetes y distribución](../../../../../VeroScriptCli/Resources/Docs/User/es-ES/packages.md): `.vsapp`, `.vslib`, versiones de paquetes, inspección y reglas de distribución.
- [Depuración](../../../../../VeroScriptTooling/Resources/Docs/User/es-ES/debugging.md): DAP por entrada/salida estándar, depuración TCP y sesiones en editores.
- [Módulo Tooling](../../../../../VeroScriptTooling/Resources/Docs/User/es-ES/index.md): analizador, formateador, servidor de lenguaje, consultas de espacio de trabajo y transporte de depuración.
- [Protocolo de servidor de lenguaje (LSP)](../../../../../VeroScriptTooling/Resources/Docs/User/es-ES/lsp.md): transporte, ciclo de vida, capacidades, sincronización, configuración y localización.
- [SDK WebAssembly/WASM](../../../../../Extensions/Platform/WebAssembly/Resources/Docs/User/es-ES/index.md): envoltorio TypeScript, detección de catálogos de idioma, archivos virtuales, ABI de C y límites del navegador.
- [SDK de Python](../../../../../Extensions/Language/Python/Resources/Docs/User/es-ES/index.md): sesión CPython, valores, enlaces del anfitrión, paquetes, reflexión y límites de localización.
- [SDK de C#](../../../../../Extensions/Language/CSharp/Resources/Docs/User/es-ES/index.md): sesión administrada .NET, valores, enlaces del anfitrión, paquetes, reflexión y reglas de propiedad.
- [SDK de Java](../../../../../Extensions/Language/Java/Resources/Docs/User/es-ES/index.md): sesión JNI para JVM de escritorio (JDK 17+), valores, enlaces del anfitrión, paquetes, reflexión y herramientas fuente de Java.
- [Adaptadores de lenguajes](source-adapters.md): adaptadores de anfitrión de escritorio y móvil y herramientas fuente para JavaScript, TypeScript, Lua, Rust y Visual Basic.
- [SDK de Interop](../../../../../VeroScriptInterop/Resources/Docs/User/es-ES/index.md): sesiones entre lenguajes, identificadores de valor, enlaces, paquetes, callbacks y reglas de hilos.
- Integración móvil: sesiones y ejecutores nativos de [Mobile](../../../../../Extensions/Platform/Mobile/VeroScriptMobile/Resources/Docs/User/es-ES/index.md), [Android](../../../../../Extensions/Platform/Mobile/VeroScriptAndroid/Resources/Docs/User/es-ES/index.md) e [iOS](../../../../../Extensions/Platform/Mobile/VeroScriptIOS/Resources/Docs/User/es-ES/index.md).
- Motores de ejecución: backends de tiempo de ejecución [Bytecode VM](../../../../../Modules/Execution/VeroScriptBytecodeVm/Resources/Docs/User/es-ES/index.md) y [AsmJit](../../../../../Modules/Execution/VeroScriptAsmJit/Resources/Docs/User/es-ES/index.md).
- Empaquetado y aplicaciones: [Application](../../../../../VeroScriptApplication/Resources/Docs/User/es-ES/index.md), [Build](../../../../../VeroScriptBuild/Resources/Docs/User/es-ES/index.md), [PackageManager](../../../../../VeroScriptPackageManager/Resources/Docs/User/es-ES/index.md) e [Installer](../../../../../VeroScriptInstaller/Resources/Docs/User/es-ES/index.md).
- [Localización de diagnósticos](../../../../../VeroScript/Resources/Docs/User/es-ES/localization.md): directorios dinámicos de cultura, coincidencia BCP 47, catálogos personalizados, límites de SDK y comportamiento de respaldo.

Mantén compatibles las versiones de las herramientas y del lenguaje. Usa `veroscript --version` para inspeccionar la versión instalada; selecciona el idioma de los diagnósticos con `--lang` o `VERO_LANG`.

<!-- docs-navigation -->

---

[Documentación de usuario](../index.md) · [VeroScript](../index.md)

Idioma: [en-US](../../en-US/toolchain/index.md) · [de-DE](../../de-DE/toolchain/index.md) · [es-ES](index.md) · [fr-FR](../../fr-FR/toolchain/index.md) · [it-IT](../../it-IT/toolchain/index.md) · [ja-JP](../../ja-JP/toolchain/index.md) · [ko-KR](../../ko-KR/toolchain/index.md) · [pt-BR](../../pt-BR/toolchain/index.md) · [ru-RU](../../ru-RU/toolchain/index.md) · [zh-CN](../../zh-CN/toolchain/index.md) · [zh-TW](../../zh-TW/toolchain/index.md)
