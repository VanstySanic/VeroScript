# Java SDK

`VeroScriptJava` 是面向稳定 VeroScript Interop C ABI（`0x00000102`，ABI 0.1.2）的官方桌面 Java 适配模块。它以 JDK 17 及以上版本（`--release 17`）为目标，通过 JNI 向 Java 宿主提供会话、强类型值、宿主回调、包加载、反射和 Core 原生 AOT 执行能力。

## 环境要求与支持目标

- **Java**：JDK 17 及以上版本（字节码目标 `--release 17`）。
- **原生 Interop**：需与同版本、同架构的 `VeroScriptInterop` 及执行后端（`VeroScriptBytecodeVm` 以及可选的 `VeroScriptAsmJit`）配套部署。JNI 桥接层在创建会话前严格校验 Interop ABI 版本（`0x00000102`）。
- **支持的桌面目标**：`win-x64`、`win-x86`、`win-arm64`、`linux-x64`、`linux-arm64`、`macos-x64`、`macos-arm64`。
- **移动平台边界**：桌面 Java SDK 不纳入移动端发行。Android 平台请使用专属的 [Android SDK](../../../../../../../Extensions/Platform/Mobile/VeroScriptAndroid/Resources/Docs/User/zh-CN/index.md)（JNI AAR / Prefab）；iOS 无 JVM 运行时。

## 打包部署与原生加载

将通用 JAR（`veroscript-java-<version>.jar`）与对应平台的原生分类器 JAR 一同加入 classpath。首次加载时，`NativeLoader` 会校验通用包与原生包的元数据契约（`schemaVersion`、`version`、`sourceIdentity`、`interopAbi`、`bridgeAbi`、`jniContract`、`target`）及 SHA-256 清单，将原生库解压到 `<java.io.tmpdir>/veroscript-java/native/<target>/<hash>` 持久化缓存中，并自动释放内置 `stdlib` 与 `localization` 资源，无需修改 `PATH`。

对于自定义部署或本地开发构建，可通过 JVM 系统属性覆盖自动解压：

- `-Dveroscript.native.directory=<dir>` — 直接从 `<dir>` 加载 `VeroScriptInterop` 与 `VeroScriptJava`。
- `-Dveroscript.stdlib.directory=<dir>` — 显式指定标准库搜索目录。

`org.veroscript.VeroScriptRuntime` 提供进程级版本标识、能力查询与本地化 API：

- **标识与 ABI**：`ABI_VERSION`（`0x00000102`）、`abiVersion()`、`version()`、`sdkVersion()`、`platform()`、`standardLibraryDirectory()`。
- **能力查询**：`capabilities()`、`compileCapabilities()`、`supports(long mask)`。
- **本地化**：`language()`、`language(String tag)`、`availableLanguagesJson()`、`translate(String message)`、`loadCatalogs(Path directory)`、`mergeCatalogs(Path directory, boolean overrideExisting)`。

## 快速上手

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

## 会话生命周期、线程模型与包加载

- **显式释放**：`Session`、`Value`、`ScriptPackage`、`ApplicationServices`、`Callable` 与 `NativeService` 均实现 `AutoCloseable`，请始终显式关闭（如使用 `try-with-resources`）。在活动操作内部关闭 `Session` 会抛出 `VeroScriptException`（`Status.BUSY`）。
- **平台线程亲和性**：`Session` 通过 `Checks.platformThread()` 强制要求固定平台线程，并拒绝虚拟线程（抛出 `UnsupportedOperationException`）。每个 `Session` 归属其创建线程，在其他线程调用普通方法会抛出 `VeroScriptException`（`Status.WRONG_THREAD`）。
- **线程安全取消**：`session.requestCancellation()` 是唯一允许在持有线程执行期间从其他线程并发调用的方法。
- **热重载**：通过 `session.hotReloadEnabled(true)` 启用热重载，使用 `session.reload()` 触发重载，并通过 `session.reloadStatus()` 查看事务状态（`Session.ReloadState`：`NONE`、`REJECTED`、`PENDING`、`ROLLED_BACK`、`APPLIED`、`APPLIED_WITH_ERRORS`、`RESET_REQUIRED`）。
- **包与应用**：使用 `ScriptPackage`（`.vsapp` / `.vslib`）配合 `session.loadPackage`、`session.reloadPackage`、`session.buildPackage`，或通过 `session.loadApplication(Path, ApplicationServices)` 加载应用（`ApplicationServices` 选项 JSON 中的路径必须为绝对路径）。

## 源码与 AOT 工具（`VeroScriptJavaTools`）

主机工具归档 `VeroScriptJavaTools`（`veroscript-java-tools-<version>.jar`，主类 `org.veroscript.tools.JavaTools`，无外部 Java 依赖）提供三个独立 CLI 子命令（同时支持 `--help` 与 `--version`）。每次调用传入单个子命令；当 `--classpath` 传入多个路径时，Windows 使用 `;` 分隔，Linux/macOS 使用 `:` 分隔：

```sh
# 1. frontend：解析 Java 17 声明并输出 JSON 语义模型
java -jar veroscript-java-tools-0.8.1.jar frontend --out build/model.json src/Example.java

# 2. bindgen：生成 bindings.json 与 <name>.java（--out <dir> 为必填项）
java -jar veroscript-java-tools-0.8.1.jar bindgen --out build/bindings --package com.example --name VeroScriptBindings src/Example.java

# 3. transpile：转译为 VeroScript 源码并写出 <out>.map.json
java -jar veroscript-java-tools-0.8.1.jar transpile --out build/example.vs --entry Example src/Example.java
```

- **`frontend`**（`--out path`、`--classpath paths`）：解析受支持的 Java 17 声明并输出 JSON 语义模型。
- **`bindgen`**（`--out dir` 必填、`--classpath paths`、`--package name`、`--name name`）：在 `--out` 目录中生成 `bindings.json` 和 `<name>.java`（默认 `VeroScriptBindings`）JNI 注册辅助代码。
- **`transpile`**（`--out path`、`--classpath paths`、`--entry class`、`--host-types qualified,names`）：将受支持的 Java 子集转译为 VeroScript 源码（指定 `--out` 时同步写出 `<out>.map.json`）。对具有明确 `String` 目标类型且当前子集无法表示的 `null` 值（字段/局部初始化、数组元素、赋值、三元表达式、实参或返回），转译阶段会在 Java 源位置直接报错 `VSJT1001` 并抑制脚本与源码映射输出（`new String[n]` 同样拒绝；普通 `String` 与可空类句柄保持支持）。

### Core 原生 Java AOT 三步流程

Core 原生 AOT 分为主机生成、目标原生构建与 Java 宿主加载三步。桌面分发将通用 JAR（`veroscript-java-<version>.jar`）、目标原生 classifier JAR（`veroscript-java-<version>-<target>.jar`）与主机原生 AOT 工具归档（`VeroScriptJavaAotGenerate`）作为各自校验的独立制品提供（`REL-06`）。

1. **在主机上生成 AOT 源码与工程**（输出目录必须尚不存在）：

```sh
VeroScriptJavaAotGenerate main.vs --out build/aot-src
```

   该命令生成 `generated.cpp`、`bootstrap.cpp`、`program.vsbc`、`program.vsapp`、`aot.json`、`VeroScriptAotApplication.java` 与 `CMakeLists.txt`。

2. **使用目标工具链和 CMake 编译目标原生库**（匹配同批 Core 与 Interop ABI `0x00000102` SDK）：

```sh
cmake -S build/aot-src -B build/aot-build -DCMAKE_PREFIX_PATH=/path/to/veroscript-sdk
cmake --build build/aot-build --config Release
```

   产物为目标共享库（Windows 为 `VeroScriptJavaAotProgram.dll`，Linux 为 `libVeroScriptJavaAotProgram.so`，macOS 为 `libVeroScriptJavaAotProgram.dylib`）。

3. **在 Java 宿主中加载目标原生库与 `program.vsapp`**：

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

## 相关文档

- [Interop SDK](../../../../../../../VeroScriptInterop/Resources/Docs/User/zh-CN/index.md)
- [语言适配模块](../../../../../../../Resources/Docs/User/zh-CN/toolchain/source-adapters.md#java)

---

<!-- locale-navigation -->

[English](../en-US/index.md) · [Deutsch](../de-DE/index.md) · [Español](../es-ES/index.md) · [Français](../fr-FR/index.md) · [Italiano](../it-IT/index.md) · [日本語](../ja-JP/index.md) · [한국어](../ko-KR/index.md) · [Português](../pt-BR/index.md) · [Русский](../ru-RU/index.md) · **简体中文** · [繁體中文](../zh-TW/index.md)
