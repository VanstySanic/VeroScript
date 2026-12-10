# VeroScript for Java

Desktop Java SDK (JDK 17+, `--release 17`), JNI runtime bridge, and source/AOT tools for VeroScript 0.5.1.

`VeroScriptJava` embeds the stable VeroScript Interop C ABI (`0x00000102`, ABI 0.1.2) through JNI, exposing sessions, values, callbacks, host bindings, packages, reflection, and Core-native AOT execution (`AotProgram`). Deploy the common JAR (`veroscript-java-<version>.jar`) alongside the matching platform native classifier JAR (or override paths via `-Dveroscript.native.directory` / `-Dveroscript.stdlib.directory`). The companion `VeroScriptJavaTools` host archive provides `org.veroscript.tools.JavaTools` (`frontend`, `bindgen`, `transpile`) and `VeroScriptJavaAotGenerate`.

## Supported Targets & Mobile Boundary

- **Desktop targets**: `win-x64`, `win-x86`, `win-arm64`, `linux-x64`, `linux-arm64`, `macos-x64`, `macos-arm64` (JDK 17+, bytecode target `--release 17`).
- **Mobile boundary**: The desktop Java SDK is excluded from mobile distributions (`MOBILE_EXCLUSIONS`). Android uses the dedicated `Extensions/Platform/Mobile/VeroScriptAndroid/` JNI AAR/Prefab integration, and iOS has no JVM runtime.

## Documentation

- [Documentation index](Resources/Docs/README.md)
- [User guide](Resources/Docs/User/en-US/index.md) · [Developer guide](Resources/Docs/Developer/en-US/index.md)
- [Language adapters](../../../Resources/Docs/User/en-US/toolchain/source-adapters.md#java) · [Maintaining source language adapters](../../../Resources/Docs/Developer/en-US/source-adapters.md#java)
