# Integración móvil experimental

Los adaptadores de Android e iOS siguen siendo experimentales. Utiliza artefactos del SDK acordes a tu destino y valida tu aplicación en su entorno de despliegue real. `FSessionOptions` proporciona un directorio absoluto de la biblioteca estándar y una instantánea de recursos fuente. Se permiten rutas reales o virtuales cuando cada fuente virtual se suministra a través de `Sources`; usa las mismas etiquetas absolutas para el punto de entrada y las importaciones relativas. Un directorio de caché opcional debe ser real, escribible y absoluto; dejarlo vacío lo deshabilita. Vuelve a crear el ejecutor tras actualizar los recursos.

```cpp
VeroScript::Mobile::FSessionOptions options;
options.StdlibDirectory = "/app/resources/stdlib";
VeroScript::Mobile::FRunner runner(std::move(options));
auto result = runner.Execute("int main(){ print(42); return 0; }", "/app/scripts/main.vs");
```

`FRunner` permite una ejecución a la vez y crea una sesión nueva en cada llamada, por lo que las variables globales no persisten. Las llamadas de ejecución son síncronas. En plataformas Android y Apple, la ejecución puede utilizar un hilo de trabajo interno; los callbacks del host no deben asumir el hilo llamador ni el hilo de interfaz de usuario. La construcción y la ejecución pueden leer recursos o compilar: planifícalas fuera del hilo de interfaz de usuario. Otro hilo puede solicitar la cancelación mientras el objeto permanezca vivo. Espera a que terminen las llamadas de ejecución/cancelación antes de la destrucción. La creación, las llamadas ordinarias y la destrucción de `FSession` pertenecen a su hilo creador, para el cual el host debe proporcionar al menos 8 MiB de pila nativa de compilación; su cancelación queda enclavada. Los callbacks deben aplicar sus propios permisos y cancelación. La cancelación no interrumpe preventivamente la compilación ni finaliza a la fuerza un callback nativo bloqueado.

Cuando la caché está habilitada, el contenido de la entrada y de las fuentes importadas participa en la invalidación. Un acierto reutiliza el bytecode, pero aún puede cargar y analizar recursos para comprobar su identidad actual; no asumas cero trabajo al iniciar la compilación. Las cachés inutilizables o corruptas recurren a la ruta normal de compilación.

Valores predeterminados: VM, 1 000 000 de instrucciones, 100 ms y profundidad de llamada 256. Solo se permite salida de consola; la entrada, los archivos, el acceso al entorno, los cambios de directorio y las tareas están deshabilitados. La salida y los diagnósticos comparten 1 MiB; los errores retienen como máximo 64 KiB. Los recursos fuente y cada entrada tienen un presupuesto de 16 MiB, con como máximo 4096 recursos y rutas de 4096 bytes. Estos son límites de entrada/salida, no una cuota de montón de la VM ni un entorno aislado completo. Los hosts móviles cargan explícitamente los catálogos desempaquetados con `vs_interop_locale_load_catalog_directory` y seleccionan un idioma; no existe detección de recursos por entorno, directorio actual ni junto al ejecutable. Sin catálogos, los diagnósticos permanecen en inglés. Los dispositivos y simuladores iOS prohíben las bibliotecas JIT dinámicas y la emisión nativa.

Al enlazar el SDK móvil de CMake, selecciona el paquete de tu plataforma y usa su porción y componentes incluidos correspondientes. `mobile-native-sdk.json` registra sus versiones en `bundledNativeVersions`. Un SDK de C++ o Interop puede requerir una versión de Bytecode VM distinta de su versión de Core. Utiliza la versión de VM registrada por el paquete.

## Localización móvil explícita

Los SDK móviles proporcionan catálogos localizados, pero no los cargan implícitamente. Desempaqueta o copia todo el árbol de catálogos en un directorio real propiedad de la aplicación y cárgalo antes de crear motores o ejecutar scripts; no pases un activo de APK ni una ruta fuente virtual. Los recursos del AAR de Android están en `veroscript/localization`; los recursos del SDK de iOS están en `assets/localization`. Android expone `VeroScriptEngine.loadCatalogDirectory(path)` y `setLanguage(tag)`; ambos devuelven un booleano de éxito. iOS/C++ usan `vs_interop_locale_load_catalog_directory` y `vs_interop_locale_set_language`. Libera los búferes de error con `vs_interop_buffer_destroy`. Comprueba cada valor de retorno. La selección se aplica a todo el proceso, no por motor, y un fallo conserva la selección anterior. Sin catálogos, los mensajes desconocidos permanecen en inglés. Los diagnósticos de compilación y los errores de validación del adaptador usan la misma selección; la salida del programa no cambia. Los fallos de asignación pueden conservar su respaldo en inglés. Los detalles de error del sistema operativo pueden seguir el idioma de la biblioteca del sistema incluso cuando se traduce el contexto del adaptador.

## Límites de almacenamiento de bytes gestionado

El valor predeterminado es 16 MiB por búfer y 32 MiB de bytes retenidos. Las opciones móviles de Core exponen `MaxBufferBytes` y `MaxRetainedBytes`; cero significa ilimitado. Estas cuotas cubren la capacidad propia y el almacenamiento externo de bytes, incluidos los picos de crecimiento, no todo el montón de la VM. Las direcciones nativas están deshabilitadas por la política predeterminada de solo consola.

## Ejecución nativa controlada y AOT estático

<a id="mobile-jit-selection"></a>

VM sigue siendo el valor predeterminado en móvil. Android puede seleccionar explícitamente un AAR `vs-asmjit` opcional con un archivo o directorio JIT. Mantén exactamente una copia coincidente de `libc++_shared.so`; una aplicación que utilice una ruta JIT en el sistema de archivos debe extraer las bibliotecas nativas (`jniLibs.useLegacyPackaging = true` en la app). Los dispositivos y simuladores iOS prohíben el JIT dinámico.

<a id="mobile-core-aot"></a>

`CompileSourceToCoreAot` / `GenerateCoreAotSourceBundle` en `VeroScriptCppCoreAot.h` producen C++ de destino, bytes exactos de `.vsapp` / `.vsbc` y JSON de cobertura. Compila la salida con el SDK de destino, selecciona Mixed y ejecuta el paquete exacto. Las funciones no compatibles y la inicialización de módulos y campos usan la VM; el modo nativo estricto rechaza el trabajo no cubierto. Este perfil conserva la semántica de Core y difiere de la exportación independiente de código fuente.

API de plataforma: [Android](../../../../../VeroScriptAndroid/Resources/Docs/User/es-ES/index.md#android-native-selection) · [iOS](../../../../../VeroScriptIOS/Resources/Docs/User/es-ES/index.md#ios-native-selection).

Consulta [Backend JIT opcional — Ejecución nativa controlada y AOT estático](../../../../../../../../Modules/Execution/VeroScriptAsmJit/Resources/Docs/User/es-ES/index.md#controlled-native-execution).

El paquete completo del SDK móvil proporciona `aot/include` para compilar C++ generado: encabezados públicos de servicios de Core y la identidad de compilación de destino correspondiente. Añádelo junto con los encabezados de Interop. Se trata de un conjunto de encabezados; mantén un único runtime Interop enlazado. Una instalación solo de AAR necesita este conjunto coincidente por separado.

La selección de VM es independiente de `ExecutionBackend` y de JIT. Un `FSessionOptions.VmBackendPath` vacío mantiene la VM estática ensamblada explícitamente; un valor no vacío debe indicar un archivo o directorio absoluto de biblioteca nativa, y un fallo nunca recurre al respaldo. El constructor completo de Android acepta `vmBackendPath`; iOS expone `VSMConfiguration.vmBackendPath` y conserva el ensamblado estático de forma predeterminada.

## Integración móvil multilenguaje

Además de los hosts nativos de C++, Android e iOS, la integración móvil está disponible para otros lenguajes host:

- **C# / MAUI**: [C# / MAUI en Android e iOS](../../../../../../../Language/CSharp/Resources/Docs/User/es-ES/mobile.md) (`VeroScript.CSharp` en `net10.0-android` y `net10.0-ios`).
- **Python**: [Python en Android e iOS](../../../../../../../Language/Python/Resources/Docs/User/es-ES/mobile.md) (SDK de integración móvil de CPython 3.13/3.14/3.15).
- **JavaScript / TypeScript, Lua, Rust y Visual Basic**: [Adaptadores de lenguajes](../../../../../../../../Resources/Docs/User/es-ES/toolchain/source-adapters.md) ([JavaScript](../../../../../../../../Resources/Docs/User/es-ES/toolchain/source-adapters.md#javascript) / [TypeScript](../../../../../../../../Resources/Docs/User/es-ES/toolchain/source-adapters.md#typescript) mediante `veroscript-react-native`, [Lua](../../../../../../../../Resources/Docs/User/es-ES/toolchain/source-adapters.md#lua) con CMake estático, [Rust](../../../../../../../../Resources/Docs/User/es-ES/toolchain/source-adapters.md#rust) `veroscript-sys` y [Visual Basic](../../../../../../../../Resources/Docs/User/es-ES/toolchain/source-adapters.md#visual-basic) `net10.0-android` / `net10.0-ios`).
- **Java**: el SDK de Java de escritorio no es una distribución móvil. Para Android, usa [VeroScriptAndroid](../../../../../VeroScriptAndroid/Resources/Docs/User/es-ES/index.md); iOS no dispone de runtime JVM.

<!-- docs-navigation -->

---

[Documentación para usuarios](../../../../../../../../Resources/Docs/User/es-ES/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
