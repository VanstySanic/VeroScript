# CSharp — SDK móvil

Esta página está dirigida a mantenedores que compilan y publican el SDK móvil de C#. Usa el mismo `VeroScriptCSharp.csproj` y la misma identidad de paquete `VeroScript.CSharp` para escritorio y móvil. Los destinos predeterminados son .NET 8/9; `VeroScriptIncludeMobile=true` agrega ambos destinos móviles .NET 10 para Android/iOS. Android requiere API 26 con arm64-v8a/x86_64; iOS requiere 15.0 con dispositivo arm64 y simulador arm64/x86_64. El empaquetado con soporte móvil requiere los cuatro destinos administrados, las cargas de trabajo correspondientes y una raíz nativa completa y verificada.

`prepare-native.py` consume un AAR de Android y el SDK estático `VeroScriptIOS.xcframework` de esta revisión del código fuente. Estas entradas contienen Core/C++/Interop. La aplicación C# no requiere un SDK de CPython ni el productor móvil de Python. No utiliza el contenedor JNI de Java ni un módulo JIT nativo. Prepara el contenido en un directorio nuevo, valídalo y luego empaqueta.

## Preparación del SDK nativo

```sh
gradle --project-dir Extensions/Platform/Mobile/VeroScriptAndroid --no-daemon assembleRelease
python3 Resources/Tools/Packaging/package-veroscript-mobile.py ios \
  --cmake /path/to/cmake --out-root dist/mobile/ios
python3 Extensions/Language/CSharp/Resources/Tools/Mobile/prepare-native.py prepare \
  --android-aar Extensions/Platform/Mobile/VeroScriptAndroid/build/outputs/aar/VeroScriptAndroid-release.aar \
  --ios-sdk dist/mobile/ios --output dist/csharp-mobile/native
python3 Extensions/Language/CSharp/Resources/Tools/Mobile/prepare-native.py verify \
  dist/csharp-mobile/native
dotnet pack Extensions/Language/CSharp/VeroScriptCSharp/VeroScriptCSharp.csproj \
  -c Release -p:VeroScriptIncludeMobile=true \
  -p:VeroScriptMobileNativeRoot=/absolute/path/to/native \
  -o /absolute/path/to/mobile-nuget
```

Usa el nombre real de salida del AAR si Gradle elige otro nombre de archivo. Android requiere su cadena de herramientas SDK/NDK/Gradle configurada; iOS requiere macOS y Xcode completo. Los destinos administrados móviles requieren las cargas de trabajo de Android/iOS para .NET 10. `VeroScriptMobilePython` selecciona el intérprete de preparación si no se llama `python3`. La preparación no descarga SDK ni firma aplicaciones.

## Contratos de integración

La preparación verifica los encabezados originales, la biblioteca estándar, los catálogos localizados, los avisos de redistribución y el inventario SHA-256. Comprueba la identidad/API de Android y la alineación ELF LOAD de 16 KB, conservando `libVeroScriptInterop.so` y el `libc++_shared.so` correspondiente para ambas ABI. Audita los objetos de archivo estáticos de iOS en cuanto a arquitectura de dispositivo/simulador y sistema operativo mínimo. El SDK de iOS requiere Foundation/libc++. Los directorios de salida ya existentes se rechazan.

NuGet importa `buildTransitive/VeroScript.CSharp.targets` automáticamente. Los consumidores mediante `ProjectReference` desde código fuente deben importar ese archivo de objetivos y proporcionar `VeroScriptMobileNativeRoot`. Conserva las bibliotecas/recursos nativos de Android y la retención en iOS de `__Internal`, `NativeReference`, `ForceLoad` y el `ReferenceNativeSymbol` generado. Tras la resolución de referencias, verifica el ensamblado de enlace real de iOS, incluidas las referencias transitivas; rechaza los ensamblados de enlace de escritorio/Android. La biblioteca estándar y los catálogos son recursos de la aplicación; la caché de bytecode usa un directorio escribible propiedad de la aplicación.

NuGet conserva la estructura relativa de la raíz preparada bajo `native/`, incluyendo `android/<abi>`, `ios`, `assets` y `licenses`; no dupliques esos componentes de ruta al empaquetar. Los objetivos de MSBuild reconocen una aplicación mediante `OutputType=Exe`, o en Android mediante `AndroidApplication=true` tras la inferencia del SDK. Mantén activa la selección de bibliotecas nativas y recursos MAUI para aplicaciones Android cuyo tipo de salida inferido sea `Library`, excluyendo a los consumidores de bibliotecas de clases ordinarias.

La instalación de recursos comprueba rutas y resúmenes criptográficos, requiere el archivo `stdlib/core.vs` exacto con distinción entre mayúsculas y minúsculas, libera los flujos y repara archivos obsoletos al reintentar. La instalación puede dejar archivos verificados tras un fallo; reintenta antes de ejecutar. Las sesiones deben crearse, configurarse, usarse y liberarse en un único hilo de trabajo una vez completada la instalación asíncrona de recursos. Selecciona VM explícitamente. El paquete no incluye un JIT nativo.

[Integración de aplicaciones](../../User/es-ES/mobile.md)

## Verificación de la versión

Las pruebas portables de C# comprueban los perfiles de importación dinámica y estática de `IOS` frente al manifiesto de exportaciones nativas. Ejercitan la corrupción de recursos, el recorrido de directorios, la cancelación, la liberación de flujos, la reparación de archivos obsoletos y la instalación real de la biblioteca estándar y los catálogos. Las pruebas en Python validan la preparación del SDK, la selección de recursos de MSBuild, los RID/niveles de SO incompatibles, las matrices de destino incompletas y el rechazo de ensamblados de iOS resueltos. Estas son pruebas de host.

Antes de una versión móvil estable, compila y ejecuta el ejemplo de MAUI en modo Release en emulador/dispositivo Android y simulador/dispositivo iOS. Incluye sistemas Android con páginas de 16 KB, alineación de dependencias y APK ZIP, firma/enlazado en iOS, AOT/recorte, cancelación, callbacks, importaciones de recursos y arranque en frío. Registra las versiones de la cadena de herramientas, la inspección del paquete y los resultados reales. El soporte móvil sigue siendo experimental hasta que se completen estas validaciones en la plataforma de destino.

## Documentos de publicación

Los paquetes móviles contienen archivos funcionales, recursos de tiempo de ejecución y avisos legales. Omiten README, manuales y ejemplos; obtén la documentación de usuario integrada desde la distribución independiente de Resources. Las rutas de recursos nativos y los requisitos de aceptación en dispositivo no cambian.

## Fuente NuGet compartida de escritorio y móvil

El comando anterior prepara el paquete `VeroScript.CSharp` con soporte móvil. Al publicar el módulo de CSharp en una colección de escritorio o móvil, prepara una única fuente canónica que contenga los seis ID de paquete de C# registrados y los archivos `.nupkg` y `.snupkg` correspondientes. Selecciona la fuente con `VEROSCRIPT_CSHARP_PACKAGE_DIRECTORY`. Para reutilizar ese paquete con `package-veroscript-mobile-release.py`, pasa el mismo archivo `VeroScript.CSharp` con soporte móvil mediante `--csharp-package`. Reutiliza esos mismos bytes entre destinos. Las entradas completas del productor y el ejemplo se mantienen en el [procedimiento de publicación móvil](../../../../../../../Resources/Tools/Packaging/README.md#mobile-sdk-tooling).

<!-- docs-navigation -->

---

[Documentación para desarrolladores](../../../../../../../Resources/Docs/Developer/es-ES/index.md)

[en-US](../en-US/mobile.md) · [de-DE](../de-DE/mobile.md) · [es-ES](mobile.md) · [fr-FR](../fr-FR/mobile.md) · [it-IT](../it-IT/mobile.md) · [ja-JP](../ja-JP/mobile.md) · [ko-KR](../ko-KR/mobile.md) · [pt-BR](../pt-BR/mobile.md) · [ru-RU](../ru-RU/mobile.md) · [zh-CN](../zh-CN/mobile.md) · [zh-TW](../zh-TW/mobile.md)
