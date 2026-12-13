# Sprachadapter

Verwenden Sie die Release-Sammlung für Ihre VeroScript-Version, um Downloads für Ihr Host-Betriebssystem und Ihre Architektur auszuwählen. Für native Einbettung beschaffen Sie das passende [Interop-SDK](../../../../../VeroScriptInterop/Resources/Docs/User/de-DE/index.md) und die [Bytecode VM](../../../../../Modules/Execution/VeroScriptBytecodeVm/Resources/Docs/User/de-DE/index.md), soweit vom Adapter benötigt. Das [WebAssembly-SDK](../../../../../Extensions/Platform/WebAssembly/Resources/Docs/User/de-DE/index.md) ist separat erhältlich.

<a id="javascript"></a>

## JavaScript

Verwenden Sie Node.js 18 oder neuer. Wählen Sie das `veroscript`-npm-Tarball für Ihren Node.js-Prozess und installieren Sie die heruntergeladene Datei mit `npm install`. Das Paket enthält das Node-API-8-Addon und die passende native Interop-Bibliothek. Importieren Sie `veroscript`, um `Session` einschließlich `loadSource`, `run` und `close` zu nutzen.

Verwenden Sie den Einstiegspunkt `veroscript/tools` oder `veroscript-js` für Analyse, Transpilierung und Bindungsgenerierung. Diese drei Werkzeuge verwenden TypeScript 5.9.x als Parser. Für AOT verwenden Sie den Host-Compiler `veroscript-js-aot` oder übergeben dessen Pfad an `veroscript-js aot` mit `--compiler`.

Der Befehl `veroscript-js transpile` validiert seine Ausgabe standardmäßig mit dem nativen SDK. Verwenden Sie `--no-check` für reine Quellkonvertierung. `bindgen --catalog` benötigt ebenfalls das native SDK.

Für Mobile-Einbettung unter Android (API 26+, `arm64-v8a` / `x86_64`, 16-KiB-Seitenausrichtung) und iOS (15.1+, `arm64`-Gerät sowie `arm64`-/ `x86_64`-Simulator) installieren Sie das gemeinsame `veroscript-react-native`-Tarball (`VeroScriptJavaScriptMobile`) für das React-Native-0.76+-Turbo-Native-Module (JSI) mit dem Bytecode-VM-Backend. Das Tarball bündelt `dist/index.cjs`, `dist/index.mjs` und `dist/index.d.ts`-TypeScript-Deklarationen, bewahrt `bytes` (`Uint8Array`) gegenüber `string` im Roundtrip (einschließlich NUL-/High-Bytes und Base64-ähnlichem Text) und bereinigt native Sitzungen bei Invalidierung oder Neuladen der React-Native-Instanz (`SDK-01`). Unter Android verweisen Sie die Gradle-Eigenschaft `veroscriptInteropSdkDir` oder die Umgebungsvariable `VEROSCRIPT_MOBILE_SDK_DIR` auf das passende mobile Interop-SDK; unter iOS registrieren und verknüpfen Sie das passende mobile Interop-SDK über `VeroScriptReactNative.podspec`. Mobile-Ziele bleiben experimentell; prüfen Sie diese auf Zielsimulatoren/-emulatoren und physischen Geräten.

<a id="typescript"></a>

## TypeScript

Verwenden Sie Node.js 18.3 oder neuer. Installieren Sie das portable `veroscript-typescript`-npm-Tarball. Für Desktop-Einbettung installieren Sie zusätzlich das passende native `veroscript`-Tarball derselben Version und desselben Hosts. Für Android- und iOS-Mobile-Einbettung verwenden Sie die direkt in `veroscript-react-native` gebündelten TypeScript-Deklarationen (`dist/index.d.ts`); die Desktop-Node-Werkzeuge `veroscript-typescript` bleiben ein optionales Host-Paket. Die Einstiegspunkte für Frontend, Transpiler und Bindungsgenerator arbeiten unabhängig von der nativen Runtime. Verwenden Sie die Modulauflösung `NodeNext` für Node.js-Projekte.

`vs-typescript aot` nimmt eine `.vs`-Eingabe sowie eine mit `--generator` übergebene Host-Datei `VeroScriptTypeScriptAot` entgegen. Verwenden Sie das passende TypeScript-Tools-Archiv, sofern es für Ihren Host aufgeführt ist.

Die Host-Deklarationen verwenden TypeScript-5.0-Syntax.

<a id="lua"></a>

## Lua

Entpacken Sie das Lua-SDK-Archiv für Ihren Host und verwenden Sie PUC Lua 5.4 mit vorzeichenbehafteten 64-Bit-Ganzzahlen und Gleitkommazahlen mit doppelter Genauigkeit. Fügen Sie den Pfad `share/lua/5.4/?.lua` zu `LUA_PATH` und das native Modulmuster (etwa `lib/lua/5.4/?.dll` oder `lib/lua/5.4/?.so`) zu `LUA_CPATH` hinzu und laden Sie anschließend `require("veroscript")`. Verwenden Sie unter Windows `bin/VeroScriptLuaInterpreter.exe` aus dem SDK, damit Interpreter und Modul dieselbe Lua-DLL verwenden.

Für Mobile-Einbettung unter Android (API 26+, `arm64-v8a` / `x86_64`, 16-KiB-ELF-Seitenausrichtung über `-Wl,-z,max-page-size=16384`) und iOS (15.0+, `arm64`-Gerät sowie `arm64`-/`x86_64`-Simulator) binden Sie das registrierte plattformspezifische Archiv `VeroScriptLuaMobileSDK` über `find_package(VeroScriptLua CONFIG REQUIRED)` ein (unterstützt sowohl gebündeltes Lua 5.4 als auch verschiebbare externe PUC-Lua-5.4-Installationen, `SDK-03`), verknüpfen `VeroScript::VeroScriptLua` und registrieren das Modul in jedem `lua_State*` über `luaL_requiref(L, "veroscript", luaopen_veroscript, 0)` oder `veroscript_lua_register_module(L, stdlib_dir, localization_dir)`. Das Erstellen aus dem Quellcode (`-DVEROSCRIPT_LUA_STATIC=ON`) wird im Entwicklerhandbuch behandelt.

Führen Sie `lua "<sdk>/share/lua/5.4/vs-lua.lua"` mit `check`, `transpile` oder `bindgen` für Lua-Quellcode aus. Diese Werkzeuge verwenden Lua 5.4. Der CMake-AOT-Helfer benötigt zusätzlich eine passende VeroScript-CLI, und native Ausgabe erfordert einen C++-Compiler.

<a id="rust"></a>

## Rust

Verwenden Sie Rust 1.85 oder neuer. Entpacken Sie das portable Cargo-SDK und binden Sie `VeroScriptRust` als Pfadabhängigkeit ein. Fügen Sie das passende native Interop-SDK hinzu und setzen Sie `VEROSCRIPT_INTEROP_LIB_DIR` auf dessen Bibliotheksverzeichnis. Eine explizite Variable `VEROSCRIPT_INTEROP_STATIC_ARCHIVE` wählt ein bestimmtes statisches Archiv aus. Die einzelnen `.crate`-Dateien verwenden das Registry-Archivformat von Cargo.

Für Mobile-Einbettung unter Android (`aarch64-linux-android` / `arm64-v8a`, `x86_64-linux-android` / `x86_64`, API 26+) und iOS (`aarch64-apple-ios`, `aarch64-apple-ios-sim`, `x86_64-apple-ios`, iOS 15.0+) mit dem Bytecode-VM-Backend setzen Sie `VEROSCRIPT_MOBILE_SDK_DIR` auf das entpackte Verzeichnis des mobilen Interop-SDKs. `veroscript-sys` wählt den passenden Slice aus und verknüpft den statischen Abschluss (`VeroScriptInterop`, `VeroScriptCpp`, `VeroScriptBytecodeVm`, `VeroScript`) zusammen mit der Ziel-C++-Runtime (`c++_shared` unter Android, `c++` unter iOS). Paketieren Sie unter Android die passende `libc++_shared.so`, übergeben Sie `-Wl,-z,max-page-size=16384` und wahren Sie die 16-KiB-ELF-/ZIP-Ausrichtung. Das Beispiel-Crate `MobileEmbedding` befindet sich im Quellbaum unter `Extensions/Language/Rust/Resources/Examples/MobileEmbedding/Cargo.toml` (nicht im portablen `.crate`-Release-Archiv).

Führen Sie im entpackten Cargo-Workspace `cargo --config .cargo/config.toml install --offline --locked --path VeroScriptRustTools` aus, um `veroscript-rust` zu installieren. Es kann Rust-Quellcode prüfen, Bindungen generieren oder unterstützten Rust-Quellcode transpilieren. Der Befehl `aot` benötigt zusätzlich einen Host-`--generator` und ein Bereitstellungs-`--target`.

<a id="visual-basic"></a>

## Visual Basic

Fügen Sie `VeroScript.VisualBasic` aus den Release-NuGet-Paketen zusammen mit dem passenden vereinheitlichten 4-TFM-Paket `VeroScript.CSharp` (`net8.0`, `net9.0`, `net10.0-android`, `net10.0-ios`) im Feed hinzu. Die paketierte Bibliothek unterstützt sowohl Desktop (`.NET 8` und `.NET 9`) als auch Mobile (`net10.0-android` für Android API 26+ `arm64-v8a` / `x86_64` und `net10.0-ios` für iOS 15.0+ `arm64`-Gerät und -Simulator) mit Interop-ABI `0x00000102`; siehe das Beispielprojekt `MobileLibrary` unter `Extensions/Language/VisualBasic/Resources/Examples/MobileLibrary/MobileLibrary.vbproj`. Verwenden Sie auf dem Desktop das passende native Interop-SDK und setzen Sie bei Bedarf `VEROSCRIPT_INTEROP_LIBRARY` auf dessen absoluten Bibliothekspfad. Das Beispiel zur Quelleinbettung akzeptiert eine kompatible VM-Bibliothek als erstes Argument.

Installieren Sie das NuGet-Paket `VeroScript.VisualBasicTools` als .NET-Tool, um `vs-vb` mit `analyze`, `bind`, `transpile` und `aot` zu erhalten. AOT benötigt die passende ausführbare Runtime-Datei über `--runtime`. Das generierte Projekt nutzt standardmäßig `net8.0`. Verwenden Sie `--target-framework`, falls die Host-Projekte ein anderes kompatibles Framework erfordern.

<a id="java"></a>

## Java

Verwenden Sie JDK 17 oder neuer (`--release 17`). Entpacken Sie das Desktop-Java-SDK-Archiv für Ihren Host (`win-x64`, `win-x86`, `win-arm64`, `linux-x64`, `linux-arm64`, `macos-x64`, `macos-arm64`) und stellen Sie das gemeinsame JAR zusammen mit dem passenden nativen Classifier-JAR bereit (oder explizite native Interop-`0x00000102`- und Bytecode-VM-Bibliotheken). Das begleitende Host-Archiv `VeroScriptJavaTools` liefert Frontend, BindGen, Transpiler und AOT-Emitter. Dieses Desktop-Java-SDK ist keine mobile Distribution: Verwenden Sie für Android das dedizierte [Android-SDK](../../../../../Extensions/Platform/Mobile/VeroScriptAndroid/Resources/Docs/User/de-DE/index.md); iOS besitzt keine JVM-Runtime. Siehe den [Java-SDK-Leitfaden](../../../../../Extensions/Language/Java/Resources/Docs/User/de-DE/index.md).

<!-- docs-navigation -->

---

[en-US](../../en-US/toolchain/source-adapters.md) · [de-DE](source-adapters.md) · [es-ES](../../es-ES/toolchain/source-adapters.md) · [fr-FR](../../fr-FR/toolchain/source-adapters.md) · [it-IT](../../it-IT/toolchain/source-adapters.md) · [ja-JP](../../ja-JP/toolchain/source-adapters.md) · [ko-KR](../../ko-KR/toolchain/source-adapters.md) · [pt-BR](../../pt-BR/toolchain/source-adapters.md) · [ru-RU](../../ru-RU/toolchain/source-adapters.md) · [zh-CN](../../zh-CN/toolchain/source-adapters.md) · [zh-TW](../../zh-TW/toolchain/source-adapters.md)
