# Mantenimiento de adaptadores de lenguajes fuente

Usa estas entradas para compilaciones desde `Extensions/Language`. Mantén la [guía de consumo](../../User/es-ES/toolchain/source-adapters.md) alineada con el paquete exportado y las interfaces CLI. El registro de productos es independiente de las versiones del proyecto fuente y de los paquetes de ecosistema.

<a id="javascript"></a>

## JavaScript

Configura [el complemento](../../../../Extensions/Language/JavaScript/VeroScriptJavaScript/CMakeLists.txt) con CMake 3.25 o posterior, C++17, un Interop SDK coincidente y `VEROSCRIPT_NODE_INCLUDE_DIR` apuntando a los encabezados de Node.js. Windows también necesita la biblioteca de importación en `VEROSCRIPT_NODE_LIBRARY` para la arquitectura Node de destino. El complemento comprueba la ABI de Interop y la versión mínima de runtime al cargarse. Compila el compilador AOT anfitrión desde el proyecto hermano [VeroScriptJavaScriptAot](../../../../Extensions/Language/JavaScript/VeroScriptJavaScriptAot/CMakeLists.txt) contra Core. Selecciónalo con `VEROSCRIPT_JAVASCRIPT_AOT_COMPILER` para incluirlo con el complemento.

Para compilaciones móviles de React Native 0.76+ (`veroscript-react-native`, compartido por JavaScript y TypeScript en Android API 26+ `arm64-v8a` / `x86_64` con alineación de página de 16 KiB e iOS 15.1+ dispositivo `arm64` / simulador `arm64` y `x86_64`), compila y verifica el Turbo Native Module (JSI) en C++ puro en [VeroScriptJavaScriptMobile](../../../../Extensions/Language/JavaScript/VeroScriptJavaScriptMobile/README.md) contra el Interop SDK móvil coincidente y el backend Bytecode VM.

<a id="typescript"></a>

## TypeScript

El [manifiesto de paquete](../../../../Extensions/Language/TypeScript/package.json) define las exportaciones independientes de anfitrión, frontend, transpilación, generación de enlaces y AOT. Su dependencia declarada de TypeScript gestiona las herramientas de código fuente. La importación del anfitrión nativo comprueba tanto la versión como las capacidades del SDK de JavaScript. Compila el [generador AOT](../../../../Extensions/Language/TypeScript/VeroScriptTypeScriptAot/CMakeLists.txt) en el anfitrión con CMake 3.25 o posterior, C++17 y Core SDK 0.7.1 o posterior. El código fuente AOT está en el directorio `Private` del generador.

<a id="lua"></a>

## Lua

Configura [VeroScriptLua](../../../../Extensions/Language/Lua/VeroScriptLua/CMakeLists.txt) con CMake 3.25 o posterior, C++17, archivos de desarrollo de PUC Lua 5.4 y el Interop SDK coincidente en `CMAKE_PREFIX_PATH`. En Windows, configura `VEROSCRIPT_LUA_SOURCE_DIR` apuntando al directorio `src` de PUC Lua 5.4 para compilar e instalar conjuntamente un intérprete coincidente y la DLL de Lua en el componente `VeroScriptLua`. Conserva la disposición pública `vs-lua.lua` y `veroscript_tools` al instalar las herramientas de código fuente y el asistente CMake de AOT.

El componente instala el aviso de licencia de Lua en `share/licenses/VeroScriptLua`.

Para compilaciones móviles en Android (API 26+, `arm64-v8a` / `x86_64`) e iOS (15.0+, `arm64` / simulador `arm64` y `x86_64`), configura `VeroScriptLua` con `-DVEROSCRIPT_LUA_STATIC=ON`, `-DVEROSCRIPT_LUA_SOURCE_DIR=<lua-5.4-src>` (o una biblioteca Lua 5.4 coincidente para el destino) y `-DCMAKE_PREFIX_PATH=<VeroScriptInteropMobileSDK>`. Verifica la integración estática móvil y la alineación de página ELF de 16 KiB en Android (`-Wl,-z,max-page-size=16384`) con `Extensions/Language/Lua/Resources/Examples/MobileEmbedding`.

<a id="rust"></a>

## Rust

El [espacio de trabajo Cargo](../../../../Extensions/Language/Rust/Cargo.toml) usa edición 2024 y Rust 1.85 o posterior. Su entrada CMake requiere CMake 3.26 o posterior y un Interop SDK compartido. Usa `cargo build -p veroscript-rust-tools` para las herramientas de código fuente independientes. El [proyecto AOT](../../../../Extensions/Language/Rust/VeroScriptRustAot/CMakeLists.txt) anfitrión usa `VEROSCRIPT_RUST_BUILD_AOT_GENERATOR=ON`. Para configuración independiente, proporciona `VeroScript_DIR`, `VEROSCRIPT_RUST_CPP_AOT_LIBRARY` y `VEROSCRIPT_RUST_CPP_AOT_INCLUDE_DIR` de las compilaciones anfitrionas coincidentes. Instala el componente `VeroScriptRustAot`. Compila el código generado con el asistente CMake instalado `veroscript_add_rust_aot_archive` y haz coincidir el destino Interop de despliegue, compilador, estándar C++, biblioteca de tiempo de ejecución e identidad de compilación.

Establece `VEROSCRIPT_RUST_TEST_CLI`, `VEROSCRIPT_RUST_STDLIB`, `VEROSCRIPT_RUST_TEST_VM` y `VEROSCRIPT_RUST_TEST_JIT` para ejercitar las rutas de integración opcionales correspondientes.

Para compilaciones móviles en Android (`aarch64-linux-android`, `x86_64-linux-android`) e iOS (`aarch64-apple-ios`, `aarch64-apple-ios-sim`, `x86_64-apple-ios`), establece `VEROSCRIPT_MOBILE_SDK_DIR` en el Interop SDK móvil extraído para que `veroscript-sys` valide los metadatos de segmentos y enlace el cierre estático (`VeroScriptInterop`, `VeroScriptCpp`, `VeroScriptBytecodeVm`, `VeroScript`) más el runtime C++ de destino (`c++_shared` en Android con `-Wl,-z,max-page-size=16384`, `c++` en iOS). Verifica el enlace móvil con `Extensions/Language/Rust/Resources/Examples/MobileEmbedding`.

<a id="visual-basic"></a>

## Visual Basic

Usa la [solución](../../../../Extensions/Language/VisualBasic/VeroScript.VisualBasic.slnx) y un SDK de .NET con los paquetes de destino requeridos. Los proyectos de escritorio apuntan a `net8.0` y `net9.0`. El proyecto de comandos apunta a `net8.0`. Configura `VeroScriptSourceRoot` para referencias de proyecto a C# dentro del mismo árbol; en caso contrario, restaura los paquetes C# coincidentes seleccionados por `VeroScriptSdkVersion`. `VeroScriptIncludeMobile=true` añade los destinos móviles de .NET 10 al proyecto anfitrión. Esos destinos requieren cargas de trabajo instaladas y entradas nativas de C# coincidentes. Reutiliza el ejemplo de integración desde código fuente y `Tests/Aot/VerifyHostFrameworks.ps1` al cambiar dependencias del anfitrión o la selección de marco de destino generado.

<a id="java"></a>

## Java

Configura [VeroScriptJava](../../../../Extensions/Language/Java/CMakeLists.txt) con CMake 3.25 o posterior, C++17, JDK 17+ (`--release 17`) y los destinos Core e Interop (`0x00000102`) coincidentes. Ejecuta los destinos de prueba JNI y AOT con `-Xcheck:jni`. `Java` está registrado como el 40.º producto en `LANGUAGE_DISTRIBUTIONS` y excluido de móvil en `MOBILE_EXCLUSIONS`. Consulta [Mantenimiento de VeroScript Java](../../../../Extensions/Language/Java/Resources/Docs/Developer/es-ES/index.md).

<!-- docs-navigation -->

---

[en-US](../en-US/source-adapters.md) · [de-DE](../de-DE/source-adapters.md) · [es-ES](source-adapters.md) · [fr-FR](../fr-FR/source-adapters.md) · [it-IT](../it-IT/source-adapters.md) · [ja-JP](../ja-JP/source-adapters.md) · [ko-KR](../ko-KR/source-adapters.md) · [pt-BR](../pt-BR/source-adapters.md) · [ru-RU](../ru-RU/source-adapters.md) · [zh-CN](../zh-CN/source-adapters.md) · [zh-TW](../zh-TW/source-adapters.md)
