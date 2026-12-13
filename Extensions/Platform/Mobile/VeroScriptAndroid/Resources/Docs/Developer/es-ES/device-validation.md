# Validación en destino del AAR de Android

## Requisitos previos y compilación

Este entorno de pruebas independiente consume el AAR base compilado mediante Java/JNI y Prefab C11/C++17; no compila un segundo Core. Su APK de lanzamiento predeterminado habilita R8 y utiliza una clave de firma de depuración solo para este entorno de pruebas. Utiliza Python 3.11+ y las versiones fijadas de JDK, Gradle, SDK, NDK y CMake indicadas en la [guía de compilación de Android](index.md). Compila primero los artefactos del SDK correspondientes, usando un directorio de salida nuevo. `--with-asmjit` también prepara el AAR JIT opcional.

```text
python Resources/Tools/Packaging/package-veroscript-mobile.py android --with-asmjit --out-root dist/mobile/android-acceptance --gradle <Gradle-8.11.1-executable>
```

## Ejecutar contra un destino explícito

Inicia un emulador o conecta un dispositivo con depuración habilitada y elige su número de serie exacto desde `adb devices`. Proporciona el AAR base correspondiente; el ejemplo solicita explícitamente la ABI de instalación x86_64.

```text
python Extensions/Platform/Mobile/VeroScriptAndroid/Resources/Tests/Device/run.py --aar <absolute-base.aar> --sdk <Android-Sdk> --gradle <Gradle-8.11.1-executable> --java-home <JDK-17> --serial <adb-serial> --abi x86_64 --out <report-directory>
```

Añade `--jit-aar <absolute-jit.aar>` para el backend opcional y los contadores de ejecución nativa gobernada. Usa `--abi arm64-v8a` para la porción ARM64. `--page-size 4096` o `--page-size 16384` comprueba el tamaño de página nativo `sysconf` de Bionic; `--debug` selecciona la variante sin minificar. Cubre API 26 y versiones posteriores y ambos tamaños de página. Usa un directorio de salida distinto para cada configuración. Habilita CheckJNI por separado en un emulador de pruebas al cualificar JNI.

## Resultados y alcance de aceptación

El ejecutor desinstala/sustituye únicamente la aplicación de pruebas declarada en [su configuración de compilación](../../../../Resources/Tests/Device/build.gradle.kts) y sus datos, y deja en ejecución el dispositivo o emulador seleccionado. Conserva el APK, los registros de comandos, `commands.json` y `device-smoke.json`. Comprueba la alineación ZIP de 16 KB del APK final, los resultados devueltos de cada caso e `INSTRUMENTATION_CODE: -1`; el código de salida del proceso adb por sí solo es insuficiente. Cada intento establece inicialmente `acceptancePassed` en false. Solo pasa a true después de que superen todas las comprobaciones, incluidas la ABI y el tamaño de página solicitados.

Los casos cubren importaciones de activos y nombres Unicode, salida UTF-8/NUL, redondeo float32, presupuestos de memoria/ejecución/salida, reutilización de caché, rechazo de capacidades, recuperación, selección explícita de backend, cancelación, rechazo de ejecución concurrente, cierre, localización y ciclo de vida del catálogo AOT de JNI. El caso de catálogo no ejecuta código de negocio AOT generado. Una biblioteca ARM64 bajo traducción nativa de emulador no cualifica hardware físico ARM64; conserva la identidad real del dispositivo/emulador y los hashes de artefactos junto con el informe. Este entorno de pruebas no sustituye la aceptación de Python, C#, gráficos ni de la aplicación final.

La prueba de regresión solo de Python para gestión de informes siguiente simula comandos nativos. Valida la lógica del ejecutor, no un runtime de Android. La presencia del entorno de pruebas, una comprobación solo en host o una compilación por sí solas no constituyen aceptación en destino.

```text
python -m unittest discover -s Extensions/Platform/Mobile/VeroScriptAndroid/Resources/Tests/Device -p test_run.py
```

<!-- docs-navigation -->

---

[Android](index.md) · [VeroScript](../../../../../../../../Resources/Docs/Developer/es-ES/index.md)

Idioma: [en-US](../en-US/device-validation.md) · [de-DE](../de-DE/device-validation.md) · [es-ES](device-validation.md) · [fr-FR](../fr-FR/device-validation.md) · [it-IT](../it-IT/device-validation.md) · [ja-JP](../ja-JP/device-validation.md) · [ko-KR](../ko-KR/device-validation.md) · [pt-BR](../pt-BR/device-validation.md) · [ru-RU](../ru-RU/device-validation.md) · [zh-CN](../zh-CN/device-validation.md) · [zh-TW](../zh-TW/device-validation.md)
