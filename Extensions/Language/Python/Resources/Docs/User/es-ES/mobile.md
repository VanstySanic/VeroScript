# Python en Android e iOS

Usa un SDK de integración móvil que coincida con la versión menor de CPython de destino. Android admite compilaciones release de CPython 3.13/3.14/3.15 con GIL, arm64-v8a/x86_64 y API 26+. iOS admite la misma matriz unificada de versiones 3.13/3.14/3.15, iOS 15+, dispositivos arm64 y simuladores arm64/x86_64 (`MOBILE-04`). Los wheels de escritorio no pueden sustituir a este SDK. CPython y sus dependencias los suministra la aplicación anfitriona. La validación de compilación cruzada/empaquetado, las ejecuciones en simulador/emulador y las ejecuciones en dispositivos físicos se rastrean por separado (`MOBILE-02`/`MOBILE-04`); estas integraciones siguen siendo experimentales y requieren verificación en tu simulador/emulador de destino y en dispositivos físicos antes del despliegue.

En Android, despliega `jniLibs/<abi>/` de la variante correspondiente y las bibliotecas de CPython de destino. Usa un único `libc++_shared.so` compatible entre las dependencias nativas. Conserva `python/veroscript/`, incluidos `stdlib/`, `localization/` y `py.typed`, en un directorio extraído propiedad de la aplicación. Antes de la primera importación, establece `VEROSCRIPT_ANDROID_NATIVE_LIB_DIR` en la ruta absoluta `ApplicationInfo.nativeLibraryDir` de la aplicación instalada y agrega el directorio que contiene `veroscript/` a `sys.path`. La aplicación debe extraer sus bibliotecas JNI (`useLegacyPackaging = true`); un nombre de activo de APK no es una ruta de biblioteca nativa.

En iOS, incrusta y firma los correspondientes `Python.xcframework` y `VeroScriptPython.xcframework`. Conserva `python/veroscript/` en el paquete, `_veroscript.fwork` y el marcador `.origin` del framework. Agrega `<app-bundle>/python` a `sys.path` y deshabilita la escritura de bytecode en el paquete de solo lectura. El cargador de frameworks de Apple del intérprete de destino resuelve la extensión preparada; no sustituyas un `.so` de escritorio ni muevas los recursos sin ajustar el origen.

Importar la fachada carga sus catálogos empaquetados; llama a `set_language(tag)` después. La selección de idioma es a nivel de proceso. Mantén la biblioteca estándar empaquetada junto a la fachada y coloca las cachés opcionales de bytecode en un directorio real escribible propiedad de la aplicación. Crea, configura, ejecuta y cierra cada `Session` en un único hilo de trabajo. Devuelve los resultados a la interfaz de usuario después de la ejecución; los callbacks del host deben aplicar sus propios permisos y cancelación. Los SDK móviles no incluyen JIT nativo; solicita VM para una ejecución controlada predecible.

```python
import threading
from concurrent.futures import ThreadPoolExecutor
from veroscript import Backend, ScriptCapabilities, Session, set_language

threading.stack_size(8 * 1024 * 1024)

def run_script():
	set_language("zh-CN")
	output = []
	with Session(backend=Backend.VM, print_callback=output.append,
		max_instructions=100_000, timeout_milliseconds=5_000,
		max_call_depth=256, enable_execution_control=True,
		capability_policy_enabled=True,
		allowed_script_capabilities=ScriptCapabilities.CONSOLE_OUTPUT) as session:
		session.set_memory_limits(16 * 1024 * 1024, 32 * 1024 * 1024)
		loaded = session.load_source('import "core.vs"; void main() { print(42); }')
		if not loaded.success:
			raise RuntimeError(loaded.diagnostics)
		result = session.run()
		if not result.success:
			raise RuntimeError(result.diagnostics)
	return output

with ThreadPoolExecutor(max_workers=1) as worker:
	output = worker.submit(run_script).result()
```

[Sesión](session.md) · [Localización](packages.md)

<a id="mobile-compiler-thread"></a>

Para este perfil de integración móvil, proporciona al menos 8 MiB de pila nativa del compilador. Configura `threading.stack_size` antes de crear trabajadores Python de la aplicación; afecta a los nuevos hilos de Python, no a un hilo nativo/JNI/de despacho existente. Si el host suministra directamente el trabajador, configura ahí su pila nativa. Crea, usa y cierra cada `Session` en el mismo trabajador; las sesiones existentes no se migran automáticamente. El ejemplo espera su resultado y debe ejecutarse fuera del hilo de interfaz de usuario. Su salida es `["42"]`. El tamaño de la pila nativa es independiente de los búferes de bytes y de las cuotas de ejecución de la VM.

<!-- docs-navigation -->

---

[Documentación de usuario](../../../../../../../Resources/Docs/User/es-ES/index.md)

[en-US](../en-US/mobile.md) · [de-DE](../de-DE/mobile.md) · [es-ES](mobile.md) · [fr-FR](../fr-FR/mobile.md) · [it-IT](../it-IT/mobile.md) · [ja-JP](../ja-JP/mobile.md) · [ko-KR](../ko-KR/mobile.md) · [pt-BR](../pt-BR/mobile.md) · [ru-RU](../ru-RU/mobile.md) · [zh-CN](../zh-CN/mobile.md) · [zh-TW](../zh-TW/mobile.md)
