# Python su Android e iOS

Usa un SDK di embedding mobile corrispondente alla versione minore di CPython di destinazione. Android supporta build release CPython 3.13/3.14/3.15 con GIL, arm64-v8a/x86_64 e API 26+. iOS supporta la stessa matrice unificata 3.13/3.14/3.15, iOS 15+, dispositivi arm64 e simulatori arm64/x86_64 (`MOBILE-04`). I wheel desktop non possono sostituire questo SDK. CPython e le sue dipendenze sono forniti dall'applicazione host. La validazione di cross-compilazione/packaging, le esecuzioni su simulatore/emulatore e le esecuzioni su dispositivi fisici sono tracciate separatamente (`MOBILE-02`/`MOBILE-04`); queste integrazioni rimangono sperimentali e richiedono verifica sul simulatore/emulatore di destinazione e su dispositivi fisici prima della distribuzione.

Su Android, distribuisci `jniLibs/<abi>/` della slice corrispondente e le librerie CPython target. Usa un'unica `libc++_shared.so` compatibile per tutte le dipendenze native. Preserva `python/veroscript/`, inclusi `stdlib/`, `localization/` e `py.typed`, in una directory estratta di proprietà dell'app. Prima della prima importazione, imposta `VEROSCRIPT_ANDROID_NATIVE_LIB_DIR` sul percorso assoluto `ApplicationInfo.nativeLibraryDir` dell'app installata e aggiungi la directory contenente `veroscript/` a `sys.path`. L'app deve estrarre le proprie librerie JNI (`useLegacyPackaging = true`); il nome di un asset APK non è un percorso di libreria nativa.

Su iOS, incorpora e firma i corrispondenti `Python.xcframework` e `VeroScriptPython.xcframework`. Preserva `python/veroscript/` nel bundle, `_veroscript.fwork` e il marcatore `.origin` del framework. Aggiungi `<app-bundle>/python` a `sys.path` e disabilita la scrittura del bytecode nel bundle di sola lettura. Il loader dei framework Apple dell'interprete target risolve l'estensione preparata; non sostituire con un `.so` desktop né spostare le risorse senza aggiornare l'origine.

L'importazione della facade carica i cataloghi inclusi nel pacchetto; chiama `set_language(tag)` successivamente. La selezione della lingua è a livello di processo. Mantieni la libreria standard inclusa nel pacchetto accanto alla facade e posiziona eventuali cache bytecode opzionali in una reale directory scrivibile di proprietà dell'app. Crea, configura, esegui e chiudi ogni Session su un singolo thread worker. Restituisci i risultati alla UI dopo l'esecuzione; i callback host devono applicare i propri permessi e il proprio annullamento. Gli SDK mobile non includono un JIT nativo; richiedi VM per un'esecuzione governata prevedibile.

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

[Sessione](session.md) · [Localizzazione](packages.md)

<a id="mobile-compiler-thread"></a>

Per questo profilo di embedding mobile, fornisci almeno 8 MiB di stack nativo per il compilatore. Configura `threading.stack_size` prima di creare i worker Python applicativi; influisce sui nuovi thread Python, non su un thread nativo/JNI/dispatch già esistente. Se l'host fornisce direttamente il worker, configura lì il relativo stack nativo. Crea, utilizza e chiudi ogni Session sullo stesso worker; le sessioni esistenti non vengono migrate automaticamente. L'esempio attende il risultato e deve essere eseguito fuori dal thread UI. Il suo output è `["42"]`. La dimensione dello stack nativo è indipendente dalle quote dei buffer di byte e dell'esecuzione VM.

<!-- docs-navigation -->

---

[Documentazione utente](../../../../../../../Resources/Docs/User/it-IT/index.md)

[en-US](../en-US/mobile.md) · [de-DE](../de-DE/mobile.md) · [es-ES](../es-ES/mobile.md) · [fr-FR](../fr-FR/mobile.md) · [it-IT](mobile.md) · [ja-JP](../ja-JP/mobile.md) · [ko-KR](../ko-KR/mobile.md) · [pt-BR](../pt-BR/mobile.md) · [ru-RU](../ru-RU/mobile.md) · [zh-CN](../zh-CN/mobile.md) · [zh-TW](../zh-TW/mobile.md)
