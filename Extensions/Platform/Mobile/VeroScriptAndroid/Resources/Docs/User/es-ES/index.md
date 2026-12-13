# Android — Integración móvil experimental

El AAR experimental apunta a `arm64-v8a` y `x86_64`, API 26+, con VM y `c++_shared` del NDK. Añade el AAR proporcionado a la aplicación y conserva dependencias nativas compatibles. Incluye `assets/veroscript/stdlib`, encabezados Prefab de la ABI de C y activos de licencia; coloca los scripts de la aplicación en `src/main/assets/scripts`. `scripts/helper.vs` se asigna a `/veroscript/scripts/helper.vs`. Crea, ejecuta y cierra en un hilo de trabajo; conserva la referencia del motor para `requestCancel()`. `executeAsset` lee el punto de entrada, o bien usa `execute(source, absoluteLabel)`. Cada ejecución tiene un estado nuevo; la ejecución concurrente falla. `close()` espera y puede repetirse; no lo llames síncronamente desde el propio callback del motor. Las matrices de bytes UTF-8 preservan NUL y caracteres suplementarios; comprueba `outputTruncated`.

<a id="script-asset-labels"></a>

La biblioteca estándar del SDK es propietaria de las etiquetas virtuales bajo `/veroscript/stdlib/`. Elige una raíz de activos de aplicación distinta, como `scripts`. Un activo en `assets/veroscript/scripts/helper.vs` se asigna a `/veroscript/scripts/helper.vs`. Si rutas de activos distintas se asignan a la misma etiqueta, o un activo de la aplicación intenta usar una etiqueta reservada, la construcción del motor lanza una `IOException` con la etiqueta en conflicto y la información de ruta del activo. Cuando la raíz de la aplicación se solapa con el árbol de activos del SDK, los activos del SDK se leen una sola vez.

Importa el tipo [VeroScriptEngine](https://github.com/VanstySanic/VeroScript/blob/main/Extensions/Platform/Mobile/VeroScriptAndroid/src/main/java/com/vanstysanic/veroscript/android/VeroScriptEngine.java) del SDK. El siguiente fragmento de método se ejecuta en un hilo de trabajo y supone que hay un `context` de Android disponible.

```java
try (VeroScriptEngine engine = new VeroScriptEngine(context.getAssets(), "scripts"))
{
	VeroScriptEngine.Result result = engine.executeAsset("scripts/main.vs");
	// Inspect result.success, output, diagnostics and outputTruncated.
}
```

[Integración móvil experimental](../../../../../../Mobile/VeroScriptMobile/Resources/Docs/User/es-ES/index.md)

## Localización móvil explícita

[Localización móvil explícita](../../../../../../Mobile/VeroScriptMobile/Resources/Docs/User/es-ES/index.md)

## Límites de almacenamiento de bytes gestionado

Android expone estos presupuestos como los argumentos finales `maxBufferBytes` / `maxRetainedBytes` de su constructor completo `VeroScriptEngine`. El tipo `long` de Java transporta el patrón de bits uint64; usa recuentos de bytes positivos para presupuestos ordinarios. Los valores predeterminados son 16 MiB / 32 MiB; cero significa ilimitado.

## Ejecución nativa controlada y AOT estático

Consulta [Integración móvil experimental — Ejecución nativa controlada y AOT estático](../../../../../VeroScriptMobile/Resources/Docs/User/es-ES/index.md#mobile-jit-selection).

<a id="android-native-selection"></a>

Android acepta `ExecutionBackend`, `jitBackendPath`, un catálogo `AotPrograms` creado por la aplicación y `aotProgramId`; usa `executePackage` para aplicaciones generadas. El arranque nativo usa `VeroScriptAndroid.h`. Los catálogos retienen sus programas; el código de entrada generado debe permanecer enlazado estáticamente, y los ID nunca contienen direcciones de función.

## SDK opcionales de P2P, DataChannel y GUI móvil

- **P2P y DataChannel (`MOBILE-01`)**: el SDK móvil opcional de P2P/DataChannel para Android incluye porciones nativas de 2 ABI (`arm64-v8a` / `x86_64`) alineadas a 16 KiB compatibles con el SDK base de Android y la VM de bytecode.
- **Aplicación GUI móvil / RmlUi / SDL3 (`MOBILE-03`)**: las aplicaciones GUI de Android combinan las porciones nativas móviles de RmlUi/SDL3 con los archivos fuente Java del host `SDLActivity` de Android (`org.libsdl.app`) en un APK alineado a páginas de 16 KiB. La validación de compilación cruzada, la ejecución en emulador y la ejecución en dispositivo físico se rastrean por separado (`MOBILE-02`).

<!-- docs-navigation -->

---

[Documentación para usuarios](../../../../../../../../Resources/Docs/User/es-ES/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
