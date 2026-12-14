# SDK de Java

`VeroScriptJava` es el adaptador oficial de Java para escritorio sobre la ABI C estable de VeroScript Interop (`0x00000102`, ABI 0.1.2). Apunta a JDK 17 o posterior (`--release 17`) y conecta aplicaciones anfitrionas en Java con sesiones de VeroScript, valores tipados, callbacks del host, paquetes, reflexión y ejecución AOT nativa de Core mediante JNI.

## Requisitos y plataformas de destino

- **Java**: JDK 17 o posterior (objetivo de bytecode `--release 17`).
- **Interop nativo**: Despliega la versión correspondiente de `VeroScriptInterop` y del backend de ejecución (`VeroScriptBytecodeVm` y, opcionalmente, `VeroScriptAsmJit`) de la misma publicación y arquitectura de VeroScript. El puente JNI valida la compatibilidad exacta de la ABI de Interop (`0x00000102`) antes de abrir una sesión.
- **Plataformas de escritorio compatibles**: `win-x64`, `win-x86`, `win-arm64`, `linux-x64`, `linux-arm64`, `macos-x64`, `macos-arm64`.
- **Límite móvil**: Este SDK de Java para escritorio no es una distribución móvil. Para Android, utiliza el [SDK de Android](../../../../../../../Extensions/Platform/Mobile/VeroScriptAndroid/Resources/Docs/User/es-ES/index.md) dedicado (JNI AAR / Prefab); iOS no dispone de entorno de ejecución JVM.

## Empaquetado y carga nativa

Añade al classpath el JAR común (`veroscript-java-<version>.jar`) y el JAR nativo con el clasificador de la plataforma correspondiente. En la primera carga, `NativeLoader` verifica el contrato de metadatos común/nativo (`schemaVersion`, `version`, `sourceIdentity`, `interopAbi`, `bridgeAbi`, `jniContract`, `target`) y el inventario SHA-256, extrae las bibliotecas nativas en una caché persistente en `<java.io.tmpdir>/veroscript-java/native/<target>/<hash>` y descomprime automáticamente los recursos `stdlib` y `localization` incluidos sin necesidad de modificar `PATH`.

Para despliegues personalizados o compilaciones locales, sobrescribe la extracción automática mediante propiedades del sistema de la JVM:

- `-Dveroscript.native.directory=<dir>` — carga `VeroScriptInterop` y `VeroScriptJava` directamente desde `<dir>`.
- `-Dveroscript.stdlib.directory=<dir>` — sobrescribe el directorio de búsqueda de la biblioteca estándar.

`org.veroscript.VeroScriptRuntime` expone APIs a nivel de proceso para identidad, capacidades y localización:

- **Identidad y ABI**: `ABI_VERSION` (`0x00000102`), `abiVersion()`, `version()`, `sdkVersion()`, `platform()`, `standardLibraryDirectory()`.
- **Capacidades**: `capabilities()`, `compileCapabilities()`, `supports(long mask)`.
- **Localización**: `language()`, `language(String tag)`, `availableLanguagesJson()`, `translate(String message)`, `loadCatalogs(Path directory)`, `mergeCatalogs(Path directory, boolean overrideExisting)`.

## Inicio rápido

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

## Ciclo de vida de la sesión, hilos y paquetes

- **Limpieza explícita**: `Session`, `Value`, `ScriptPackage`, `ApplicationServices`, `Callable` y `NativeService` implementan `AutoCloseable`. Ciérralos siempre de forma explícita (por ejemplo, con `try-with-resources`). Cerrar una `Session` mientras hay una operación activa lanza `VeroScriptException` (`Status.BUSY`).
- **Afinidad de hilo de plataforma**: `Session` exige hilos de plataforma mediante `Checks.platformThread()` y rechaza los hilos virtuales con `UnsupportedOperationException`. Cada `Session` pertenece al hilo de plataforma que la creó; invocar métodos ordinarios desde cualquier otro hilo lanza `VeroScriptException` (`Status.WRONG_THREAD`).
- **Cancelación segura entre hilos**: `session.requestCancellation()` es el único método que puede invocarse de forma concurrente desde otro hilo mientras el hilo propietario está ejecutando.
- **Recarga en caliente**: Habilita la recarga en caliente con `session.hotReloadEnabled(true)`, dispara actualizaciones con `session.reload()` e inspecciona el estado transaccional mediante `session.reloadStatus()` (`Session.ReloadState`: `NONE`, `REJECTED`, `PENDING`, `ROLLED_BACK`, `APPLIED`, `APPLIED_WITH_ERRORS`, `RESET_REQUIRED`).
- **Paquetes y aplicaciones**: Utiliza `ScriptPackage` (`.vsapp` / `.vslib`) con `session.loadPackage`, `session.reloadPackage` y `session.buildPackage`, o carga aplicaciones empaquetadas con `session.loadApplication(Path, ApplicationServices)` (las rutas en el JSON de opciones de `ApplicationServices` deben ser absolutas).

## Herramientas de código fuente y AOT (`VeroScriptJavaTools`)

El archivo de host `VeroScriptJavaTools` (`veroscript-java-tools-<version>.jar`, clase principal `org.veroscript.tools.JavaTools`, sin dependencias externas de Java) expone tres subcomandos individuales (también admite `--help` y `--version`). Invoca un único subcomando por línea de comandos; al pasar varias entradas a `--classpath`, sepáralas con `;` en Windows y `:` en Linux/macOS:

```sh
# 1. frontend: parse Java 17 declarations into a JSON semantic model
java -jar veroscript-java-tools-0.8.1.jar frontend --out build/model.json src/Example.java

# 2. bindgen: emit bindings.json and <name>.java (--out <dir> is required)
java -jar veroscript-java-tools-0.8.1.jar bindgen --out build/bindings --package com.example --name VeroScriptBindings src/Example.java

# 3. transpile: emit VeroScript source and <out>.map.json
java -jar veroscript-java-tools-0.8.1.jar transpile --out build/example.vs --entry Example src/Example.java
```

- **`frontend`** (`--out path`, `--classpath paths`): Analiza las declaraciones de Java 17 admitidas en un modelo semántico JSON.
- **`bindgen`** (`--out dir` obligatorio, `--classpath paths`, `--package name`, `--name name`): Emite `bindings.json` y los ayudantes de registro JNI `<name>.java` (por defecto `VeroScriptBindings`) en `--out`.
- **`transpile`** (`--out path`, `--classpath paths`, `--entry class`, `--host-types qualified,names`): Convierte el subconjunto de Java admitido en código fuente VeroScript (y escribe `<out>.map.json` cuando se especifica `--out`). Los valores `null` no admitidos en un contexto de destino `String` (inicializadores de campos/variables locales, elementos de array, asignaciones, operadores ternarios, argumentos o valores de retorno) fallan en tiempo de transpilación con el diagnóstico `VSJT1001` en la ubicación del código fuente Java y suprimen tanto el script como el mapa de código fuente (`new String[n]` también se rechaza; los valores `String` normales y los tipos de clase anulables siguen siendo compatibles).

### Flujo de trabajo AOT de Java nativo de Core en 3 pasos

El AOT nativo de Core separa la generación de código en el host, la compilación nativa para el destino y la carga en el host Java. La distribución de escritorio incluye el JAR común (`veroscript-java-<version>.jar`), el JAR clasificador nativo por plataforma de destino (`veroscript-java-<version>-<target>.jar`) y el archivo de la herramienta AOT nativa del host (`VeroScriptJavaAotGenerate`) como artefactos distintos verificados (`REL-06`).

1. **Genera los archivos fuente AOT en el host** (el directorio de salida no debe existir previamente):

```sh
VeroScriptJavaAotGenerate main.vs --out build/aot-src
```

   Esto genera `generated.cpp`, `bootstrap.cpp`, `program.vsbc`, `program.vsapp`, `aot.json`, `VeroScriptAotApplication.java` y `CMakeLists.txt`.

2. **Compila la biblioteca nativa de destino con CMake** utilizando la cadena de herramientas del destino y el SDK de VeroScript correspondiente (Core + ABI Interop `0x00000102`):

```sh
cmake -S build/aot-src -B build/aot-build -DCMAKE_PREFIX_PATH=/path/to/veroscript-sdk
cmake --build build/aot-build --config Release
```

   Esto produce la biblioteca compartida de destino (`VeroScriptJavaAotProgram.dll` en Windows, `libVeroScriptJavaAotProgram.so` en Linux o `libVeroScriptJavaAotProgram.dylib` en macOS).

3. **Carga la biblioteca compilada y `program.vsapp` desde el host Java**:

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

## Documentación relacionada

- [SDK de Interop](../../../../../../../VeroScriptInterop/Resources/Docs/User/es-ES/index.md)
- [Adaptadores de lenguaje](../../../../../../../Resources/Docs/User/es-ES/toolchain/source-adapters.md#java)

---

<!-- locale-navigation -->

[English](../en-US/index.md) · [Deutsch](../de-DE/index.md) · **Español** · [Français](../fr-FR/index.md) · [Italiano](../it-IT/index.md) · [日本語](../ja-JP/index.md) · [한국어](../ko-KR/index.md) · [Português](../pt-BR/index.md) · [Русский](../ru-RU/index.md) · [简体中文](../zh-CN/index.md) · [繁體中文](../zh-TW/index.md)
