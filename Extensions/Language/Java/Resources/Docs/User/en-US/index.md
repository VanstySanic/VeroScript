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

The host `VeroScriptJavaTools` archive (`veroscript-java-tools-<version>.jar`, main class `org.veroscript.tools.JavaTools`, zero external Java dependencies) provides three CLI subcommands (`--help` and `--version` are also supported):

```sh
java -cp "veroscript-java-0.5.1.jar:veroscript-java-tools-0.5.1.jar" org.veroscript.tools.JavaTools \
  frontend|bindgen|transpile [options] sources.java...
```

- **`frontend`** (`--out path`, `--classpath paths`): Parses supported Java 17 declarations into a JSON semantic model.
- **`bindgen`** (`--out dir`, `--classpath paths`, `--package name`, `--name name`): Emits `bindings.json` and `<name>.java` (default `VeroScriptBindings`) JNI registration helpers into `--out`.
- **`transpile`** (`--out path`, `--classpath paths`, `--entry class`, `--host-types qualified,names`): Converts the supported Java subset into VeroScript 0.5.1 source (and writes `<out>.map.json` when `--out` is specified).

For Core-native AOT, the host `VeroScriptJavaAotGenerate` tool compiles VeroScript programs into a target native library and matching `.vsapp` package. Attach the generated AOT output to a `Session` with `org.veroscript.AotProgram`:

```java
try (Session session = new Session()) {
	AotProgram.loadApplication(session, Path.of("libprogram.so"), Path.of("program.vsapp")).orThrow();
	session.run().orThrow();
}
```

## Related Documentation

- [Interop SDK](../../../../../../../VeroScriptInterop/Resources/Docs/User/en-US/index.md)
- [Language adapters](../../../../../../../Resources/Docs/User/en-US/toolchain/source-adapters.md#java)

---

<!-- locale-navigation -->

**English** · [Français](../fr-FR/index.md) · [日本語](../ja-JP/index.md) · [한국어](../ko-KR/index.md) · [简体中文](../zh-CN/index.md) · [繁體中文](../zh-TW/index.md)
