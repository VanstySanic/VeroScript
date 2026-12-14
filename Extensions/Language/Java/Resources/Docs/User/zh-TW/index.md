# Java SDK

`VeroScriptJava` 是面向穩定 VeroScript Interop C ABI（`0x00000102`，ABI 0.1.2）的官方桌面 Java 適配模組。它以 JDK 17 及以上版本（`--release 17`）為目標，透過 JNI 向 Java 宿主提供工作階段、強型別值、宿主回呼、套件載入、反射與 Core 原生 AOT 執行能力。

## 環境需求與支援目標

- **Java**：JDK 17 及以上版本（位元組碼目標 `--release 17`）。
- **原生 Interop**：需與同版本、同架構的 `VeroScriptInterop` 及執行後端（`VeroScriptBytecodeVm` 以及選用的 `VeroScriptAsmJit`）配套部署。JNI 橋接層在建立工作階段前會嚴格校驗 Interop ABI 版本（`0x00000102`）。
- **支援的桌面目標**：`win-x64`、`win-x86`、`win-arm64`、`linux-x64`、`linux-arm64`、`macos-x64`、`macos-arm64`。
- **行動平台邊界**：桌面 Java SDK 不納入行動端發行。Android 平台請使用專屬的 [Android SDK](../../../../../../../Extensions/Platform/Mobile/VeroScriptAndroid/Resources/Docs/User/zh-TW/index.md)（JNI AAR / Prefab）；iOS 無 JVM 執行環境。

## 封裝部署與原生載入

將共用 JAR（`veroscript-java-<version>.jar`）與對應平台的原生分類器 JAR 一同加入 classpath。首次載入時，`NativeLoader` 會驗證共用套件與原生套件的中繼資料契約（`schemaVersion`、`version`、`sourceIdentity`、`interopAbi`、`bridgeAbi`、`jniContract`、`target`）及 SHA-256 清單，將原生程式庫解壓至 `<java.io.tmpdir>/veroscript-java/native/<target>/<hash>` 持久化快取中，並自動釋放內建 `stdlib` 與 `localization` 資源，無需修改 `PATH`。

對於自訂部署或本機開發建置，可透過 JVM 系統屬性覆寫自動解壓：

- `-Dveroscript.native.directory=<dir>` — 直接從 `<dir>` 載入 `VeroScriptInterop` 與 `VeroScriptJava`。
- `-Dveroscript.stdlib.directory=<dir>` — 明確指定標準程式庫搜尋目錄。

`org.veroscript.VeroScriptRuntime` 提供行程層級的版本識別、能力查詢與在地化 API：

- **識別與 ABI**：`ABI_VERSION`（`0x00000102`）、`abiVersion()`、`version()`、`sdkVersion()`、`platform()`、`standardLibraryDirectory()`。
- **能力查詢**：`capabilities()`、`compileCapabilities()`、`supports(long mask)`。
- **在地化**：`language()`、`language(String tag)`、`availableLanguagesJson()`、`translate(String message)`、`loadCatalogs(Path directory)`、`mergeCatalogs(Path directory, boolean overrideExisting)`。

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

## 工作階段生命週期、執行緒模型與套件載入

- **明確釋放**：`Session`、`Value`、`ScriptPackage`、`ApplicationServices`、`Callable` 與 `NativeService` 皆實作 `AutoCloseable`，請務必明確關閉（例如使用 `try-with-resources`）。在進行中的操作內部關閉 `Session` 會擲出 `VeroScriptException`（`Status.BUSY`）。
- **平台執行緒親和性**：`Session` 透過 `Checks.platformThread()` 強制要求固定平台執行緒，並拒絕虛擬執行緒（擲出 `UnsupportedOperationException`）。每個 `Session` 歸屬其建立執行緒，於其他執行緒呼叫一般方法會擲出 `VeroScriptException`（`Status.WRONG_THREAD`）。
- **執行緒安全取消**：`session.requestCancellation()` 是唯一允許在擁有執行緒執行期間由其他執行緒並行呼叫的方法。
- **熱重載**：透過 `session.hotReloadEnabled(true)` 啟用熱重載，使用 `session.reload()` 觸發更新，並以 `session.reloadStatus()` 檢查交易狀態（`Session.ReloadState`：`NONE`、`REJECTED`、`PENDING`、`ROLLED_BACK`、`APPLIED`、`APPLIED_WITH_ERRORS`、`RESET_REQUIRED`）。
- **套件與應用程式**：使用 `ScriptPackage`（`.vsapp` / `.vslib`）搭配 `session.loadPackage`、`session.reloadPackage`、`session.buildPackage`，或以 `session.loadApplication(Path, ApplicationServices)` 載入應用程式（`ApplicationServices` 選項 JSON 中的路徑須為絕對路徑）。

## 原始碼與 AOT 工具（`VeroScriptJavaTools`）

主機工具封存檔 `VeroScriptJavaTools`（`veroscript-java-tools-<version>.jar`，主類別 `org.veroscript.tools.JavaTools`，無外部 Java 相依）提供三個獨立 CLI 子命令（亦支援 `--help` 與 `--version`）。每次呼叫僅傳入單一子命令；當 `--classpath` 傳入多個路徑時，Windows 使用 `;` 分隔，Linux/macOS 使用 `:` 分隔：

```sh
# 1. frontend：解析 Java 17 宣告並輸出 JSON 語意模型
java -jar veroscript-java-tools-0.8.1.jar frontend --out build/model.json src/Example.java

# 2. bindgen：產生 bindings.json 與 <name>.java（--out <dir> 為必填項）
java -jar veroscript-java-tools-0.8.1.jar bindgen --out build/bindings --package com.example --name VeroScriptBindings src/Example.java

# 3. transpile：轉譯為 VeroScript 原始碼並寫出 <out>.map.json
java -jar veroscript-java-tools-0.8.1.jar transpile --out build/example.vs --entry Example src/Example.java
```

- **`frontend`**（`--out path`、`--classpath paths`）：解析受支援的 Java 17 宣告並輸出 JSON 語意模型。
- **`bindgen`**（`--out dir` 必填、`--classpath paths`、`--package name`、`--name name`）：於 `--out` 目錄輸出 `bindings.json` 與 `<name>.java`（預設 `VeroScriptBindings`）JNI 註冊輔助程式碼。
- **`transpile`**（`--out path`、`--classpath paths`、`--entry class`、`--host-types qualified,names`）：將受支援的 Java 子集轉譯為 VeroScript 原始碼（指定 `--out` 時一併寫出 `<out>.map.json`）。對於明確 `String` 目標型別且子集無法表示的 `null` 值（欄位／區域初始化、陣列元素、賦值、三元運算式、引數或回傳），轉譯階段會於 Java 原始碼位置直接報錯 `VSJT1001` 並抑制腳本與原始碼映射輸出（`new String[n]` 亦會拒絕；一般 `String` 與可空類別控制碼維持支援）。

### Core 原生 Java AOT 三步驟流程

Core 原生 AOT 區分為主機產生、目標原生建置與 Java 宿主載入三步。桌面散佈將通用 JAR（`veroscript-java-<version>.jar`）、目標原生 classifier JAR（`veroscript-java-<version>-<target>.jar`）與主機原生 AOT 工具封存檔（`VeroScriptJavaAotGenerate`）作為各自校驗的獨立製品提供（`REL-06`）。

1. **於主機產生 AOT 原始碼與專案**（輸出目錄須尚不存在）：

```sh
VeroScriptJavaAotGenerate main.vs --out build/aot-src
```

   輸出 `generated.cpp`、`bootstrap.cpp`、`program.vsbc`、`program.vsapp`、`aot.json`、`VeroScriptAotApplication.java` 與 `CMakeLists.txt`。

2. **以目標工具鏈與 CMake 編譯目標原生程式庫**（搭配同批 Core 與 Interop ABI `0x00000102` SDK）：

```sh
cmake -S build/aot-src -B build/aot-build -DCMAKE_PREFIX_PATH=/path/to/veroscript-sdk
cmake --build build/aot-build --config Release
```

   產出目標共享程式庫（Windows 為 `VeroScriptJavaAotProgram.dll`，Linux 為 `libVeroScriptJavaAotProgram.so`，macOS 為 `libVeroScriptJavaAotProgram.dylib`）。

3. **於 Java 宿主載入目標原生程式庫與 `program.vsapp`**：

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

## 相關文件

- [Interop SDK](../../../../../../../VeroScriptInterop/Resources/Docs/User/zh-TW/index.md)
- [語言適配模組](../../../../../../../Resources/Docs/User/zh-TW/toolchain/source-adapters.md#java)

---

<!-- locale-navigation -->

[English](../en-US/index.md) · [Deutsch](../de-DE/index.md) · [Español](../es-ES/index.md) · [Français](../fr-FR/index.md) · [Italiano](../it-IT/index.md) · [日本語](../ja-JP/index.md) · [한국어](../ko-KR/index.md) · [Português](../pt-BR/index.md) · [Русский](../ru-RU/index.md) · [简体中文](../zh-CN/index.md) · **繁體中文**
