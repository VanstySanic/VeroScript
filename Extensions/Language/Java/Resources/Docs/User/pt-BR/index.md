# SDK Java

`VeroScriptJava` é o adaptador Java desktop oficial para a ABI C estável do VeroScript Interop (`0x00000102`, ABI 0.1.2). Ele tem como alvo o JDK 17 ou posterior (`--release 17`) e conecta hosts Java a sessões VeroScript, valores tipados, callbacks do host, pacotes, reflexão e execução AOT nativa do Core via JNI.

## Requisitos e alvos

- **Java**: JDK 17 ou posterior (alvo de bytecode `--release 17`).
- **Interop nativo**: implante o `VeroScriptInterop` e o backend de execução correspondentes (`VeroScriptBytecodeVm` e o `VeroScriptAsmJit` opcional) da mesma versão e arquitetura do VeroScript. A ponte JNI valida a compatibilidade exata da ABI Interop (`0x00000102`) antes de abrir uma sessão.
- **Alvos desktop suportados**: `win-x64`, `win-x86`, `win-arm64`, `linux-x64`, `linux-arm64`, `macos-x64`, `macos-arm64`.
- **Limite móvel**: este SDK Java desktop não é uma distribuição móvel. Para Android, use o [SDK Android](../../../../../../../Extensions/Platform/Mobile/VeroScriptAndroid/Resources/Docs/User/pt-BR/index.md) dedicado (JNI AAR / Prefab); o iOS não possui runtime JVM.

## Empacotamento e carregamento nativo

Adicione o JAR comum (`veroscript-java-<version>.jar`) e o JAR nativo com classificador da plataforma correspondente ao classpath. No primeiro carregamento, `NativeLoader` verifica o contrato de metadados comum/nativo (`schemaVersion`, `version`, `sourceIdentity`, `interopAbi`, `bridgeAbi`, `jniContract`, `target`) e o inventário SHA-256, extrai as bibliotecas nativas para um cache persistente em `<java.io.tmpdir>/veroscript-java/native/<target>/<hash>` e desempacota automaticamente os recursos embutidos de `stdlib` e `localization` sem exigir alterações em `PATH`.

Para implantações personalizadas ou compilações locais, substitua a extração automática usando propriedades de sistema da JVM:

- `-Dveroscript.native.directory=<dir>` — carrega `VeroScriptInterop` e `VeroScriptJava` diretamente de `<dir>`.
- `-Dveroscript.stdlib.directory=<dir>` — substitui o diretório de busca da biblioteca padrão.

`org.veroscript.VeroScriptRuntime` expõe APIs de identidade, capacidades e localização em escopo de processo:

- **Identidade e ABI**: `ABI_VERSION` (`0x00000102`), `abiVersion()`, `version()`, `sdkVersion()`, `platform()`, `standardLibraryDirectory()`.
- **Capacidades**: `capabilities()`, `compileCapabilities()`, `supports(long mask)`.
- **Localização**: `language()`, `language(String tag)`, `availableLanguagesJson()`, `translate(String message)`, `loadCatalogs(Path directory)`, `mergeCatalogs(Path directory, boolean overrideExisting)`.

## Início rápido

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

## Ciclo de vida da sessão, threads e pacotes

- **Limpeza explícita**: `Session`, `Value`, `ScriptPackage`, `ApplicationServices`, `Callable` e `NativeService` implementam `AutoCloseable`. Feche-os sempre explicitamente (por exemplo, com `try-with-resources`). Fechar uma `Session` enquanto uma operação estiver ativa lança `VeroScriptException` (`Status.BUSY`).
- **Afinidade com thread de plataforma**: `Session` exige threads de plataforma por meio de `Checks.platformThread()` e rejeita threads virtuais com `UnsupportedOperationException`. Cada `Session` pertence à thread de plataforma que a criou; chamar métodos comuns a partir de qualquer outra thread lança `VeroScriptException` (`Status.WRONG_THREAD`).
- **Cancelamento seguro entre threads**: `session.requestCancellation()` é o único método que pode ser chamado concorrentemente de outra thread enquanto a thread proprietária está em execução.
- **Recarregamento a quente**: habilite o recarregamento a quente com `session.hotReloadEnabled(true)`, acione atualizações com `session.reload()` e inspecione o estado transacional via `session.reloadStatus()` (`Session.ReloadState`: `NONE`, `REJECTED`, `PENDING`, `ROLLED_BACK`, `APPLIED`, `APPLIED_WITH_ERRORS`, `RESET_REQUIRED`).
- **Pacotes e aplicações**: use `ScriptPackage` (`.vsapp` / `.vslib`) com `session.loadPackage`, `session.reloadPackage` e `session.buildPackage`, ou carregue aplicações empacotadas com `session.loadApplication(Path, ApplicationServices)` (os caminhos no JSON de opções de `ApplicationServices` devem ser absolutos).

## Ferramentas de código-fonte e AOT (`VeroScriptJavaTools`)

O arquivo de host `VeroScriptJavaTools` (`veroscript-java-tools-<version>.jar`, classe principal `org.veroscript.tools.JavaTools`, sem dependências Java externas) expõe três subcomandos individuais (`--help` e `--version` também são suportados). Invoque um subcomando por linha de comando; ao passar múltiplas entradas para `--classpath`, separe-as com `;` no Windows e `:` no Linux/macOS:

```sh
# 1. frontend: parse Java 17 declarations into a JSON semantic model
java -jar veroscript-java-tools-0.7.1.jar frontend --out build/model.json src/Example.java

# 2. bindgen: emit bindings.json and <name>.java (--out <dir> is required)
java -jar veroscript-java-tools-0.7.1.jar bindgen --out build/bindings --package com.example --name VeroScriptBindings src/Example.java

# 3. transpile: emit VeroScript source and <out>.map.json
java -jar veroscript-java-tools-0.7.1.jar transpile --out build/example.vs --entry Example src/Example.java
```

- **`frontend`** (`--out path`, `--classpath paths`): analisa declarações Java 17 suportadas em um modelo semântico JSON.
- **`bindgen`** (`--out dir` obrigatório, `--classpath paths`, `--package name`, `--name name`): emite `bindings.json` e auxiliares de registro JNI `<name>.java` (padrão `VeroScriptBindings`) em `--out`.
- **`transpile`** (`--out path`, `--classpath paths`, `--entry class`, `--host-types qualified,names`): converte o subconjunto Java suportado em código-fonte VeroScript (e grava `<out>.map.json` quando `--out` é especificado). Valores `null` não suportados em um contexto de destino `String` (inicializadores de campo/variável local, elementos de array, atribuições, operadores ternários, argumentos ou retornos) falham em tempo de transpilação com o diagnóstico `VSJT1001` na localização do código-fonte Java e suprimem tanto a saída do script quanto o mapa de origem (`new String[n]` também é rejeitado; valores `String` normais e tipos de classe anuláveis continuam suportados).

### Fluxo de trabalho Java AOT nativo do Core em 3 etapas

O AOT nativo do Core separa a geração de código no host, a compilação nativa para o alvo e o carregamento no host Java. A distribuição desktop fornece o JAR comum (`veroscript-java-<version>.jar`), o JAR nativo com classificador por alvo (`veroscript-java-<version>-<target>.jar`) e o arquivo da ferramenta AOT nativa de host (`VeroScriptJavaAotGenerate`) como artefatos verificados distintos (`REL-06`).

1. **Gere os arquivos-fonte AOT no host** (o diretório de saída não deve existir previamente):

```sh
VeroScriptJavaAotGenerate main.vs --out build/aot-src
```

   Isso grava `generated.cpp`, `bootstrap.cpp`, `program.vsbc`, `program.vsapp`, `aot.json`, `VeroScriptAotApplication.java` e `CMakeLists.txt`.

2. **Compile a biblioteca nativa de destino com CMake** usando a toolchain de destino correspondente e o SDK VeroScript (Core + ABI Interop `0x00000102`):

```sh
cmake -S build/aot-src -B build/aot-build -DCMAKE_PREFIX_PATH=/path/to/veroscript-sdk
cmake --build build/aot-build --config Release
```

   Isso produz a biblioteca compartilhada de destino (`VeroScriptJavaAotProgram.dll` no Windows, `libVeroScriptJavaAotProgram.so` no Linux ou `libVeroScriptJavaAotProgram.dylib` no macOS).

3. **Carregue a biblioteca compilada e `program.vsapp` a partir do host Java**:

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

## Documentação relacionada

- [SDK Interop](../../../../../../../VeroScriptInterop/Resources/Docs/User/pt-BR/index.md)
- [Adaptadores de linguagem](../../../../../../../Resources/Docs/User/pt-BR/toolchain/source-adapters.md#java)

---

<!-- locale-navigation -->

[English](../en-US/index.md) · [Deutsch](../de-DE/index.md) · [Español](../es-ES/index.md) · [Français](../fr-FR/index.md) · [Italiano](../it-IT/index.md) · [日本語](../ja-JP/index.md) · [한국어](../ko-KR/index.md) · **Português** · [Русский](../ru-RU/index.md) · [简体中文](../zh-CN/index.md) · [繁體中文](../zh-TW/index.md)
