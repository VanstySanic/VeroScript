# VeroScript mobile modules

| Module | Source entry | Documentation |
| --- | --- | --- |
| VeroScriptMobile | [README](VeroScriptMobile/README.md) | [Languages and guides](VeroScriptMobile/Resources/Docs/README.md) |
| VeroScriptAndroid | [README](VeroScriptAndroid/README.md) | [Languages and guides](VeroScriptAndroid/Resources/Docs/README.md) |
| VeroScriptIOS | [README](VeroScriptIOS/README.md) | [Languages and guides](VeroScriptIOS/Resources/Docs/README.md) |

## Language SDK and optional mobile modules

In addition to the base Android (`VeroScriptAndroid` AAR/Prefab, API 26+, `arm64-v8a`/`x86_64`, 16 KiB ELF/ZIP aligned) and iOS (`VeroScriptIOS` static XCFramework, iOS 15.0+, `arm64` device and `arm64`/`x86_64` simulator) adapters, VeroScript provides mobile embedding (Bytecode VM backend) and optional mobile SDKs:

- **C# & Visual Basic**: [`VeroScript.CSharp`](../../Language/CSharp/Resources/Docs/User/en-US/mobile.md) and [`VeroScript.VisualBasic`](../../Language/VisualBasic/README.md) (`net10.0-android` API 26+ / `net10.0-ios` iOS 15.0+, matching 4-TFM C# packages and `MobileLibrary` example)
- **Python**: [`VeroScriptPython` mobile user guide](../../Language/Python/Resources/Docs/User/en-US/mobile.md) (unified CPython `3.13` / `3.14` / `3.15` matrix; Android API 26+ / iOS 15.0+)
- **JavaScript & TypeScript (React Native)**: [`VeroScriptJavaScriptMobile` (`veroscript-react-native`)](../../Language/JavaScript/VeroScriptJavaScriptMobile/README.md) (React Native 0.76+, Android API 26+ / iOS 15.1+, `arm64` device and `arm64`/`x86_64` simulator)
- **Lua**: [`VeroScriptLua`](../../Language/Lua/README.md#mobile-embedding-android--ios) (registered `VeroScriptLuaMobileSDK` via `find_package(VeroScriptLua CONFIG REQUIRED)`, Android API 26+ / iOS 15.0+, bundled or relocatable external Lua 5.4)
- **Rust**: [`VeroScriptRust`](../../Language/Rust/README.md#mobile-embedding-android--ios) (`VEROSCRIPT_MOBILE_SDK_DIR`, Android API 26+ / iOS 15.0+; source-tree `MobileEmbedding` sample)
- **Optional P2P & DataChannel (`MOBILE-01`)**: Android (2-ABI 16 KiB) and iOS (3-slice XCFramework) P2P & DataChannel mobile SDKs.
- **Optional Mobile GUI / RmlUi / SDL3 (`MOBILE-03`)**: Android (16 KiB APK with `SDLActivity` Java host sources) and iOS (`VeroScriptIOSGuiApp`) mobile GUI host integration.

Desktop Java (`VeroScriptJava`) is excluded from mobile distributions; Android uses `VeroScriptAndroid` and iOS has no JVM runtime. Mobile targets remain experimental: cross-build, simulator/emulator, and physical-device acceptance are recorded separately (`MOBILE-02`/`MOBILE-04`).
