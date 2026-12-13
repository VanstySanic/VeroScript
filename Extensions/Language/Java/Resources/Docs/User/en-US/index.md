# Java SDK

`VeroScriptJava` is the official desktop Java adapter for the stable VeroScript Interop C ABI (`0x00000102`, ABI 0.1.2). It targets JDK 17 or later (`--release 17`) and bridges Java hosts to VeroScript sessions, typed values, host callbacks, packages, reflection, and Core-native AOT execution through JNI.

## Requirements & Targets

- **Java**: JDK 17 or later (`--release 17` bytecode target).
- **Native Interop**: Deploy the matching `VeroScriptInterop` and execution backend (`VeroScriptBytecodeVm` and optional `VeroScriptAsmJit`) from the same VeroScript release and architecture. The JNI bridge validates exact Interop ABI compatibility (`0x00000102`) before opening a session.
- **Supported desktop targets**: `win-x64`, `win-x86`, `win-arm64`, `linux-x64`, `linux-arm64`, `macos-x64`, `macos-arm64`.
- **Mobile boundary**: This desktop Java SDK is not a mobile distribution. For Android, use the dedicated [Android SDK](../../../../../../../Extensions/Platform/Mobile/VeroScriptAndroid/Resources/Docs/User/en-US/index.md) (JNI AAR / Prefab); iOS has no JVM runtime.

## Packaging & Native Loading

Add the common JAR (`veroscript-java-<version>.jar`) and the matching platform native classifier JAR to the classpath. On first load, `NativeLoader` verifies the common/native metadata contract (`schemaVersion`, `version`, `sourceIdentity`, `interopAbi`, `bridgeAbi`, `jniContract`, `target`) and SHA-256 inventory, extracts native libraries to a persistent cache under `<java.io.tmpdir>/veroscript-java/native/<target>/<hash>`, and unpacks bundled `stdlib` and `localization` assets automatically without `PATH` edits.

For custom deployments or local builds, override automatic extraction with JVM system properties:

- `-Dveroscript.native.directory=<dir>` — loads `VeroScriptInterop` and `VeroScriptJava` directly from `<dir>`.
- `-Dveroscript.stdlib.directory=<dir>` — overrides the standard library search directory.

`org.veroscript.VeroScriptRuntime` exposes process-wide identity, capability, and localization APIs:

- **Identity & ABI**: `ABI_VERSION` (`0x00000102`), `abiVersion()`, `version()`, `sdkVersion()`, `platform()`, `standardLibraryDirectory()`.
- **Capabilities**: `capabilities()`, `compileCapabilities()`, `supports(long mask)`.
- **Localization**: `language()`, `language(String tag)`, `availableLanguagesJson()`, `translate(String message)`, `loadCatalogs(Path directory)`, `mergeCatalogs(Path directory, boolean overrideExisting)`.

## Quick Start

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

## Session Lifecycle, Threading & Packages

- **Explicit cleanup**: `Session`, `Value`, `ScriptPackage`, `ApplicationServices`, `Callable`, and `NativeService` implement `AutoCloseable`. Always close them explicitly (for example with `try-with-resources`). Closing a `Session` while an operation is active throws `VeroScriptException` (`Status.BUSY`).
- **Platform-thread affinity**: `Session` enforces platform threads via `Checks.platformThread()` and rejects virtual threads with `UnsupportedOperationException`. Every `Session` belongs to its creating platform thread; calling ordinary methods from any other thread throws `VeroScriptException` (`Status.WRONG_THREAD`).
- **Thread-safe cancellation**: `session.requestCancellation()` is the only method that may be called concurrently from another thread while the owner thread is executing.
- **Hot reload**: Enable hot reload with `session.hotReloadEnabled(true)`, trigger updates with `session.reload()`, and inspect transactional state via `session.reloadStatus()` (`Session.ReloadState`: `NONE`, `REJECTED`, `PENDING`, `ROLLED_BACK`, `APPLIED`, `APPLIED_WITH_ERRORS`, `RESET_REQUIRED`).
- **Packages & applications**: Use `ScriptPackage` (`.vsapp` / `.vslib`) with `session.loadPackage`, `session.reloadPackage`, and `session.buildPackage`, or load packaged applications with `session.loadApplication(Path, ApplicationServices)` (paths in `ApplicationServices` options JSON must be absolute).

## Source & AOT Tools (`VeroScriptJavaTools`)

The host `VeroScriptJavaTools` archive (`veroscript-java-tools-<version>.jar`, main class `org.veroscript.tools.JavaTools`, zero external Java dependencies) exposes three single subcommands (`--help` and `--version` are also supported). Invoke one subcommand per command line; when passing multiple entries to `--classpath`, separate them with `;` on Windows and `:` on Linux/macOS:

```sh
# 1. frontend: parse Java 17 declarations into a JSON semantic model
java -jar veroscript-java-tools-0.7.1.jar frontend --out build/model.json src/Example.java

# 2. bindgen: emit bindings.json and <name>.java (--out <dir> is required)
java -jar veroscript-java-tools-0.7.1.jar bindgen --out build/bindings --package com.example --name VeroScriptBindings src/Example.java

# 3. transpile: emit VeroScript source and <out>.map.json
java -jar veroscript-java-tools-0.7.1.jar transpile --out build/example.vs --entry Example src/Example.java
```

- **`frontend`** (`--out path`, `--classpath paths`): Parses supported Java 17 declarations into a JSON semantic model.
- **`bindgen`** (`--out dir` required, `--classpath paths`, `--package name`, `--name name`): Emits `bindings.json` and `<name>.java` (default `VeroScriptBindings`) JNI registration helpers into `--out`.
- **`transpile`** (`--out path`, `--classpath paths`, `--entry class`, `--host-types qualified,names`): Converts the supported Java subset into VeroScript source (and writes `<out>.map.json` when `--out` is specified). Unsupported `null` values in a `String` target context (field/local initializers, array elements, assignments, ternaries, arguments, or returns) fail at transpile time with diagnostic `VSJT1001` at the Java source location and suppress both script and source-map output (`new String[n]` is likewise rejected; normal `String` values and nullable class types remain supported).

### 3-Step Core-Native Java AOT Workflow

Core-native AOT separates host code generation, target native compilation, and Java host loading. The desktop distribution ships the common JAR (`veroscript-java-<version>.jar`), the per-target native classifier JAR (`veroscript-java-<version>-<target>.jar`), and the host native AOT tool archive (`VeroScriptJavaAotGenerate`) as distinct verified artifacts (`REL-06`).

1. **Generate AOT sources on the host** (output directory must not already exist):

```sh
VeroScriptJavaAotGenerate main.vs --out build/aot-src
```

   This writes `generated.cpp`, `bootstrap.cpp`, `program.vsbc`, `program.vsapp`, `aot.json`, `VeroScriptAotApplication.java`, and `CMakeLists.txt`.

2. **Compile the target native library with CMake** using the matching target toolchain and VeroScript SDK (Core + Interop ABI `0x00000102`):

```sh
cmake -S build/aot-src -B build/aot-build -DCMAKE_PREFIX_PATH=/path/to/veroscript-sdk
cmake --build build/aot-build --config Release
```

   This produces the target shared library (`VeroScriptJavaAotProgram.dll` on Windows, `libVeroScriptJavaAotProgram.so` on Linux, or `libVeroScriptJavaAotProgram.dylib` on macOS).

3. **Load the compiled library and `program.vsapp` from the Java host**:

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

## Related Documentation

- [Interop SDK](../../../../../../../VeroScriptInterop/Resources/Docs/User/en-US/index.md)
- [Language adapters](../../../../../../../Resources/Docs/User/en-US/toolchain/source-adapters.md#java)

---

<!-- locale-navigation -->

**English** · [Deutsch](../de-DE/index.md) · [Español](../es-ES/index.md) · [Français](../fr-FR/index.md) · [Italiano](../it-IT/index.md) · [日本語](../ja-JP/index.md) · [한국어](../ko-KR/index.md) · [Português](../pt-BR/index.md) · [Русский](../ru-RU/index.md) · [简体中文](../zh-CN/index.md) · [繁體中文](../zh-TW/index.md)
