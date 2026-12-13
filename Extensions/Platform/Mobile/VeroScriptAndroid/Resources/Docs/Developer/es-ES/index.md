# Android — Documentación para desarrolladores

Android es propietario del adaptador Java/JNI y AAR/Prefab. Mantén el despacho de interfaz de usuario y el ciclo de vida de la aplicación en el adaptador o host. JNI utiliza matrices de bytes UTF-8 estándar y carga explícita de catálogos / selección de idioma; las excepciones traducidas no deben usar UTF-8 modificado de JNI. La prueba de humo JNI de escritorio usa una JVM real y un AssetManager de prueba, y no establece aceptación en dispositivo Android.

Las responsabilidades compartidas de compilación integrada, ciclo de vida, salida de paquetes y localización se mantienen en [Mobile](../../../../../VeroScriptMobile/Resources/Docs/Developer/es-ES/index.md).

```text
python Resources/Tools/Packaging/package-veroscript-mobile.py android --out-root dist/mobile/android
```

Las compilaciones de Android requieren JDK 17, Gradle 8.11.1, AGP 8.9.2, SDK 35, NDK 28.2.13676358 y CMake 3.31.6. Verifica los archivos JNI/Interop/libc++ de ambas ABI, la identidad de Android/API y la alineación ELF LOAD de 16 KB. Las comprobaciones en dispositivo/emulador, R8 y alineación ZIP del APK final siguen siendo obligatorias.

[Documentación para usuarios](../../User/es-ES/index.md)

## Recursos móviles y localización

El inventario compartido de catálogos móviles, las rutas de despliegue y el procedimiento de carga explícita se mantienen en [Mobile](../../../../../VeroScriptMobile/Resources/Docs/Developer/es-ES/index.md#mobile-localization).

La propiedad de los búferes de traducción, los errores y el mantenimiento de exportaciones se especifican en [Interop](../../../../../../../../VeroScriptInterop/Resources/Docs/Developer/es-ES/abi-and-lifetime.md#localization-abi).

[Validación en destino del AAR de Android](device-validation.md)

El AAR base de Android compila explícitamente compatibilidad con Application (`VEROSCRIPT_BUILD_APPLICATION=ON`), incluso en compilaciones solo integradas. Conserva `assets/veroscript/licenses/MINIZ-LICENSE.txt`, `JSON-LICENSE.txt` y `SHA256-LICENSE.txt` junto con LICENSE y los avisos del NDK. El verificador móvil los exige; habilitar contenedores de aplicación no habilita el cliente de instalación de paquetes ni las herramientas de escritorio.

<a id="jni-host-fixture"></a>

Para el entorno de pruebas JNI opcional de escritorio, configura `VEROSCRIPT_TEST_ANDROID_JNI_HOST=ON`, `BUILD_TESTING=ON` y un JDK real mediante JAVA_HOME. Compila VeroScriptAndroidHostSmoke y ejecuta la entrada CTest VeroScriptAndroidJniHostSmoke. Usa el adaptador JNI real y un AssetManager de prueba para comprobar UTF-8/NUL, importaciones, excepciones, cancelación y liberación bajo `-Xcheck:jni`; no establece un resultado de ABI/API de Android, APK ni dispositivo. La aceptación en destino se mantiene en [la guía de dispositivo](device-validation.md).

<!-- docs-navigation -->

---

[Documentación para desarrolladores](../../../../../../../../Resources/Docs/Developer/es-ES/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
