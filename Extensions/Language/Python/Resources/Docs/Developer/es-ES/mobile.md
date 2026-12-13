# Python — SDK móvil

Materializa los subdirectorios de encabezados: se rechazan los enlaces simbólicos de directorio y los directorios junction/reparse de Windows por debajo de `includeDirectory`. El propio `includeDirectory` puede resolverse en un directorio dentro del SDK. Se permiten archivos `.h` enlazados cuando sus destinos permanecen dentro del SDK; su contenido se incluye en la huella del SDK.

Esta página está dirigida a mantenedores que compilan y publican paquetes móviles de Python con `Extensions/Language/Python/Resources/Tools/Mobile`. Proporciona explícitamente el SDK de CPython de destino; un intérprete de host o un binario de escritorio/macOS no sustituye los activos de destino. Compila en un directorio nuevo, valida el inventario completo y recopila evidencia de aceptación en la plataforma de destino antes de una publicación estable.

Python: usa un CPython de host que coincida con la versión mayor/menor de destino, CMake 3.25+, Android NDK/Ninja o macOS/Xcode completo. El destino es CPython 3.13/3.14/3.15 en compilación release con GIL; un paquete por versión menor, con idéntica versión completa en todas las variantes (slices). Rechaza compilaciones de depuración o sin GIL (free-threaded). Las rutas del descriptor del SDK son relativas a su directorio y no pueden escapar de él. Campos: `schemaVersion`, `platform`, `architecture`, `variant`, `minimumVersion`, `includeDirectory`, `library`, `sysconfigData`. El inspector lee los encabezados de destino y el literal `build_time_vars` mediante AST; nunca ejecuta el intérprete de destino. Valida la plataforma, la arquitectura, el sistema operativo mínimo, la ABI de Python y el nombre de instalación del framework de iOS. Android requiere arm64-v8a/x86_64 (API 26); iOS requiere dispositivo arm64 y simulador arm64/x86_64 (15.0).

Los paquetes de Python contienen la extensión más la fachada y los recursos; la aplicación es propietaria de CPython y sus dependencias. Android requiere rutas JNI extraídas; iOS utiliza frameworks dinámicos firmados de extensión de Python y preserva `.fwork`/`.origin`. Esto es independiente del XCFramework estático de la ABI C y del JIT nativo prohibido. Cada variante tiene un nonce de compilación nuevo y una identidad nativa propia. `python-mobile.json` registra los hashes exactos de archivo, versiones, plataforma/ABI, huella del SDK y estado pendiente de dispositivo.

Ejecuta auditorías de inventario y binarios nativos antes de publicar. `device_smoke.py` rechaza la ejecución en escritorio e invalida pruebas obsoletas antes de cada reintento; la evidencia debe coincidir con el ID de compilación, las versiones exactas de Python y del producto, la ABI, la arquitectura y la variante dispositivo/simulador. Cada variante necesita evidencia; Android arm64 requiere ejecuciones en páginas de 4 KB y de 16 KB. La prueba rápida de VM controlada verifica importaciones, callbacks, diagnósticos, valores retenidos y liberación. Valida por separado las aplicaciones finales firmadas, la alineación de dependencias, la alineación ZIP de APK, los runpaths/recursos/firma de frameworks de iOS, la cancelación y las pruebas de la aplicación. Las pruebas únicamente en host y las declaraciones de código fuente no completan estas puertas de validación.

## Referencia de producción

La ruta de compilación y despliegue móvil está implementada en [`Resources/Tools/Mobile/`](https://github.com/VanstySanic/VeroScript/tree/main/Extensions/Language/Python/Resources/Tools/Mobile). Este flujo de trabajo requiere compilación cruzada y aceptación en el destino para los artefactos exactos publicados. Una auditoría exitosa de inventario y formato nativo del SDK no establece la preparación de la aplicación ni del dispositivo; registra por separado la evidencia real de compilación y ejecución de cada plataforma.

## Contrato de compilación admitido

| Destino | CPython | Variantes (slices) | SO mínimo | Carga útil nativa |
|---|---|---|---|---|
| Android | 3.13, 3.14 o 3.15, compilación release con GIL | arm64-v8a, x86_64 | API 26 | libveroscript_python.so, libc++_shared.so |
| iOS | 3.13, 3.14 o 3.15, compilación release con GIL | dispositivo arm64, simulador arm64 y x86_64 | iOS 15.0 | VeroScriptPython.xcframework |

Produce un paquete independiente para cada versión menor de CPython. Todas las variantes dentro de un paquete deben usar la misma versión completa de CPython. Se rechazan las compilaciones de Python de depuración y sin GIL (free-threaded). Esta es una carga útil de integración en aplicaciones, independiente de la matriz de wheels de escritorio CPython 3.11–3.15; `pip install` de un wheel de escritorio no despliega esta carga útil.

Core, el soporte de sesiones de C++ e Interop se enlazan estáticamente en la extensión. La ejecución VM y Mixed están disponibles sin un módulo JIT nativo. El paquete móvil instala la fachada de tiempo de ejecución `veroscript`, información de tipos, biblioteca estándar y localización. Las herramientas de línea de comandos Frontend, BindGen, Transpiler y AOT siguen siendo herramientas de host y no se instalan en el tiempo de ejecución móvil.

## 1. Obtener los requisitos previos de compilación

- Un **CPython de host** normal de la misma versión mayor/menor que el destino. Este intérprete ejecuta los scripts de inspección del SDK y de compilación. No se copia en la aplicación. El intérprete de destino nunca se ejecuta durante la configuración.
- CMake 3.25 o posterior y la cadena de herramientas de la plataforma.
- Android: NDK y Ninja, además de un SDK de CPython para **cada** ABI de Android. Usa un NDK cuyo `libc++_shared.so` admita páginas de 16 KB (NDK r28 o posterior lo proporciona de forma predeterminada). El `libpython` del SDK y la extensión resultante también deben superar las comprobaciones LOAD/RELRO de 16 KB. Las instrucciones de compilación desde código fuente de CPython usan Linux/macOS; un SDK de destino ya compilado puede consumirse en Windows.
- iOS: macOS, Xcode completo, SDK de iOS/simulador instalados y un SDK de compilación cruzada de CPython para cada variante. Un framework universal de simulador debe dividirse en binarios delgados arm64 y x86_64 para las entradas del descriptor, por ejemplo con `xcrun lipo -thin`. Conserva su nombre de instalación `@rpath/Python.framework/Python`.

Compila u obtén CPython siguiendo las instrucciones oficiales:

- [Instrucciones de compilación de CPython para Android](https://github.com/python/cpython/blob/3.14/Android/README.md)
- [Instrucciones de compilación de CPython para iOS](https://github.com/python/cpython/blob/3.14/Apple/iOS/README.md)
- [Integración de Python en Android](https://docs.python.org/3.14/using/android.html)
- [Integración de Python en iOS](https://docs.python.org/3.14/using/ios.html)
- [Soporte de páginas de 16 KB en Android](https://developer.android.com/guide/practices/page-sizes)

No hay descarga automática de SDK ni aceptación automática de licencias. El propietario de la aplicación suministra y redistribuye CPython, su biblioteca estándar, las bibliotecas nativas dependientes y sus licencias. El paquete de VeroScript incluye su licencia MIT, avisos de terceros y el aviso del NDK para su tiempo de ejecución C++ redistribuido.

## 2. Describir cada SDK de destino

Coloca un descriptor junto a la raíz del SDK. Las rutas son **relativas al directorio de ese descriptor**, deben existir y deben permanecer dentro de ese directorio. Apunta a los encabezados de destino y al `_sysconfigdata_*.py` de destino; el `sysconfig` de una instalación de escritorio no puede suministrar estos valores.

Ejemplo de Android arm64 (`android-arm64/sdk.json`):

```json
{
	"schemaVersion": 1,
	"platform": "android",
	"architecture": "arm64-v8a",
	"variant": "device",
	"minimumVersion": "26",
	"includeDirectory": "include/python3.14",
	"library": "lib/libpython3.14.so",
	"sysconfigData": "lib/python3.14/_sysconfigdata__android_aarch64-linux-android.py"
}
```

El descriptor x86_64 cambia `architecture`, las ubicaciones de biblioteca/encabezados y la ruta de `sysconfigData` hacia el SDK x86_64 correspondiente. El nombre exacto del archivo `sysconfigdata` varía según el SDK; no renombres el archivo de una ABI para describir otra ABI.

Ejemplo de dispositivo iOS arm64 (`ios-device/sdk.json`):

```json
{
	"schemaVersion": 1,
	"platform": "ios",
	"architecture": "arm64",
	"variant": "device",
	"minimumVersion": "15.0",
	"includeDirectory": "Python.framework/Headers",
	"library": "Python.framework/Python",
	"sysconfigData": "stdlib/_sysconfigdata__ios_arm64-apple-ios.py"
}
```

Los descriptores de simulador establecen `variant` en `simulator`, usan `arm64` o `x86_64` y seleccionan los archivos de ese SDK de simulador. Usa la ruta real de `sysconfigdata` del SDK; el framework por sí solo puede no contener los archivos necesarios de la biblioteca estándar de Python.

El inspector lee los encabezados y un diccionario literal `build_time_vars` mediante análisis AST. No importa scripts de destino. Comprueba la ABI release/GIL, la versión de CPython, la arquitectura nativa, la API/alineación de Android o la plataforma y SO mínimo de iOS, y el nombre de instalación del framework de Python de iOS. Deriva huellas del SDK y del código fuente para la identidad nativa de compilación.

```text
python Extensions/Language/Python/Resources/Tools/Mobile/mobile_sdk.py --sdk <sdk.json> --check-host
```

## 3. Compilar el paquete completo de plataforma

Ejecútalo desde la raíz del repositorio con el CPython de host seleccionado. La salida debe ser un directorio nuevo. El controlador compila cada variante en directorios temporales, audita la salida y luego mueve el resultado completo a su ubicación final. No sobrescribe un paquete existente ni genera wheels móviles.

Android:

```text
python Extensions/Language/Python/Resources/Tools/Mobile/package_mobile.py android --sdk <android-arm64/sdk.json> --sdk <android-x86_64/sdk.json> --ndk <ndk-directory> --out-root <new-output-directory>
```

iOS (en macOS):

```text
python Extensions/Language/Python/Resources/Tools/Mobile/package_mobile.py ios --sdk <ios-device/sdk.json> --sdk <ios-simulator-arm64/sdk.json> --sdk <ios-simulator-x86_64/sdk.json> --out-root <new-output-directory>
```

`--host-python <executable>` selecciona el intérprete de host; `--cmake <executable>` selecciona CMake. Agrega `--plan` para inspeccionar los SDK e imprimir los comandos de configuración/compilación/instalación sin compilar. Los planes de Android también requieren `--ndk`. Ninguno de los modos puede validar un descriptor de SDK inexistente.

Cada registro de `python-mobile.json` identifica su plataforma, variante, ABI, versiones de Python y del producto, SO mínimo, huella del SDK e identidad nativa de compilación. Su inventario de archivos cubre cada archivo publicado. La validación en dispositivo se registra como `pending`; la evidencia correspondiente se proporciona por separado durante la aceptación de la versión. La versión del producto proviene de `VeroScriptVersion.h`. Cada nuevo directorio de compilación usa un nuevo nonce de compilación para que la evidencia de una compilación anterior de la cadena de herramientas no pueda aprobar un artefacto recién producido simplemente porque sus fuentes o SDK no hayan cambiado.

## 4. Desplegar en la aplicación anfitriona

### Android

Para cada ABI, copia `jniLibs/<abi>/` de la variante en `src/main/jniLibs/<abi>/` de la aplicación Android. Despliega también `libpython3.X.so` del SDK de destino y sus dependencias nativas siguiendo las instrucciones de integración del proveedor del SDK. Resuelve cualquier duplicación de `libc++_shared.so` utilizando un único tiempo de ejecución compatible entre las bibliotecas nativas de la aplicación; no ocultes un duplicado incompatible con `pickFirst`.

Copia `python/veroscript/` de una variante coincidente en los recursos Python de la aplicación. Extráelo en un directorio privado de la aplicación si esos recursos son inicialmente activos del APK. Agrega su directorio contenedor `python` a la ruta de búsqueda de módulos del intérprete integrado. Conserva `stdlib/`, `localization/` y `py.typed` junto a la fachada, aunque un script concreto no los utilice todos.

El cargador de la extensión requiere una ruta real a una biblioteca nativa extraída. Configura la opción de empaquetado JNI del complemento Gradle de Android en el módulo de la aplicación:

```kotlin
android {
    defaultConfig { minSdk = 26 }
    packaging { jniLibs { useLegacyPackaging = true } }
}
```

Esto controla la extracción nativa; no configura el SDK de integración de CPython. Confirma que `ApplicationInfo.nativeLibraryDir` contiene las bibliotecas en la aplicación instalada. Antes del primer `import veroscript`, pasa ese directorio absoluto al intérprete integrado y configura:

```python
import os
import sys

os.environ["VEROSCRIPT_ANDROID_NATIVE_LIB_DIR"] = native_library_dir
sys.path.insert(0, application_python_directory)
import veroscript
```

`native_library_dir` proviene de `context.applicationInfo.nativeLibraryDir`, no de una ruta de la máquina de compilación. `application_python_directory` es el directorio desplegado que contiene `veroscript/`. El cargador privado carga `libveroscript_python.so` con el nombre de módulo `veroscript._veroscript`, preservando el contrato del inicializador de Python. Ejecuta la aceptación usando el APK instalado para ejercitar esta ruta de biblioteca nativa y la resolución de dependencias.

### iOS

Agrega tanto el **Python.xcframework** externo como el **VeroScriptPython.xcframework** generado al destino de la aplicación con **Embed & Sign**. Xcode selecciona el framework de dispositivo o el framework universal de simulador arm64/x86_64. Configura las rutas de búsqueda runpath de frameworks de la aplicación para incluir `@executable_path/Frameworks`. La extensión generada no está firmada; la fase normal de firma e incrustación de la aplicación firma el framework seleccionado.

Copia `python/veroscript/` de la variante correspondiente en `python/veroscript/` del paquete de la aplicación. Las rutas finales requeridas son:

```text
Application.app/
  Frameworks/Python.framework/Python
  Frameworks/veroscript._veroscript.framework/veroscript._veroscript
  Frameworks/veroscript._veroscript.framework/veroscript._veroscript.origin
  python/veroscript/__init__.py
  python/veroscript/_veroscript.fwork
  python/veroscript/stdlib/...
  python/veroscript/localization/...
```

Configura la integración de CPython y su biblioteca estándar siguiendo las instrucciones oficiales de iOS. Agrega `<app-bundle>/python` a la ruta de búsqueda de módulos del intérprete y deshabilita la escritura de bytecode en el paquete de solo lectura. El `AppleFrameworkLoader` de CPython del SDK lee `_veroscript.fwork` y carga el framework desde el directorio `Frameworks` de la aplicación. El marcador genérico y `.origin` son compartidos por ambas arquitecturas de simulador. No muevas estos recursos a `app_packages` sin actualizar la ruta de origen. No copies binarios `.so` en el directorio de recursos ni reproceses estos marcadores ya preparados como extensiones nativas.

## 5. Aceptación futura y publicación

El controlador de paquetes ejecuta una auditoría de inventario y binarios nativos sin afirmar aceptación en dispositivo. Comprueba la ABI ELF, el inicializador y dependencias de CPython, la API de Android y la alineación de 16 KB; la plataforma y SO mínimo del framework de iOS, inicializador y dependencias, marcadores e Info.plist; y los miembros de XCFramework frente a las variantes originales. También compara toda la fachada de Python, la biblioteca estándar y cada catálogo de idioma con la versión fuente correspondiente. Los directorios de paquete deben coincidir con la matriz de variantes declarada y las bibliotecas de XCFramework. Las cargas útiles nativas adicionales, incluidos binarios ocultos dentro de los recursos del framework, se rechazan aunque sus hashes se hayan agregado al inventario. Ejecuta el auditor desde esa copia de trabajo del código fuente o desde la raíz `_native` de su distribución fuente desempaquetada; un inventario de paquete por sí solo no puede demostrar que se incluyeron todos los recursos requeridos.

```text
python Extensions/Language/Python/Resources/Tools/Mobile/verify_mobile.py <package-directory>
```

Copia `device_smoke.py` en el banco de pruebas de la aplicación. Llámalo dentro del intérprete móvil integrado real con una ruta de informe escribible por la aplicación:

```python
from device_smoke import run
run(writable_report_path)
```

Comprueba la ejecución VM y Mixed, la inicialización, llamadas, callbacks de salida, diagnósticos de excepciones y un invocable retenido. Las sesiones permiten explícitamente solo salida de consola capturada, con 100 000 instrucciones, un tiempo de espera de 5 segundos, un límite de profundidad de llamada de 256 marcos y cancelación cooperativa habilitada. Por tanto, ambas políticas solicitadas se ejecutan a través de la VM controlada. Ejecuta el banco de pruebas en un hilo de trabajo de la aplicación; los callbacks del host siguen siendo responsables de su propia política de acceso. Las comprobaciones permanecen activas bajo optimización de Python. Una ejecución en escritorio se rechaza. Cada reintento invalida primero el informe anterior, de modo que los fallos no pueden dejar un éxito obsoleto. Exporta los informes JSON y exige evidencia para cada variante; Android arm64 requiere además ejecuciones exitosas en **entornos de páginas de 4 KB y de 16 KB**:

```text
python Extensions/Language/Python/Resources/Tools/Mobile/verify_mobile.py <package-directory> --require-device-tests --evidence <report-1.json> --evidence <report-2.json> --evidence <report-3.json>
```

Cada prueba debe coincidir con la identidad nativa de compilación, la versión exacta de Python de destino, la versión del producto, la plataforma, la arquitectura, la variante y la ABI de Interop. Una nueva compilación de paquete requiere evidencia nueva. Ejecuta también las pruebas propias de CPython y de la aplicación: esta prueba rápida cubre la ruta de enlaces y no las sustituye. El informe deriva la ABI del proceso y la variante dispositivo/simulador a partir de `veroscript.HOST_PLATFORM`, y usa `veroscript.__version__` para la versión semántica del producto. Los nombres de máquina del kernel pueden identificar un modelo de iPhone o una CPU de host bajo traducción; `RUNTIME_VERSION` también incluye información de bytecode.

Antes de publicar en Android, inspecciona **todas** las bibliotecas nativas de la aplicación, incluidas las dependencias del SDK de CPython, para comprobar la compatibilidad con 16 KB. Comprueba el APK final con `zipalign -v -c -P 16 4 <application.apk>` de SDK Build-Tools y prueba la aplicación firmada producida desde la ruta de distribución AAB. Antes de publicar en iOS, comprueba los frameworks incrustados del archivo firmado, la estructura de recursos, las rutas de búsqueda en tiempo de ejecución y el comportamiento de arranque e importación en el dispositivo y en ambas ABI de simulador. El cumplimiento de las políticas de las tiendas de aplicaciones corresponde a la aplicación anfitriona.

## Cobertura de regresión en host

`Extensions/Language/Python/VeroScriptPython/tests/test_mobile.py` valida la inspección del SDK, la configuración CMake de host/destino, las auditorías de recursos/nativos y la correspondencia de evidencia de dispositivo. También ejercita ambos productores de paquetes con salidas de herramientas simuladas, incluido el framework universal de simulador de iOS, la limpieza de directorios temporales tras un fallo de compilación y la preservación de un directorio de salida creado durante la compilación. Estas pruebas se ejecutan sin SDK móviles y no establecen compilación cruzada ni aceptación de aplicación o dispositivo.

[Python](index.md)

## Documentos de publicación

Los paquetes móviles contienen archivos funcionales, recursos de tiempo de ejecución y avisos legales. Omiten README, manuales y ejemplos; obtén la documentación de usuario integrada desde la distribución independiente de Resources. Las rutas de recursos nativos y los requisitos de aceptación en dispositivo no cambian.

<a id="android-build-contract"></a>

Las compilaciones de Android habilitan explícitamente `VEROSCRIPT_BUILD_APPLICATION=ON`; conserva `licenses/application/miniz/LICENSE`, `licenses/application/json/LICENSE.MIT` y `licenses/application/sha256/LICENSE` en `python/veroscript/`. La validación de la cadena de herramientas compara los valores resueltos del NDK `ANDROID_ABI` / `ANDROID_PLATFORM_LEVEL` cuando se proporcionan, recurriendo a los campos de Android/sistema de CMake; el valor heredado `CMAKE_SYSTEM_VERSION=1` del NDK no es la API de destino. La auditoría de 16 KB comprueba la alineación LOAD y que la protección RELRO redondeada a página no se solape con datos escribibles fuera de RELRO; no exige que todo final de RELRO esté alineado a 16 KB. La STL compartida admitida del NDK puede tener un sufijo RELRO no alineado.

<a id="compiler-nesting-acceptance"></a>

## Pila del compilador nativo

El host anfitrión debe compilar en un hilo de trabajo nativo con al menos 8 MiB de pila. Los hilos JNI de Android y los hilos de despacho de Apple pueden tener pilas más pequeñas y desbordarse antes de que el analizador devuelva su diagnóstico de anidamiento acotado. Crea, usa y destruye cada `Session` en ese mismo hilo de trabajo; nunca muevas implícitamente una `Session` existente ni sus callbacks. Configura las pilas de trabajadores de Python antes de iniciar hilos Python de la aplicación, o proporciona la pila en el host nativo. Ejecuta `device_smoke.run` en ese trabajador. Sus cuatro grupos ahora incluyen profundidad 200, un diagnóstico de límite de profundidad en 512 y reutilización posterior de la sesión. La evidencia nueva debe incluir `compilerNestingChecked=true`; la evidencia anterior sin esta puerta se rechaza.

`compilerNestingChecked` es metadatos de evidencia, no una API pública de `Session`. `verify_mobile.py::verify_package` exige que sea booleano `true` junto con `schemaVersion` 1 y las identidades coincidentes de compilación/tiempo de ejecución/ABI/variante/artefacto; `run` lo emite solo después de que `exercise_runtime` tenga éxito. La compilación directa de `Session` en Python / ABI C no utiliza el adaptador de pila de `Mobile::FRunner`. Proporciona un `report_file` absoluto en un directorio escribible propiedad de la aplicación al ejemplo siguiente; invoca este supervisor bloqueante fuera del hilo de interfaz de usuario. Las pruebas de regresión simuladas del verificador validan la lógica, no un binario de destino.

```python
import threading
from concurrent.futures import ThreadPoolExecutor
import device_smoke

def validate_on_worker(report_file):
	threading.stack_size(8 * 1024 * 1024)
	with ThreadPoolExecutor(max_workers=1) as worker:
		return worker.submit(device_smoke.run, report_file).result()
```

<!-- docs-navigation -->

---

[Documentación para desarrolladores](../../../../../../../Resources/Docs/Developer/es-ES/index.md)

[en-US](../en-US/mobile.md) · [de-DE](../de-DE/mobile.md) · [es-ES](mobile.md) · [fr-FR](../fr-FR/mobile.md) · [it-IT](../it-IT/mobile.md) · [ja-JP](../ja-JP/mobile.md) · [ko-KR](../ko-KR/mobile.md) · [pt-BR](../pt-BR/mobile.md) · [ru-RU](../ru-RU/mobile.md) · [zh-CN](../zh-CN/mobile.md) · [zh-TW](../zh-TW/mobile.md)
