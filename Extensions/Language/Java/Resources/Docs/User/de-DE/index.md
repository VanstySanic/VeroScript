# Java-SDK

`VeroScriptJava` ist der offizielle Desktop-Java-Adapter für die stabile VeroScript-Interop-C-ABI (`0x00000102`, ABI 0.1.2). Er zielt auf JDK 17 oder neuer (`--release 17`) und verbindet Java-Hosts über JNI mit VeroScript-Sitzungen, typisierten Werten, Host-Callbacks, Paketen, Reflexion und Core-nativer AOT-Ausführung.

## Anforderungen & Ziele

- **Java**: JDK 17 oder neuer (`--release 17`-Bytecode-Ziel).
- **Natives Interop**: Stellen Sie das passende `VeroScriptInterop` und das Ausführungs-Backend (`VeroScriptBytecodeVm` sowie optional `VeroScriptAsmJit`) aus derselben VeroScript-Version und für dieselbe Architektur bereit. Die JNI-Brücke prüft vor dem Öffnen einer Sitzung die exakte Interop-ABI-Kompatibilität (`0x00000102`).
- **Unterstützte Desktop-Ziele**: `win-x64`, `win-x86`, `win-arm64`, `linux-x64`, `linux-arm64`, `macos-x64`, `macos-arm64`.
- **Mobile Grenze**: Dieses Desktop-Java-SDK ist keine mobile Distribution. Verwenden Sie für Android das dedizierte [Android-SDK](../../../../../../../Extensions/Platform/Mobile/VeroScriptAndroid/Resources/Docs/User/de-DE/index.md) (JNI AAR / Prefab); iOS besitzt keine JVM-Laufzeit.

## Paketierung & Laden nativer Bibliotheken

Fügen Sie das allgemeine JAR (`veroscript-java-<version>.jar`) und das passende plattformspezifische native Classifier-JAR dem Classpath hinzu. Beim ersten Laden prüft `NativeLoader` den gemeinsamen/nativen Metadatenvertrag (`schemaVersion`, `version`, `sourceIdentity`, `interopAbi`, `bridgeAbi`, `jniContract`, `target`) sowie das SHA-256-Inventar, entpackt native Bibliotheken in einen dauerhaften Cache unter `<java.io.tmpdir>/veroscript-java/native/<target>/<hash>` und extrahiert mitgelieferte `stdlib`- und `localization`-Assets automatisch ohne Änderungen an `PATH`.

Für benutzerdefinierte Bereitstellungen oder lokale Builds lässt sich das automatische Entpacken über JVM-Systemeigenschaften überschreiben:

- `-Dveroscript.native.directory=<dir>` — lädt `VeroScriptInterop` und `VeroScriptJava` direkt aus `<dir>`.
- `-Dveroscript.stdlib.directory=<dir>` — überschreibt das Suchverzeichnis für die Standardbibliothek.

`org.veroscript.VeroScriptRuntime` stellt prozessweite APIs für Identität, Fähigkeiten und Lokalisierung bereit:

- **Identität & ABI**: `ABI_VERSION` (`0x00000102`), `abiVersion()`, `version()`, `sdkVersion()`, `platform()`, `standardLibraryDirectory()`.
- **Fähigkeiten**: `capabilities()`, `compileCapabilities()`, `supports(long mask)`.
- **Lokalisierung**: `language()`, `language(String tag)`, `availableLanguagesJson()`, `translate(String message)`, `loadCatalogs(Path directory)`, `mergeCatalogs(Path directory, boolean overrideExisting)`.

## Schnellstart

```java
import org.veroscript.Bindings;
import org.veroscript.Configuration;
import org.veroscript.NativeType;
import org.veroscript.Session;
import org.veroscript.Value;
import org.veroscript.VeroScriptRuntime;

public final class QuickStart {
	public static void main(String[] args) {
		try (Session session = new Session(new Session.Options(System.out::println, System.err::println))) {
			session.configure(Configuration.builder()
				.backend(Configuration.Backend.VM)
				.build());
			session.register(new Bindings.Function("javaAnswer", NativeType.INT32,
				(context, output) -> output.setInt32(42)));
			session.loadSource("""
				import "core.vs";
				int main() {
					string text = "Hello from Java";
					print(text);
					return javaAnswer();
				}
				""", "main.vs").orThrow();

			int exitCode = session.run().orThrow().exitCode();
			System.out.println("Exit code: " + exitCode + " on " + VeroScriptRuntime.platform());

			try (Value payload = new Value(); Value variant = new Value()) {
				payload.setInt64(1L << 40);
				session.variant(variant, "int64", payload);
				try (Value result = variant.variantValue()) {
					System.out.println("Variant int64: " + result.getInt64());
				}
			}
		}
	}
}
```

## Sitzungslebenszyklus, Threading & Pakete

- **Explizite Bereinigung**: `Session`, `Value`, `ScriptPackage`, `ApplicationServices`, `Callable` und `NativeService` implementieren `AutoCloseable`. Schließen Sie sie stets explizit (beispielsweise mit `try-with-resources`). Das Schließen einer `Session` während einer aktiven Operation wirft `VeroScriptException` (`Status.BUSY`).
- **Plattform-Thread-Affinität**: `Session` erzwingt Plattform-Threads über `Checks.platformThread()` und lehnt virtuelle Threads mit `UnsupportedOperationException` ab. Jede `Session` gehört zu ihrem erstellenden Plattform-Thread; der Aufruf gewöhnlicher Methoden von einem anderen Thread aus wirft `VeroScriptException` (`Status.WRONG_THREAD`).
- **Thread-sicherer Abbruch**: `session.requestCancellation()` ist die einzige Methode, die nebenläufig von einem anderen Thread aus aufgerufen werden darf, während der Eigentümer-Thread ausführt.
- **Hot Reload**: Aktivieren Sie Hot Reload mit `session.hotReloadEnabled(true)`, lösen Sie Aktualisierungen mit `session.reload()` aus und prüfen Sie den transaktionalen Zustand über `session.reloadStatus()` (`Session.ReloadState`: `NONE`, `REJECTED`, `PENDING`, `ROLLED_BACK`, `APPLIED`, `APPLIED_WITH_ERRORS`, `RESET_REQUIRED`).
- **Pakete & Anwendungen**: Verwenden Sie `ScriptPackage` (`.vsapp` / `.vslib`) mit `session.loadPackage`, `session.reloadPackage` und `session.buildPackage`, oder laden Sie paketierte Anwendungen mit `session.loadApplication(Path, ApplicationServices)` (Pfade im Options-JSON von `ApplicationServices` müssen absolut sein).

## Quellcode- & AOT-Werkzeuge (`VeroScriptJavaTools`)

Das Host-Archiv `VeroScriptJavaTools` (`veroscript-java-tools-<version>.jar`, Hauptklasse `org.veroscript.tools.JavaTools`, keine externen Java-Abhängigkeiten) bietet drei einzelne Unterbefehle (`--help` und `--version` werden ebenfalls unterstützt). Rufen Sie pro Befehlszeile einen Unterbefehl auf; wenn Sie mehrere Einträge an `--classpath` übergeben, trennen Sie diese unter Windows mit `;` und unter Linux/macOS mit `:`:

```sh
# 1. frontend: parse Java 17 declarations into a JSON semantic model
java -jar veroscript-java-tools-0.7.1.jar frontend --out build/model.json src/Example.java

# 2. bindgen: emit bindings.json and <name>.java (--out <dir> is required)
java -jar veroscript-java-tools-0.7.1.jar bindgen --out build/bindings --package com.example --name VeroScriptBindings src/Example.java

# 3. transpile: emit VeroScript source and <out>.map.json
java -jar veroscript-java-tools-0.7.1.jar transpile --out build/example.vs --entry Example src/Example.java
```

- **`frontend`** (`--out path`, `--classpath paths`): Parst unterstützte Java-17-Deklarationen in ein semantisches JSON-Modell.
- **`bindgen`** (`--out dir` erforderlich, `--classpath paths`, `--package name`, `--name name`): Gibt `bindings.json` und `<name>.java` (Standard `VeroScriptBindings`) als JNI-Registrierungshelfer in `--out` aus.
- **`transpile`** (`--out path`, `--classpath paths`, `--entry class`, `--host-types qualified,names`): Konvertiert die unterstützte Java-Teilmenge in VeroScript-Quellcode (und schreibt `<out>.map.json`, wenn `--out` angegeben ist). Nicht unterstützte `null`-Werte in einem `String`-Zielkontext (Feld-/Lokalinitialisierer, Array-Elemente, Zuweisungen, ternäre Ausdrücke, Argumente oder Rückgaben) schlagen zur Transpilierungszeit mit Diagnose `VSJT1001` an der Java-Quellposition fehl und unterdrücken sowohl Skript- als auch Source-Map-Ausgabe (`new String[n]` wird ebenfalls abgelehnt; normale `String`-Werte und nullable Klassentypen bleiben unterstützt).

### 3-stufiger Core-nativer Java-AOT-Workflow

Core-natives AOT trennt Host-Codegenerierung, native Zielkompilierung und das Laden im Java-Host. Die Desktop-Distribution liefert das allgemeine JAR (`veroscript-java-<version>.jar`), das zielspezifische native Classifier-JAR (`veroscript-java-<version>-<target>.jar`) sowie das native Host-AOT-Werkzeugarchiv (`VeroScriptJavaAotGenerate`) als eigenständige verifizierte Artefakte aus (`REL-06`).

1. **AOT-Quellen auf dem Host generieren** (das Ausgabeverzeichnis darf noch nicht existieren):

```sh
VeroScriptJavaAotGenerate main.vs --out build/aot-src
```

   Dabei werden `generated.cpp`, `bootstrap.cpp`, `program.vsbc`, `program.vsapp`, `aot.json`, `VeroScriptAotApplication.java` und `CMakeLists.txt` erzeugt.

2. **Native Zielbibliothek mit CMake kompilieren** unter Verwendung der passenden Ziel-Toolchain und des VeroScript-SDKs (Core + Interop ABI `0x00000102`):

```sh
cmake -S build/aot-src -B build/aot-build -DCMAKE_PREFIX_PATH=/path/to/veroscript-sdk
cmake --build build/aot-build --config Release
```

   Dies erzeugt die dynamische Zielbibliothek (`VeroScriptJavaAotProgram.dll` unter Windows, `libVeroScriptJavaAotProgram.so` unter Linux oder `libVeroScriptJavaAotProgram.dylib` unter macOS).

3. **Kompilierte Bibliothek und `program.vsapp` im Java-Host laden**:

```java
import java.nio.file.Path;
import org.veroscript.AotProgram;
import org.veroscript.Session;
import org.veroscript.VeroScriptException;

public final class AotHost {
	public static void main(String[] args) {
		try (Session session = new Session()) {
			AotProgram.loadApplication(
				session,
				Path.of("build/aot-build/libVeroScriptJavaAotProgram.so"),
				Path.of("build/aot-src/program.vsapp")
			).orThrow();
			session.run().orThrow();
		} catch (VeroScriptException error) {
			System.err.println("AOT execution failed: " + error.getMessage());
		}
	}
}
```

## Verwandte Dokumentation

- [Interop-SDK](../../../../../../../VeroScriptInterop/Resources/Docs/User/de-DE/index.md)
- [Sprachadapter](../../../../../../../Resources/Docs/User/de-DE/toolchain/source-adapters.md#java)

---

<!-- locale-navigation -->

[English](../en-US/index.md) · **Deutsch** · [Español](../es-ES/index.md) · [Français](../fr-FR/index.md) · [Italiano](../it-IT/index.md) · [日本語](../ja-JP/index.md) · [한국어](../ko-KR/index.md) · [Português](../pt-BR/index.md) · [Русский](../ru-RU/index.md) · [简体中文](../zh-CN/index.md) · [繁體中文](../zh-TW/index.md)
