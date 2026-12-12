# VeroScript for React Native (JavaScript & TypeScript Mobile)

Shared pure C++ Turbo Native Module (JSI) for embedding VeroScript in React Native 0.76+ apps on Android (API 26+, `arm64-v8a` / `x86_64`, 16 KiB page alignment) and iOS (15.1+, `arm64` device / `arm64` & `x86_64` simulator) using the Bytecode VM backend.

Both JavaScript and TypeScript mobile consumers resolve to this single verified npm package (`veroscript-react-native`), while desktop Node-API (`veroscript`) and desktop TypeScript tools (`veroscript-typescript`, `VeroScriptTypeScriptTools`) remain unchanged.

## Value & Threading Contracts

- **64-bit Integers**: `int64` and `uint64` values cross the JSI/Codegen boundary as exact decimal strings (`Int64String` / `Uint64String`) and surface as `bigint` via `MobileValue`, preserving full signed/unsigned 64-bit precision beyond IEEE-754 safe integers.
- **Bytes**: Binary payloads cross as standard Base64 (`Base64Bytes`) and surface as `Uint8Array` via `MobileValue.fromBytes()` / `.bytes`.
- **Thread Ownership & Reentrancy**: Each `MobileSession` is bound to its creating JS runtime thread. Direct re-entry on `MobileSession` during a synchronous host callback is rejected; nested script calls must use `MobileCallContext.call()`. Cross-thread notifications use `PostAsyncEvent` / `drainAsyncEvents()`.
- **Clean Teardown**: `MobileSession.close()` and `destroyAllSessions()` (wired to React Native bridge invalidation/reload) release all native sessions and callbacks cleanly.

## Build & Native Wiring (`SDK-01`)

- **JS/TS Package Build**: Run `npm run build` (invoking `scripts/build.mjs`, also executed automatically during `prepack`) to emit the packaged TGZ exports `dist/index.cjs`, `dist/index.mjs`, and `dist/index.d.ts` alongside the `src/` React Native entry points.
- **Android**: `android/build.gradle` and `android/CMakeLists.txt` build the C++17 TurboModule library (`veroscript_react_native`) linked against `VeroScript::VeroScriptInterop` with 16 KiB ELF page alignment (`-Wl,-z,max-page-size=16384`), registered into React Native via `VeroScriptReactNativePackage`.
- **iOS**: `VeroScriptReactNative.podspec` compiles the C++17 bridge (`cpp/`) and Objective-C++ TurboModule wrapper (`ios/VeroScriptReactNative.mm`) with `VS_INTEROP_STATIC=1`, linking `VeroScriptInterop.xcframework` (or `-lVeroScriptInterop`) from `VEROSCRIPT_MOBILE_SDK_DIR`.

## Documentation

- [JavaScript adapter](../../../../Resources/Docs/User/en-US/toolchain/source-adapters.md#javascript) · [TypeScript adapter](../../../../Resources/Docs/User/en-US/toolchain/source-adapters.md#typescript)
- [Maintaining source language adapters](../../../../Resources/Docs/Developer/en-US/source-adapters.md#javascript)
