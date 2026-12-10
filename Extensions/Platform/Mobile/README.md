# VeroScript mobile modules

| Module | Source entry | Documentation |
| --- | --- | --- |
| VeroScriptMobile | [README](VeroScriptMobile/README.md) | [Languages and guides](VeroScriptMobile/Resources/Docs/README.md) |
| VeroScriptAndroid | [README](VeroScriptAndroid/README.md) | [Languages and guides](VeroScriptAndroid/Resources/Docs/README.md) |
| VeroScriptIOS | [README](VeroScriptIOS/README.md) | [Languages and guides](VeroScriptIOS/Resources/Docs/README.md) |

## Language SDK mobile embedding (0.5.1)

In addition to the native Android (`VeroScriptAndroid` AAR/Prefab, 16 KiB ELF/ZIP aligned) and iOS (`VeroScriptIOS` static XCFramework) adapters, VeroScript 0.5.1 supports mobile embedding (Bytecode VM backend, Android API 26+ `arm64-v8a`/`x86_64` with 16 KiB page alignment, iOS 15.0+ `arm64` device & simulator) across these language SDKs:

- **C# & Visual Basic**: [`VeroScript.CSharp`](../../Language/CSharp/Resources/Docs/User/en-US/mobile.md) and [`VeroScript.VisualBasic`](../../Language/VisualBasic/README.md) (`net10.0-android` / `net10.0-ios`)
- **Python**: [`VeroScriptPython`](../../Language/Python/Resources/Docs/Developer/en-US/mobile.md)
- **JavaScript & TypeScript (React Native)**: [`VeroScriptJavaScriptMobile` (`veroscript-react-native`)](../../Language/JavaScript/VeroScriptJavaScriptMobile/README.md)
- **Lua**: [`VeroScriptLua`](../../Language/Lua/README.md#mobile-embedding-android--ios) (`VEROSCRIPT_LUA_STATIC=ON`)
- **Rust**: [`VeroScriptRust`](../../Language/Rust/README.md#mobile-embedding-android--ios) (`VEROSCRIPT_MOBILE_SDK_DIR`)

Desktop Java (`VeroScriptJava`) is excluded from mobile distributions; Android uses `VeroScriptAndroid` and iOS has no JVM runtime.
