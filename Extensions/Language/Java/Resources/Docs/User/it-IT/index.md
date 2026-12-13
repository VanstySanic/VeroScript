# SDK Java

`VeroScriptJava` è l'adattatore Java desktop ufficiale per l'ABI C stabile VeroScript Interop (`0x00000102`, ABI 0.1.2). Ha come target JDK 17 o versioni successive (`--release 17`) e collega gli host Java a sessioni VeroScript, valori tipizzati, callback dell'host, pacchetti, reflection ed esecuzione AOT nativa Core tramite JNI.

## Requisiti e target

- **Java**: JDK 17 o successivo (target bytecode `--release 17`).
- **Interop nativo**: distribuire la libreria `VeroScriptInterop` corrispondente e il backend di esecuzione (`VeroScriptBytecodeVm` e, opzionalmente, `VeroScriptAsmJit`) della stessa release e architettura di VeroScript. Il bridge JNI verifica la compatibilità esatta dell'ABI Interop (`0x00000102`) prima di aprire una sessione.
- **Target desktop supportati**: `win-x64`, `win-x86`, `win-arm64`, `linux-x64`, `linux-arm64`, `macos-x64`, `macos-arm64`.
- **Confine mobile**: questo SDK Java desktop non è una distribuzione mobile. Per Android, utilizzare l'[SDK Android](../../../../../../../Extensions/Platform/Mobile/VeroScriptAndroid/Resources/Docs/User/it-IT/index.md) dedicato (JNI AAR / Prefab); iOS non dispone di un runtime JVM.

## Impacchettamento e caricamento nativo

Aggiungere il JAR comune (`veroscript-java-<version>.jar`) e il JAR nativo con classificatore di piattaforma corrispondente al classpath. Al primo caricamento, `NativeLoader` verifica il contratto di metadati comune/nativo (`schemaVersion`, `version`, `sourceIdentity`, `interopAbi`, `bridgeAbi`, `jniContract`, `target`) e l'inventario SHA-256, estrae le librerie native in una cache persistente in `<java.io.tmpdir>/veroscript-java/native/<target>/<hash>` e decomprime automaticamente le risorse `stdlib` e `localization` incluse senza modificare `PATH`.

Per distribuzioni personalizzate o build locali, sostituire l'estrazione automatica mediante le proprietà di sistema JVM:

- `-Dveroscript.native.directory=<dir>` — carica `VeroScriptInterop` e `VeroScriptJava` direttamente da `<dir>`.
- `-Dveroscript.stdlib.directory=<dir>` — sostituisce la directory di ricerca della libreria standard.

`org.veroscript.VeroScriptRuntime` espone API a livello di processo per identità, capacità e localizzazione:

- **Identità e ABI**: `ABI_VERSION` (`0x00000102`), `abiVersion()`, `version()`, `sdkVersion()`, `platform()`, `standardLibraryDirectory()`.
- **Capacità**: `capabilities()`, `compileCapabilities()`, `supports(long mask)`.
- **Localizzazione**: `language()`, `language(String tag)`, `availableLanguagesJson()`, `translate(String message)`, `loadCatalogs(Path directory)`, `mergeCatalogs(Path directory, boolean overrideExisting)`.

## Avvio rapido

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

## Ciclo di vita della sessione, threading e pacchetti

- **Pulizia esplicita**: `Session`, `Value`, `ScriptPackage`, `ApplicationServices`, `Callable` e `NativeService` implementano `AutoCloseable`. Chiuderli sempre esplicitamente (ad esempio con `try-with-resources`). La chiusura di una `Session` mentre è attiva un'operazione genera `VeroScriptException` (`Status.BUSY`).
- **Affinità al thread di piattaforma**: `Session` impone l'uso di thread di piattaforma tramite `Checks.platformThread()` e rifiuta i thread virtuali con `UnsupportedOperationException`. Ogni `Session` appartiene al thread di piattaforma che l'ha creata; invocare metodi ordinari da qualsiasi altro thread genera `VeroScriptException` (`Status.WRONG_THREAD`).
- **Annullamento thread-safe**: `session.requestCancellation()` è l'unico metodo che può essere chiamato in modo concorrente da un altro thread mentre il thread proprietario è in esecuzione.
- **Hot reload**: abilitare l'hot reload con `session.hotReloadEnabled(true)`, attivare gli aggiornamenti con `session.reload()` e ispezionare lo stato transazionale tramite `session.reloadStatus()` (`Session.ReloadState`: `NONE`, `REJECTED`, `PENDING`, `ROLLED_BACK`, `APPLIED`, `APPLIED_WITH_ERRORS`, `RESET_REQUIRED`).
- **Pacchetti e applicazioni**: utilizzare `ScriptPackage` (`.vsapp` / `.vslib`) con `session.loadPackage`, `session.reloadPackage` e `session.buildPackage`, oppure caricare applicazioni impacchettate con `session.loadApplication(Path, ApplicationServices)` (i percorsi nel JSON delle opzioni di `ApplicationServices` devono essere assoluti).

## Strumenti per sorgenti e AOT (`VeroScriptJavaTools`)

L'archivio host `VeroScriptJavaTools` (`veroscript-java-tools-<version>.jar`, classe principale `org.veroscript.tools.JavaTools`, zero dipendenze Java esterne) espone tre sottocomandi singoli (sono supportati anche `--help` e `--version`). Invocare un solo sottocomando per riga di comando; quando si passano più voci a `--classpath`, separarle con `;` su Windows e con `:` su Linux/macOS:

```sh
# 1. frontend: parse Java 17 declarations into a JSON semantic model
java -jar veroscript-java-tools-0.7.1.jar frontend --out build/model.json src/Example.java

# 2. bindgen: emit bindings.json and <name>.java (--out <dir> is required)
java -jar veroscript-java-tools-0.7.1.jar bindgen --out build/bindings --package com.example --name VeroScriptBindings src/Example.java

# 3. transpile: emit VeroScript source and <out>.map.json
java -jar veroscript-java-tools-0.7.1.jar transpile --out build/example.vs --entry Example src/Example.java
```

- **`frontend`** (`--out path`, `--classpath paths`): analizza le dichiarazioni Java 17 supportate in un modello semantico JSON.
- **`bindgen`** (`--out dir` obbligatorio, `--classpath paths`, `--package name`, `--name name`): genera `bindings.json` e gli helper di registrazione JNI `<name>.java` (predefinito `VeroScriptBindings`) in `--out`.
- **`transpile`** (`--out path`, `--classpath paths`, `--entry class`, `--host-types qualified,names`): converte il sottoinsieme Java supportato in sorgente VeroScript (e scrive `<out>.map.json` quando `--out` è specificato). I valori `null` non supportati in un contesto di destinazione `String` (inizializzatori di campo/variabili locali, elementi di array, assegnazioni, operatori ternari, argomenti o valori di ritorno) falliscono in fase di transpilazione con la diagnostica `VSJT1001` nella posizione del sorgente Java e sopprimono sia lo script sia la source map in uscita (`new String[n]` viene analogamente rifiutato; i normali valori `String` e i tipi di classe nullable restano supportati).

### Flusso di lavoro AOT Java nativo Core in 3 passaggi

L'AOT nativo Core separa la generazione del codice sull'host, la compilazione nativa per il target e il caricamento dall'host Java. La distribuzione desktop fornisce il JAR comune (`veroscript-java-<version>.jar`), il JAR nativo classificato per target (`veroscript-java-<version>-<target>.jar`) e l'archivio dello strumento AOT nativo host (`VeroScriptJavaAotGenerate`) come artefatti distinti e verificati (`REL-06`).

1. **Generare i sorgenti AOT sull'host** (la directory di output non deve esistere già):

```sh
VeroScriptJavaAotGenerate main.vs --out build/aot-src
```

   Questo comando scrive `generated.cpp`, `bootstrap.cpp`, `program.vsbc`, `program.vsapp`, `aot.json`, `VeroScriptAotApplication.java` e `CMakeLists.txt`.

2. **Compilare la libreria nativa di destinazione con CMake** utilizzando la toolchain del target corrispondente e l'SDK VeroScript (Core + ABI Interop `0x00000102`):

```sh
cmake -S build/aot-src -B build/aot-build -DCMAKE_PREFIX_PATH=/path/to/veroscript-sdk
cmake --build build/aot-build --config Release
```

   Questo passaggio produce la libreria condivisa di destinazione (`VeroScriptJavaAotProgram.dll` su Windows, `libVeroScriptJavaAotProgram.so` su Linux oppure `libVeroScriptJavaAotProgram.dylib` su macOS).

3. **Caricare la libreria compilata e `program.vsapp` dall'host Java**:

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

## Documentazione correlata

- [SDK Interop](../../../../../../../VeroScriptInterop/Resources/Docs/User/it-IT/index.md)
- [Adattatori di linguaggio](../../../../../../../Resources/Docs/User/it-IT/toolchain/source-adapters.md#java)

---

<!-- locale-navigation -->

[English](../en-US/index.md) · [Deutsch](../de-DE/index.md) · [Español](../es-ES/index.md) · [Français](../fr-FR/index.md) · **Italiano** · [日本語](../ja-JP/index.md) · [한국어](../ko-KR/index.md) · [Português](../pt-BR/index.md) · [Русский](../ru-RU/index.md) · [简体中文](../zh-CN/index.md) · [繁體中文](../zh-TW/index.md)
