# Adaptadores de lenguajes

Usa la colección de publicación de tu versión de VeroScript para elegir las descargas correspondientes a tu sistema operativo y arquitectura anfitriones. Para la integración nativa, obtén el [SDK de Interop](../../../../../VeroScriptInterop/Resources/Docs/User/es-ES/index.md) y el [Bytecode VM](../../../../../Modules/Execution/VeroScriptBytecodeVm/Resources/Docs/User/es-ES/index.md) correspondientes según requiera el adaptador. El [SDK de WebAssembly](../../../../../Extensions/Platform/WebAssembly/Resources/Docs/User/es-ES/index.md) está disponible por separado.

<a id="javascript"></a>

## JavaScript

Usa Node.js 18 o posterior. Elige el archivo tar de npm `veroscript` para tu proceso de Node.js e instala el archivo descargado con `npm install`. El paquete incluye el complemento Node-API 8 y la biblioteca nativa de Interop correspondiente. Importa `veroscript` para usar `Session`, incluidos `loadSource`, `run` y `close`.

Usa la entrada `veroscript/tools` o `veroscript-js` para análisis, transpilación y generación de enlaces. Estas tres herramientas utilizan TypeScript 5.9.x como analizador. Para AOT, usa el compilador anfitrión `veroscript-js-aot` o pasa su ruta a `veroscript-js aot` mediante `--compiler`.

El comando `veroscript-js transpile` valida su salida con el SDK nativo de forma predeterminada. Usa `--no-check` para la conversión de código fuente únicamente. `bindgen --catalog` también necesita el SDK nativo.

Para integración móvil en Android (API 26+, `arm64-v8a` / `x86_64`, alineación de página de 16 KiB) e iOS (15.1+, dispositivo `arm64` y simulador `arm64` / `x86_64`), instala el archivo tar compartido `veroscript-react-native` (`VeroScriptJavaScriptMobile`) de Turbo Native Module (JSI) para React Native 0.76+ con el backend Bytecode VM. El paquete incluye `dist/index.cjs`, `dist/index.mjs` y las declaraciones TypeScript `dist/index.d.ts`, preserva la ida y vuelta de `bytes` (`Uint8Array`) frente a `string` (incluidos bytes NUL/altos y texto similar a Base64) y limpia las sesiones nativas al invalidar o recargar la instancia de React Native (`SDK-01`). En Android, apunta la propiedad de Gradle `veroscriptInteropSdkDir` o la variable de entorno `VEROSCRIPT_MOBILE_SDK_DIR` al Interop SDK móvil coincidente; en iOS, registra y enlaza contra el Interop SDK móvil coincidente mediante `VeroScriptReactNative.podspec`. Los destinos móviles siguen siendo experimentales; verifica en simuladores/emuladores y dispositivos físicos.

<a id="typescript"></a>

## TypeScript

Usa Node.js 18.3 o posterior. Instala el archivo tar portátil de npm `veroscript-typescript`. Para integración de escritorio, instala también el archivo tar nativo `veroscript` coincidente para la misma versión y anfitrión. Para integración móvil en Android e iOS, usa las declaraciones TypeScript incluidas directamente dentro de `veroscript-react-native` (`dist/index.d.ts`); las herramientas Node de escritorio `veroscript-typescript` siguen siendo un paquete opcional del lado anfitrión. Las entradas de frontend, transpilador y generador de enlaces funcionan con independencia del runtime nativo. Usa resolución de módulos `NodeNext` para proyectos Node.js.

`vs-typescript aot` recibe una entrada `.vs` y un ejecutable anfitrión `VeroScriptTypeScriptAot` pasado con `--generator`. Usa el archivo TypeScript Tools coincidente cuando figure para tu anfitrión.

Las declaraciones del anfitrión usan sintaxis de TypeScript 5.0.

<a id="lua"></a>

## Lua

Extrae el archivo del SDK de Lua para tu anfitrión y usa PUC Lua 5.4 con enteros con signo de 64 bits y números de doble precisión. Añade su ruta `share/lua/5.4/?.lua` a `LUA_PATH` y su patrón de módulo nativo (como `lib/lua/5.4/?.dll` o `lib/lua/5.4/?.so`) a `LUA_CPATH`, y después carga `require("veroscript")`. En Windows, usa `bin/VeroScriptLuaInterpreter.exe` del SDK para que el intérprete y el módulo utilicen la misma DLL de Lua.

Para integración móvil en Android (API 26+, `arm64-v8a` / `x86_64`, alineación de página ELF de 16 KiB mediante `-Wl,-z,max-page-size=16384`) e iOS (15.0+, dispositivo `arm64` y simulador `arm64` / `x86_64`), consume el archivo `VeroScriptLuaMobileSDK` de la plataforma registrada mediante `find_package(VeroScriptLua CONFIG REQUIRED)` (compatible tanto con Lua 5.4 integrado como con instalaciones externas reubicables de PUC Lua 5.4, `SDK-03`), enlaza `VeroScript::VeroScriptLua` y registra el módulo en cada `lua_State*` mediante `luaL_requiref(L, "veroscript", luaopen_veroscript, 0)` o `veroscript_lua_register_module(L, stdlib_dir, localization_dir)`. La compilación desde el código fuente (`-DVEROSCRIPT_LUA_STATIC=ON`) se cubre en la guía de desarrollo.

Ejecuta `lua "<sdk>/share/lua/5.4/vs-lua.lua"` con `check`, `transpile` o `bindgen` para código fuente Lua. Estas herramientas usan Lua 5.4. El asistente CMake de AOT necesita además una CLI de VeroScript coincidente, y la salida nativa requiere un compilador de C++.

<a id="rust"></a>

## Rust

Usa Rust 1.85 o posterior. Extrae el SDK portátil de Cargo y utiliza `VeroScriptRust` como dependencia de ruta. Añade el Interop SDK nativo coincidente y establece `VEROSCRIPT_INTEROP_LIB_DIR` apuntando a su directorio de bibliotecas. Un `VEROSCRIPT_INTEROP_STATIC_ARCHIVE` explícito selecciona un archivo estático concreto. Los archivos `.crate` individuales usan el formato de archivo de registro de Cargo.

Para integración móvil en Android (`aarch64-linux-android` / `arm64-v8a`, `x86_64-linux-android` / `x86_64`, API 26+) e iOS (`aarch64-apple-ios`, `aarch64-apple-ios-sim`, `x86_64-apple-ios`, iOS 15.0+) con el backend Bytecode VM, establece `VEROSCRIPT_MOBILE_SDK_DIR` en el directorio del Interop SDK móvil extraído. `veroscript-sys` selecciona el segmento coincidente y enlaza el cierre estático (`VeroScriptInterop`, `VeroScriptCpp`, `VeroScriptBytecodeVm`, `VeroScript`) junto con el runtime C++ de destino (`c++_shared` en Android, `c++` en iOS). En Android, empaqueta la biblioteca `libc++_shared.so` correspondiente, pasa `-Wl,-z,max-page-size=16384` y mantén la alineación ELF/ZIP de 16 KiB. El crate de ejemplo `MobileEmbedding` reside en el árbol fuente en `Extensions/Language/Rust/Resources/Examples/MobileEmbedding/Cargo.toml` (no dentro del archivo de publicación portátil `.crate`).

Desde el espacio de trabajo Cargo extraído, ejecuta `cargo --config .cargo/config.toml install --offline --locked --path VeroScriptRustTools` para instalar `veroscript-rust`. Puede inspeccionar código Rust, generar enlaces o transpilar código Rust admitido. El comando `aot` necesita además un `--generator` anfitrión y un `--target` de despliegue.

<a id="visual-basic"></a>

## Visual Basic

Añade `VeroScript.VisualBasic` de los paquetes NuGet de publicación junto con el paquete unificado de 4 TFM `VeroScript.CSharp` coincidente (`net8.0`, `net9.0`, `net10.0-android`, `net10.0-ios`) en el origen de paquetes. La biblioteca empaquetada apunta tanto a escritorio (`.NET 8` y `.NET 9`) como a móvil (`net10.0-android` para Android API 26+ `arm64-v8a` / `x86_64` y `net10.0-ios` para iOS 15.0+ dispositivo `arm64` y simulador) con ABI de Interop `0x00000102`; consulta el proyecto de ejemplo `MobileLibrary` en `Extensions/Language/VisualBasic/Resources/Examples/MobileLibrary/MobileLibrary.vbproj`. En escritorio, usa el Interop SDK nativo coincidente y establece `VEROSCRIPT_INTEROP_LIBRARY` con su ruta absoluta de biblioteca si es necesario. El ejemplo de integración desde código fuente acepta una biblioteca VM compatible como primer argumento.

Instala el paquete NuGet `VeroScript.VisualBasicTools` como herramienta .NET para obtener `vs-vb`, con `analyze`, `bind`, `transpile` y `aot`. AOT necesita el ejecutable Runtime coincidente mediante `--runtime`. El proyecto generado apunta por defecto a `net8.0`. Usa `--target-framework` si los proyectos anfitriones requieren otro marco compatible.

<a id="java"></a>

## Java

Usa JDK 17 o posterior (`--release 17`). Extrae el archivo del SDK de Java de escritorio para tu anfitrión (`win-x64`, `win-x86`, `win-arm64`, `linux-x64`, `linux-arm64`, `macos-x64`, `macos-arm64`) y despliega el JAR común junto con el JAR clasificador nativo coincidente (o las bibliotecas nativas explícitas de Interop `0x00000102` y Bytecode VM). El archivo complementario `VeroScriptJavaTools` proporciona el frontend, BindGen, transpilador y emisor AOT. Este SDK de Java de escritorio no es una distribución móvil: para Android, usa el [SDK de Android](../../../../../Extensions/Platform/Mobile/VeroScriptAndroid/Resources/Docs/User/es-ES/index.md) dedicado; iOS no tiene runtime JVM. Consulta la [guía del SDK de Java](../../../../../Extensions/Language/Java/Resources/Docs/User/es-ES/index.md).

<!-- docs-navigation -->

---

[en-US](../../en-US/toolchain/source-adapters.md) · [de-DE](../../de-DE/toolchain/source-adapters.md) · [es-ES](source-adapters.md) · [fr-FR](../../fr-FR/toolchain/source-adapters.md) · [it-IT](../../it-IT/toolchain/source-adapters.md) · [ja-JP](../../ja-JP/toolchain/source-adapters.md) · [ko-KR](../../ko-KR/toolchain/source-adapters.md) · [pt-BR](../../pt-BR/toolchain/source-adapters.md) · [ru-RU](../../ru-RU/toolchain/source-adapters.md) · [zh-CN](../../zh-CN/toolchain/source-adapters.md) · [zh-TW](../../zh-TW/toolchain/source-adapters.md)
