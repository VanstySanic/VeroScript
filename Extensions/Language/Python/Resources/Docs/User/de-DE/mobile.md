# Python unter Android und iOS

Verwenden Sie ein mobiles Einbettungs-SDK, das zur Ziel-CPython-Minor-Version
passt. Android unterstützt CPython-3.13-/3.14-/3.15-Release-Builds mit GIL,
arm64-v8a/x86_64 und API 26+. iOS unterstützt dieselbe einheitliche
3.13-/3.14-/3.15-Versionsmatrix, iOS 15+, arm64-Geräte sowie
arm64-/x86_64-Simulatoren (`MOBILE-04`). Desktop-Wheels können dieses SDK nicht
ersetzen. CPython und seine Abhängigkeiten werden von der einbettenden
Anwendung bereitgestellt. Cross-Build-/Paketierungsvalidierung,
Simulator-/Emulator-Läufe und Läufe auf physischen Geräten werden getrennt
verfolgt (`MOBILE-02`/`MOBILE-04`); diese Integrationen bleiben experimentell
und erfordern vor einer Bereitstellung eine Verifizierung auf Ihrem
Ziel-Simulator/-Emulator und Ihren physischen Geräten.

Stellen Sie unter Android das `jniLibs/<abi>/` des passenden Slices und die
Ziel-CPython-Bibliotheken bereit. Verwenden Sie eine einzige kompatible
`libc++_shared.so` für alle nativen Abhängigkeiten. Bewahren Sie
`python/veroscript/`, einschließlich `stdlib/`, `localization/` und `py.typed`,
in einem extrahierten App-eigenen Verzeichnis auf. Setzen Sie vor dem ersten
Import `VEROSCRIPT_ANDROID_NATIVE_LIB_DIR` auf das absolute
`ApplicationInfo.nativeLibraryDir` der installierten App und fügen Sie das
Verzeichnis, das `veroscript/` enthält, zu `sys.path` hinzu. Die App muss ihre
JNI-Bibliotheken extrahieren (`useLegacyPackaging = true`); ein APK-Asset-Name
ist kein nativer Bibliothekspfad.

Betten Sie unter iOS die passenden `Python.xcframework` und
`VeroScriptPython.xcframework` ein und signieren Sie sie. Bewahren Sie
`python/veroscript/` im Bundle, `_veroscript.fwork` und die `.origin`-Markierung
des Frameworks auf. Fügen Sie `<app-bundle>/python` zu `sys.path` hinzu und
deaktivieren Sie Bytecode-Schreibvorgänge in das schreibgeschützte Bundle. Der
Apple-Framework-Lader des Ziel-Interpreters löst die vorbereitete Erweiterung
auf; ersetzen Sie sie nicht durch eine Desktop-`.so` und verschieben Sie die
Ressourcen nicht, ohne den Origin-Pfad anzupassen.

Beim Importieren der Fassade werden die paketierten Kataloge geladen; rufen Sie
danach `set_language(tag)` auf. Die Sprachauswahl gilt prozessweit. Belassen
Sie die paketierte Standardbibliothek neben der Fassade und legen Sie optionale
Bytecode-Caches in einem echten App-eigenen beschreibbaren Verzeichnis ab.
Erstellen, konfigurieren, führen Sie jede Session aus und schließen Sie sie auf
einem einzigen Worker-Thread. Geben Sie Ergebnisse nach der Ausführung an die
UI zurück; Host-Callbacks müssen ihre eigenen Berechtigungen und Abbrüche
durchsetzen. Mobile SDKs bündeln keinen nativen JIT; fordern Sie VM für eine
vorhersagbare gesteuerte Ausführung an.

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

[Session](session.md) · [Lokalisierung](packages.md)

<a id="mobile-compiler-thread"></a>

Stellen Sie für dieses mobile Einbettungsprofil mindestens 8 MiB nativen
Compiler-Stack bereit. Konfigurieren Sie `threading.stack_size`, bevor Sie
Anwendungs-Python-Worker erstellen; dies wirkt sich auf neue Python-Threads
aus, nicht auf bestehende native/JNI-/Dispatch-Threads. Wenn der Host den
Worker direkt bereitstellt, konfigurieren Sie dessen nativen Stack dort.
Erstellen, verwenden und schließen Sie jede Session auf demselben Worker;
bestehende Sessions werden nicht automatisch migriert. Das Beispiel wartet auf
sein Ergebnis und muss außerhalb des UI-Threads laufen. Seine Ausgabe ist
`["42"]`. Die native Stack-Größe ist unabhängig von Bytepuffer- und
VM-Ausführungskontingenten.

<!-- docs-navigation -->

---

[Benutzerdokumentation](../../../../../../../Resources/Docs/User/de-DE/index.md)

[en-US](../en-US/mobile.md) · [de-DE](mobile.md) · [es-ES](../es-ES/mobile.md) · [fr-FR](../fr-FR/mobile.md) · [it-IT](../it-IT/mobile.md) · [ja-JP](../ja-JP/mobile.md) · [ko-KR](../ko-KR/mobile.md) · [pt-BR](../pt-BR/mobile.md) · [ru-RU](../ru-RU/mobile.md) · [zh-CN](../zh-CN/mobile.md) · [zh-TW](../zh-TW/mobile.md)
