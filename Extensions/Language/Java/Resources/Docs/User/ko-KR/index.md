# Java SDK

`VeroScriptJava`는 안정적인 VeroScript Interop C ABI(`0x00000102`, ABI 0.1.2)를 위한 공식 데스크톱 Java 어댑터입니다. JDK 17 이상(`--release 17`)을 대상으로 하며 JNI를 통해 Java 호스트에 세션, 타입 값, 호스트 콜백, 패키지, 리플렉션 및 Core 네이티브 AOT 실행을 제공합니다.

## 요구 사항 및 지원 대상

- **Java**: JDK 17 이상(바이트코드 대상 `--release 17`).
- **네이티브 Interop**: 동일한 릴리스와 아키텍처의 `VeroScriptInterop` 및 실행 백엔드(`VeroScriptBytecodeVm` 및 선택적 `VeroScriptAsmJit`)를 함께 배포해야 합니다. JNI 브리지는 세션을 열기 전에 ABI 버전(`0x00000102`)의 정확한 일치를 검증합니다.
- **지원 데스크톱 대상**: `win-x64`, `win-x86`, `win-arm64`, `linux-x64`, `linux-arm64`, `macos-x64`, `macos-arm64`.
- **모바일 경계**: 데스크톱 Java SDK는 모바일 배포에서 제외됩니다. Android에서는 전용 [Android SDK](../../../../../../../Extensions/Platform/Mobile/VeroScriptAndroid/Resources/Docs/User/ko-KR/index.md)(JNI AAR / Prefab)를 사용하며, iOS에는 JVM 런타임이 없습니다.

## 패키징 및 네이티브 로드

공용 JAR(`veroscript-java-<version>.jar`)과 플랫폼에 맞는 네이티브 분류자 JAR을 클래스패스에 추가합니다. 최초 로드 시 `NativeLoader`는 공용/네이티브 메타데이터 계약(`schemaVersion`, `version`, `sourceIdentity`, `interopAbi`, `bridgeAbi`, `jniContract`, `target`)과 SHA-256 목록을 검증하고, 네이티브 라이브러리를 `<java.io.tmpdir>/veroscript-java/native/<target>/<hash>` 영구 캐시에 추출하며, `PATH`를 수정하지 않고 내장 `stdlib` 및 `localization` 자산을 자동으로 배포합니다.

사용자 지정 배포나 로컬 빌드에서는 JVM 시스템 속성으로 자동 추출을 재정의할 수 있습니다.

- `-Dveroscript.native.directory=<dir>` — `<dir>`에서 `VeroScriptInterop` 및 `VeroScriptJava`를 직접 로드합니다.
- `-Dveroscript.stdlib.directory=<dir>` — 표준 라이브러리 검색 디렉터리를 명시적으로 지정합니다.

`org.veroscript.VeroScriptRuntime`은 프로세스 전역 식별, 기능 및 현지화 API를 제공합니다.

- **식별 및 ABI**: `ABI_VERSION`(`0x00000102`), `abiVersion()`, `version()`, `sdkVersion()`, `platform()`, `standardLibraryDirectory()`.
- **기능 확인**: `capabilities()`, `compileCapabilities()`, `supports(long mask)`.
- **현지화**: `language()`, `language(String tag)`, `availableLanguagesJson()`, `translate(String message)`, `loadCatalogs(Path directory)`, `mergeCatalogs(Path directory, boolean overrideExisting)`.

## 빠른 시작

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

## 세션 수명 주기, 스레딩 및 패키지

- **명시적 해제**: `Session`, `Value`, `ScriptPackage`, `ApplicationServices`, `Callable`, `NativeService`는 모두 `AutoCloseable`을 구현합니다. 항상 `try-with-resources` 등으로 명시적으로 닫으세요. 작업이 진행 중인 `Session`을 닫으면 `VeroScriptException`(`Status.BUSY`)이 발생합니다.
- **플랫폼 스레드 친화성**: `Session`은 `Checks.platformThread()`를 통해 플랫폼 스레드를 강제하며 가상 스레드에서는 `UnsupportedOperationException`을 발생시킵니다. 각 `Session`은 생성한 플랫폼 스레드에 종속되며, 다른 스레드에서 일반 메서드를 호출하면 `VeroScriptException`(`Status.WRONG_THREAD`)이 발생합니다.
- **스레드 안전 취소**: 소유 스레드가 실행 중일 때 다른 스레드에서 동시에 호출할 수 있는 메서드는 `session.requestCancellation()`뿐입니다.
- **핫 리로드**: `session.hotReloadEnabled(true)`로 활성화하고 `session.reload()`로 갱신하며, `session.reloadStatus()`로 트랜잭션 상태(`Session.ReloadState`: `NONE`, `REJECTED`, `PENDING`, `ROLLED_BACK`, `APPLIED`, `APPLIED_WITH_ERRORS`, `RESET_REQUIRED`)를 확인합니다.
- **패키지 및 애플리케이션**: `.vsapp` / `.vslib` 패키지에는 `ScriptPackage`(`session.loadPackage`, `session.reloadPackage`, `session.buildPackage`)를 사용하고, 패키징된 애플리케이션은 `session.loadApplication(Path, ApplicationServices)`로 로드합니다(`ApplicationServices` 옵션 JSON의 경로는 절대 경로여야 합니다).

## 소스 및 AOT 도구 (`VeroScriptJavaTools`)

호스트용 `VeroScriptJavaTools` 아카이브(`veroscript-java-tools-<version>.jar`, 메인 클래스 `org.veroscript.tools.JavaTools`, 외부 Java 의존성 없음)는 세 가지 CLI 하위 명령(`--help`, `--version` 포함)을 제공합니다.

```sh
java -cp "veroscript-java-0.5.1.jar:veroscript-java-tools-0.5.1.jar" org.veroscript.tools.JavaTools \
  frontend|bindgen|transpile [options] sources.java...
```

- **`frontend`** (`--out path`, `--classpath paths`): 지원되는 Java 17 선언을 파싱해 JSON 의미 모델을 출력합니다.
- **`bindgen`** (`--out dir`, `--classpath paths`, `--package name`, `--name name`): `--out` 디렉터리에 `bindings.json`과 `<name>.java`(기본값 `VeroScriptBindings`) JNI 등록 도우미를 생성합니다.
- **`transpile`** (`--out path`, `--classpath paths`, `--entry class`, `--host-types qualified,names`): 지원되는 Java 부분집합을 VeroScript 0.5.1 소스로 변환합니다(`--out` 지정 시 `<out>.map.json`도 함께 생성).

Core 네이티브 AOT의 경우 호스트 도구 `VeroScriptJavaAotGenerate`가 VeroScript 프로그램을 대상 네이티브 라이브러리와 일치하는 `.vsapp` 패키지로 컴파일합니다. 런타임에서는 `org.veroscript.AotProgram`으로 `Session`에 연결합니다.

```java
try (Session session = new Session()) {
	AotProgram.loadApplication(session, Path.of("libprogram.so"), Path.of("program.vsapp")).orThrow();
	session.run().orThrow();
}
```

## 관련 문서

- [Interop SDK](../../../../../../../VeroScriptInterop/Resources/Docs/User/ko-KR/index.md)
- [언어 어댑터](../../../../../../../Resources/Docs/User/ko-KR/toolchain/source-adapters.md#java)

---

<!-- locale-navigation -->

[English](../en-US/index.md) · [Français](../fr-FR/index.md) · [日本語](../ja-JP/index.md) · **한국어** · [简体中文](../zh-CN/index.md) · [繁體中文](../zh-TW/index.md)
