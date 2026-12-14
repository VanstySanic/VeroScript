# Pflege der Quellsprachadapter

Verwenden Sie diese Einstiegspunkte für Builds aus `Extensions/Language`. Halten Sie den [Verbraucherleitfaden](../../User/de-DE/toolchain/source-adapters.md) mit den exportierten Paket- und CLI-Schnittstellen synchron. Die Produktregistrierung ist unabhängig von den Versionen des Quellprojekts und der Ökosystempakete.

<a id="javascript"></a>

## JavaScript

Konfigurieren Sie [das Addon](../../../../Extensions/Language/JavaScript/VeroScriptJavaScript/CMakeLists.txt) mit CMake 3.25 oder neuer, C++17, einem passenden Interop-SDK sowie `VEROSCRIPT_NODE_INCLUDE_DIR` auf die Node.js-Header. Windows benötigt zusätzlich die Importbibliothek in `VEROSCRIPT_NODE_LIBRARY` für die Ziel-Node-Architektur. Das Addon prüft beim Laden die Interop-ABI und die Mindest-Runtime-Version. Erstellen Sie den Host-AOT-Compiler aus dem benachbarten Projekt [VeroScriptJavaScriptAot](../../../../Extensions/Language/JavaScript/VeroScriptJavaScriptAot/CMakeLists.txt) gegen Core. Wählen Sie ihn über `VEROSCRIPT_JAVASCRIPT_AOT_COMPILER` aus, um ihn mit dem Addon zu bündeln.

Für Mobile-Builds mit React Native 0.76+ (`veroscript-react-native`, gemeinsam genutzt von JavaScript und TypeScript unter Android API 26+ `arm64-v8a` / `x86_64` mit 16-KiB-Seitenausrichtung sowie iOS 15.1+ `arm64`-Gerät / `arm64`- & `x86_64`-Simulator) erstellen und prüfen Sie das reine C++-Turbo-Native-Module (JSI) in [VeroScriptJavaScriptMobile](../../../../Extensions/Language/JavaScript/VeroScriptJavaScriptMobile/README.md) gegen das passende mobile Interop-SDK und das Bytecode-VM-Backend.

<a id="typescript"></a>

## TypeScript

Das [Paketmanifest](../../../../Extensions/Language/TypeScript/package.json) verantwortet die getrennten Exporte für Host, Frontend, Transpilierung, Bindungsgenerierung und AOT. Seine deklarierte TypeScript-Abhängigkeit übernimmt das Quell-Tooling. Der native Host-Import prüft sowohl die Version als auch die Fähigkeiten des JavaScript-SDKs. Erstellen Sie den [AOT-Generator](../../../../Extensions/Language/TypeScript/VeroScriptTypeScriptAot/CMakeLists.txt) auf dem Host mit CMake 3.25 oder neuer, C++17 und Core SDK 0.8.1 oder neuer. Die AOT-Quellen liegen im Verzeichnis `Private` des Generators.

<a id="lua"></a>

## Lua

Konfigurieren Sie [VeroScriptLua](../../../../Extensions/Language/Lua/VeroScriptLua/CMakeLists.txt) mit CMake 3.25 oder neuer, C++17, PUC-Lua-5.4-Entwicklungsdateien und dem passenden Interop-SDK in `CMAKE_PREFIX_PATH`. Konfigurieren Sie unter Windows `VEROSCRIPT_LUA_SOURCE_DIR` auf das `src`-Verzeichnis von PUC Lua 5.4, um einen passenden Interpreter und die Lua-DLL gemeinsam in der Komponente `VeroScriptLua` zu erstellen und zu installieren. Behalten Sie bei der Installation der Quellwerkzeuge und des AOT-CMake-Helfers das öffentliche Layout `vs-lua.lua` und `veroscript_tools` bei.

Die Komponente installiert den Lua-Lizenzhinweis unter `share/licenses/VeroScriptLua`.

Für Mobile-Builds unter Android (API 26+, `arm64-v8a` / `x86_64`) und iOS (15.0+, `arm64` / Simulator `arm64` & `x86_64`) konfigurieren Sie `VeroScriptLua` mit `-DVEROSCRIPT_LUA_STATIC=ON`, `-DVEROSCRIPT_LUA_SOURCE_DIR=<lua-5.4-src>` (oder einer passenden Ziel-Lua-5.4-Bibliothek) und `-DCMAKE_PREFIX_PATH=<VeroScriptInteropMobileSDK>`. Prüfen Sie die statische Mobile-Integration und die 16-KiB-ELF-Seitenausrichtung unter Android (`-Wl,-z,max-page-size=16384`) gegen `Extensions/Language/Lua/Resources/Examples/MobileEmbedding`.

<a id="rust"></a>

## Rust

Der [Cargo-Workspace](../../../../Extensions/Language/Rust/Cargo.toml) verwendet Edition 2024 und Rust 1.85 oder neuer. Sein CMake-Einstieg erfordert CMake 3.26 oder neuer und ein dynamisches Interop-SDK. Verwenden Sie `cargo build -p veroscript-rust-tools` für die eigenständigen Quellwerkzeuge. Das Host-[AOT-Projekt](../../../../Extensions/Language/Rust/VeroScriptRustAot/CMakeLists.txt) verwendet `VEROSCRIPT_RUST_BUILD_AOT_GENERATOR=ON`. Für eine eigenständige Konfiguration geben Sie `VeroScript_DIR`, `VEROSCRIPT_RUST_CPP_AOT_LIBRARY` und `VEROSCRIPT_RUST_CPP_AOT_INCLUDE_DIR` aus den passenden Host-Builds an. Installieren Sie die Komponente `VeroScriptRustAot`. Kompilieren Sie generierten Code mit dem installierten CMake-Helfer `veroscript_add_rust_aot_archive` und stimmen Sie Bereitstellungs-Interop-Ziel, Compiler, C++-Standard, Laufzeitbibliothek und Build-Identität aufeinander ab.

Setzen Sie `VEROSCRIPT_RUST_TEST_CLI`, `VEROSCRIPT_RUST_STDLIB`, `VEROSCRIPT_RUST_TEST_VM` und `VEROSCRIPT_RUST_TEST_JIT`, um die jeweiligen optionalen Integrationspfade zu testen.

Für Mobile-Builds unter Android (`aarch64-linux-android`, `x86_64-linux-android`) und iOS (`aarch64-apple-ios`, `aarch64-apple-ios-sim`, `x86_64-apple-ios`) setzen Sie `VEROSCRIPT_MOBILE_SDK_DIR` auf das entpackte mobile Interop-SDK, sodass `veroscript-sys` die Slice-Metadaten prüft und den statischen Abschluss (`VeroScriptInterop`, `VeroScriptCpp`, `VeroScriptBytecodeVm`, `VeroScript`) samt Ziel-C++-Runtime (`c++_shared` unter Android mit `-Wl,-z,max-page-size=16384`, `c++` unter iOS) verknüpft. Prüfen Sie das mobile Linken mit `Extensions/Language/Rust/Resources/Examples/MobileEmbedding`.

<a id="visual-basic"></a>

## Visual Basic

Verwenden Sie die [Solution](../../../../Extensions/Language/VisualBasic/VeroScript.VisualBasic.slnx) und ein .NET-SDK mit den erforderlichen Zielpaketen. Die Desktop-Projekte zielen auf `net8.0` und `net9.0`. Das Befehlsprojekt zielt auf `net8.0`. Konfigurieren Sie `VeroScriptSourceRoot` für Projektverweise auf C# im selben Baum. Andernfalls stellen Sie passende, über `VeroScriptSdkVersion` ausgewählte C#-Pakete wieder her. `VeroScriptIncludeMobile=true` fügt dem Host-Projekt die .NET-10-Mobile-Ziele hinzu. Für diese Ziele sind installierte Workloads und passende native C#-Eingaben erforderlich. Verwenden Sie das Beispiel zur Quelleinbettung und `Tests/Aot/VerifyHostFrameworks.ps1` wieder, wenn Sie Host-Abhängigkeiten oder die Auswahl generierter Zielframeworks ändern.

<a id="java"></a>

## Java

Konfigurieren Sie [VeroScriptJava](../../../../Extensions/Language/Java/CMakeLists.txt) mit CMake 3.25 oder neuer, C++17, JDK 17+ (`--release 17`) und den passenden Core- und Interop-Zielen (`0x00000102`). Führen Sie die JNI- und AOT-Testziele mit `-Xcheck:jni` aus. `Java` ist als 40. Business in `LANGUAGE_DISTRIBUTIONS` registriert und in `MOBILE_EXCLUSIONS` von Mobile ausgeschlossen. Siehe [Pflege von VeroScript Java](../../../../Extensions/Language/Java/Resources/Docs/Developer/de-DE/index.md).

<!-- docs-navigation -->

---

[en-US](../en-US/source-adapters.md) · [de-DE](source-adapters.md) · [es-ES](../es-ES/source-adapters.md) · [fr-FR](../fr-FR/source-adapters.md) · [it-IT](../it-IT/source-adapters.md) · [ja-JP](../ja-JP/source-adapters.md) · [ko-KR](../ko-KR/source-adapters.md) · [pt-BR](../pt-BR/source-adapters.md) · [ru-RU](../ru-RU/source-adapters.md) · [zh-CN](../zh-CN/source-adapters.md) · [zh-TW](../zh-TW/source-adapters.md)
