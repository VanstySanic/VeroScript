# Java SDK

`VeroScriptJava` — официальный настольный адаптер Java для стабильного C ABI VeroScript Interop (`0x00000102`, ABI 0.1.2). Он ориентирован на JDK 17 или новее (`--release 17`) и связывает Java-хосты с сессиями VeroScript, типизированными значениями, обратными вызовами хоста, пакетами, рефлексией и нативным AOT-выполнением ядра через JNI.

## Требования и целевые платформы

- **Java**: JDK 17 или новее (целевой уровень байт-кода `--release 17`).
- **Нативный Interop**: разверните соответствующие `VeroScriptInterop` и бэкенд выполнения (`VeroScriptBytecodeVm` и опционально `VeroScriptAsmJit`) из того же выпуска VeroScript и для той же архитектуры. JNI-мост проверяет точную совместимость Interop ABI (`0x00000102`) перед открытием сессии.
- **Поддерживаемые настольные платформы**: `win-x64`, `win-x86`, `win-arm64`, `linux-x64`, `linux-arm64`, `macos-x64`, `macos-arm64`.
- **Граница мобильных платформ**: этот настольный Java SDK не является мобильным дистрибутивом. Для Android используйте выделенный [Android SDK](../../../../../../../Extensions/Platform/Mobile/VeroScriptAndroid/Resources/Docs/User/ru-RU/index.md) (JNI AAR / Prefab); на iOS среда выполнения JVM отсутствует.

## Упаковка и загрузка нативных библиотек

Добавьте общий JAR (`veroscript-java-<version>.jar`) и соответствующий платформенный нативный classifier JAR в classpath. При первой загрузке `NativeLoader` проверяет контракт метаданных между общим и нативным пакетами (`schemaVersion`, `version`, `sourceIdentity`, `interopAbi`, `bridgeAbi`, `jniContract`, `target`) и опись SHA-256, извлекает нативные библиотеки в постоянный кэш `<java.io.tmpdir>/veroscript-java/native/<target>/<hash>` и автоматически распаковывает встроенные ресурсы `stdlib` и `localization` без изменения `PATH`.

Для нестандартных развёртываний или локальных сборок автоматическое извлечение можно переопределить системными свойствами JVM:

- `-Dveroscript.native.directory=<dir>` — загружает `VeroScriptInterop` и `VeroScriptJava` напрямую из `<dir>`.
- `-Dveroscript.stdlib.directory=<dir>` — переопределяет каталог поиска стандартной библиотеки.

`org.veroscript.VeroScriptRuntime` предоставляет общепроцессные API идентификации, возможностей и локализации:

- **Идентификация и ABI**: `ABI_VERSION` (`0x00000102`), `abiVersion()`, `version()`, `sdkVersion()`, `platform()`, `standardLibraryDirectory()`.
- **Возможности**: `capabilities()`, `compileCapabilities()`, `supports(long mask)`.
- **Локализация**: `language()`, `language(String tag)`, `availableLanguagesJson()`, `translate(String message)`, `loadCatalogs(Path directory)`, `mergeCatalogs(Path directory, boolean overrideExisting)`.

## Быстрый старт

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

## Жизненный цикл сессии, потоки и пакеты

- **Явное освобождение ресурсов**: `Session`, `Value`, `ScriptPackage`, `ApplicationServices`, `Callable` и `NativeService` реализуют `AutoCloseable`. Всегда закрывайте их явно (например, через `try-with-resources`). Закрытие `Session` во время активной операции выбрасывает `VeroScriptException` (`Status.BUSY`).
- **Привязка к платформенному потоку**: `Session` требует платформенный поток через `Checks.platformThread()` и отклоняет виртуальные потоки с `UnsupportedOperationException`. Каждая `Session` принадлежит создавшему её платформенному потоку; вызов обычных методов из любого другого потока выбрасывает `VeroScriptException` (`Status.WRONG_THREAD`).
- **Потокобезопасная отмена**: `session.requestCancellation()` — единственный метод, который допускается вызывать конкурентно из другого потока, пока поток-владелец выполняет код.
- **Горячая перезагрузка**: включите горячую перезагрузку через `session.hotReloadEnabled(true)`, запускайте обновления через `session.reload()` и проверяйте транзакционное состояние через `session.reloadStatus()` (`Session.ReloadState`: `NONE`, `REJECTED`, `PENDING`, `ROLLED_BACK`, `APPLIED`, `APPLIED_WITH_ERRORS`, `RESET_REQUIRED`).
- **Пакеты и приложения**: используйте `ScriptPackage` (`.vsapp` / `.vslib`) с `session.loadPackage`, `session.reloadPackage` и `session.buildPackage` либо загружайте упакованные приложения через `session.loadApplication(Path, ApplicationServices)` (пути в JSON-параметрах `ApplicationServices` должны быть абсолютными).

## Инструменты исходного кода и AOT (`VeroScriptJavaTools`)

Хостовый архив `VeroScriptJavaTools` (`veroscript-java-tools-<version>.jar`, главный класс `org.veroscript.tools.JavaTools`, без внешних зависимостей Java) предоставляет три отдельные подкоманды (также поддерживаются `--help` и `--version`). Передавайте по одной подкоманде за запуск; при передаче нескольких путей в `--classpath` разделяйте их символом `;` в Windows и `:` в Linux/macOS:

```sh
# 1. frontend: parse Java 17 declarations into a JSON semantic model
java -jar veroscript-java-tools-0.8.1.jar frontend --out build/model.json src/Example.java

# 2. bindgen: emit bindings.json and <name>.java (--out <dir> is required)
java -jar veroscript-java-tools-0.8.1.jar bindgen --out build/bindings --package com.example --name VeroScriptBindings src/Example.java

# 3. transpile: emit VeroScript source and <out>.map.json
java -jar veroscript-java-tools-0.8.1.jar transpile --out build/example.vs --entry Example src/Example.java
```

- **`frontend`** (`--out path`, `--classpath paths`): разбирает поддерживаемые объявления Java 17 в семантическую JSON-модель.
- **`bindgen`** (`--out dir` обязателен, `--classpath paths`, `--package name`, `--name name`): генерирует `bindings.json` и вспомогательный файл JNI-регистрации `<name>.java` (по умолчанию `VeroScriptBindings`) в каталоге `--out`.
- **`transpile`** (`--out path`, `--classpath paths`, `--entry class`, `--host-types qualified,names`): преобразует поддерживаемое подмножество Java в исходный код VeroScript (и записывает `<out>.map.json`, если указан `--out`). Неподдерживаемые значения `null` в целевом контексте `String` (инициализаторы полей/локальных переменных, элементы массивов, присваивания, тернарные выражения, аргументы или возвращаемые значения) завершают транспиляцию ошибкой с диагностикой `VSJT1001` с указанием позиции в исходном коде Java и подавляют вывод скрипта и карты исходного кода (`new String[n]` также отклоняется; обычные значения `String` и nullable-классы по-прежнему поддерживаются).

### Трёхэтапный нативный AOT-процесс ядра для Java

Нативный AOT ядра разделяет генерацию кода на хосте, нативную компиляцию под целевую платформу и загрузку в Java-хосте. Настольный дистрибутив поставляет общий JAR (`veroscript-java-<version>.jar`), нативный classifier JAR для целевой платформы (`veroscript-java-<version>-<target>.jar`) и хостовый архив нативного AOT-инструмента (`VeroScriptJavaAotGenerate`) как отдельные проверенные артефакты (`REL-06`).

1. **Сгенерируйте AOT-исходники на хосте** (выходной каталог не должен существовать заранее):

```sh
VeroScriptJavaAotGenerate main.vs --out build/aot-src
```

   Команда создаёт `generated.cpp`, `bootstrap.cpp`, `program.vsbc`, `program.vsapp`, `aot.json`, `VeroScriptAotApplication.java` и `CMakeLists.txt`.

2. **Скомпилируйте целевую нативную библиотеку с помощью CMake**, используя соответствующий целевой тулчейн и VeroScript SDK (Core + Interop ABI `0x00000102`):

```sh
cmake -S build/aot-src -B build/aot-build -DCMAKE_PREFIX_PATH=/path/to/veroscript-sdk
cmake --build build/aot-build --config Release
```

   В результате создаётся целевая разделяемая библиотека (`VeroScriptJavaAotProgram.dll` в Windows, `libVeroScriptJavaAotProgram.so` в Linux или `libVeroScriptJavaAotProgram.dylib` в macOS).

3. **Загрузите скомпилированную библиотеку и `program.vsapp` из Java-хоста**:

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

## Связанная документация

- [Interop SDK](../../../../../../../VeroScriptInterop/Resources/Docs/User/ru-RU/index.md)
- [Языковые адаптеры](../../../../../../../Resources/Docs/User/ru-RU/toolchain/source-adapters.md#java)

---

<!-- locale-navigation -->

[English](../en-US/index.md) · [Deutsch](../de-DE/index.md) · [Español](../es-ES/index.md) · [Français](../fr-FR/index.md) · [Italiano](../it-IT/index.md) · [日本語](../ja-JP/index.md) · [한국어](../ko-KR/index.md) · [Português](../pt-BR/index.md) · **Русский** · [简体中文](../zh-CN/index.md) · [繁體中文](../zh-TW/index.md)
