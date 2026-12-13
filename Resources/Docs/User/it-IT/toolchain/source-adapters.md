# Adattatori di linguaggio

Usare la raccolta di rilascio della propria versione di VeroScript per scegliere i download per il sistema operativo e l'architettura host. Per l'incorporamento nativo, ottenere l'[SDK Interop](../../../../../VeroScriptInterop/Resources/Docs/User/it-IT/index.md) e la [Bytecode VM](../../../../../Modules/Execution/VeroScriptBytecodeVm/Resources/Docs/User/it-IT/index.md) corrispondenti secondo quanto richiesto dall'adattatore. L'[SDK WebAssembly](../../../../../Extensions/Platform/WebAssembly/Resources/Docs/User/it-IT/index.md) è disponibile separatamente.

<a id="javascript"></a>

## JavaScript

Usare Node.js 18 o successivo. Scegliere il tarball npm `veroscript` per il proprio processo Node.js e installare il file scaricato con `npm install`. Il pacchetto include l'addon Node-API 8 e la libreria nativa Interop corrispondente. Importare `veroscript` per usare `Session`, inclusi `loadSource`, `run` e `close`.

Usare il punto di ingresso `veroscript/tools` o `veroscript-js` per analisi, transpiling e generazione di binding. Questi tre strumenti usano TypeScript 5.9.x come parser. Per AOT, usare il compilatore host `veroscript-js-aot` oppure passarne il percorso a `veroscript-js aot` con `--compiler`.

Il comando `veroscript-js transpile` valida l'output con l'SDK nativo per impostazione predefinita. Usare `--no-check` per la sola conversione dei sorgenti. Anche `bindgen --catalog` richiede l'SDK nativo.

Per l'incorporamento mobile su Android (API 26+, `arm64-v8a` / `x86_64`, allineamento di pagina a 16 KiB) e iOS (15.1+, dispositivo `arm64` e simulatore `arm64` / `x86_64`), installare il tarball condiviso `veroscript-react-native` (`VeroScriptJavaScriptMobile`) Turbo Native Module (JSI) per React Native 0.76+ con il backend Bytecode VM. Il tarball include `dist/index.cjs`, `dist/index.mjs` e le dichiarazioni TypeScript `dist/index.d.ts`, preserva i roundtrip `bytes` (`Uint8Array`) vs `string` (inclusi byte NUL/alti e testo simile a Base64) e ripulisce le sessioni native all'invalidazione/ricaricamento dell'istanza React Native (`SDK-01`). Su Android, puntare la proprietà Gradle `veroscriptInteropSdkDir` o la variabile d'ambiente `VEROSCRIPT_MOBILE_SDK_DIR` all'SDK Interop mobile corrispondente; su iOS, registrare e collegare l'SDK Interop mobile corrispondente tramite `VeroScriptReactNative.podspec`. I target mobile restano sperimentali; verificare su simulatori/emulatori e dispositivi fisici target.

<a id="typescript"></a>

## TypeScript

Usare Node.js 18.3 o successivo. Installare il tarball npm portatile `veroscript-typescript`. Per l'incorporamento desktop, installare anche il tarball nativo `veroscript` corrispondente della stessa versione e dello stesso host. Per l'incorporamento mobile Android e iOS, usare le dichiarazioni TypeScript incluse direttamente in `veroscript-react-native` (`dist/index.d.ts`); gli strumenti desktop Node `veroscript-typescript` restano un pacchetto lato host facoltativo. Frontend, transpiler e generatore di binding funzionano indipendentemente dal runtime nativo. Usare la risoluzione dei moduli `NodeNext` per i progetti Node.js.

`vs-typescript aot` accetta un input `.vs` e un eseguibile host `VeroScriptTypeScriptAot` passato con `--generator`. Usare l'archivio TypeScript Tools corrispondente quando elencato per il proprio host.

Le dichiarazioni host usano la sintassi TypeScript 5.0.

<a id="lua"></a>

## Lua

Estrarre l'archivio SDK Lua per il proprio host e usare PUC Lua 5.4 con interi con segno a 64 bit e numeri in doppia precisione. Aggiungere il percorso `share/lua/5.4/?.lua` a `LUA_PATH` e il pattern del modulo nativo (ad esempio `lib/lua/5.4/?.dll` o `lib/lua/5.4/?.so`) a `LUA_CPATH`, quindi caricare `require("veroscript")`. Su Windows, usare `bin/VeroScriptLuaInterpreter.exe` dell'SDK affinché interprete e modulo usino la stessa DLL Lua.

Per l'incorporamento mobile su Android (API 26+, `arm64-v8a` / `x86_64`, allineamento di pagina ELF a 16 KiB tramite `-Wl,-z,max-page-size=16384`) e iOS (15.0+, dispositivo `arm64` e simulatore `arm64` / `x86_64`), utilizzare l'archivio di piattaforma registrato `VeroScriptLuaMobileSDK` tramite `find_package(VeroScriptLua CONFIG REQUIRED)` (che supporta sia Lua 5.4 incluso sia installazioni esterne rilocabili di PUC Lua 5.4, `SDK-03`), collegare `VeroScript::VeroScriptLua` e registrare il modulo in ogni `lua_State*` tramite `luaL_requiref(L, "veroscript", luaopen_veroscript, 0)` o `veroscript_lua_register_module(L, stdlib_dir, localization_dir)`. La compilazione dai sorgenti (`-DVEROSCRIPT_LUA_STATIC=ON`) è documentata nella guida per gli sviluppatori.

Eseguire `lua "<sdk>/share/lua/5.4/vs-lua.lua"` con `check`, `transpile` o `bindgen` per sorgenti Lua. Questi strumenti usano Lua 5.4. L'helper CMake AOT richiede inoltre una CLI VeroScript corrispondente e l'output nativo richiede un compilatore C++.

<a id="rust"></a>

## Rust

Usare Rust 1.85 o successivo. Estrarre l'SDK Cargo portatile e usare `VeroScriptRust` come dipendenza di percorso. Aggiungere l'SDK Interop nativo corrispondente e impostare `VEROSCRIPT_INTEROP_LIB_DIR` sulla relativa directory delle librerie. Un `VEROSCRIPT_INTEROP_STATIC_ARCHIVE` esplicito seleziona un archivio statico specifico. I singoli file `.crate` usano il formato archivio del registro Cargo.

Per l'incorporamento mobile su Android (`aarch64-linux-android` / `arm64-v8a`, `x86_64-linux-android` / `x86_64`, API 26+) e iOS (`aarch64-apple-ios`, `aarch64-apple-ios-sim`, `x86_64-apple-ios`, iOS 15.0+) con backend Bytecode VM, impostare `VEROSCRIPT_MOBILE_SDK_DIR` sulla directory estratta dell'SDK Interop mobile. `veroscript-sys` seleziona la slice corrispondente e collega la chiusura statica (`VeroScriptInterop`, `VeroScriptCpp`, `VeroScriptBytecodeVm`, `VeroScript`) insieme al runtime C++ di destinazione (`c++_shared` su Android, `c++` su iOS). Su Android, includere `libc++_shared.so` corrispondente, passare `-Wl,-z,max-page-size=16384` e mantenere l'allineamento ELF/ZIP a 16 KiB. Il crate di esempio `MobileEmbedding` risiede nell'albero sorgente in `Extensions/Language/Rust/Resources/Examples/MobileEmbedding/Cargo.toml` (non nell'archivio di rilascio `.crate` portatile).

Dal workspace Cargo estratto, eseguire `cargo --config .cargo/config.toml install --offline --locked --path VeroScriptRustTools` per installare `veroscript-rust`. Può ispezionare sorgenti Rust, generare binding o eseguire il transpiling del codice Rust supportato. Il comando `aot` richiede inoltre un `--generator` host e un `--target` di distribuzione.

<a id="visual-basic"></a>

## Visual Basic

Aggiungere `VeroScript.VisualBasic` dai pacchetti NuGet di rilascio insieme al pacchetto unificato 4-TFM `VeroScript.CSharp` corrispondente (`net8.0`, `net9.0`, `net10.0-android`, `net10.0-ios`) nel feed. La libreria pacchettizzata supporta sia desktop (`.NET 8` e `.NET 9`) sia mobile (`net10.0-android` per Android API 26+ `arm64-v8a` / `x86_64` e `net10.0-ios` per iOS 15.0+ dispositivo e simulatore `arm64`) con ABI Interop `0x00000102`; vedere il progetto di esempio `MobileLibrary` in `Extensions/Language/VisualBasic/Resources/Examples/MobileLibrary/MobileLibrary.vbproj`. Su desktop, usare l'SDK Interop nativo corrispondente e impostare `VEROSCRIPT_INTEROP_LIBRARY` sul suo percorso assoluto se necessario. L'esempio di incorporamento nei sorgenti accetta una libreria VM compatibile come primo argomento.

Installare il pacchetto NuGet `VeroScript.VisualBasicTools` come strumento .NET per ottenere `vs-vb`, con `analyze`, `bind`, `transpile` e `aot`. AOT richiede l'eseguibile Runtime corrispondente tramite `--runtime`. Il progetto generato usa per impostazione predefinita `net8.0`. Usare `--target-framework` se i progetti host richiedono un altro framework compatibile.

<a id="java"></a>

## Java

Usare JDK 17 o successivo (`--release 17`). Estrarre l'archivio SDK Java desktop per il proprio host (`win-x64`, `win-x86`, `win-arm64`, `linux-x64`, `linux-arm64`, `macos-x64`, `macos-arm64`) e distribuire il JAR comune insieme al JAR nativo con classifier corrispondente (oppure le librerie native esplicite Interop `0x00000102` e Bytecode VM). L'archivio host associato `VeroScriptJavaTools` fornisce frontend, BindGen, transpiler ed emettitore AOT. Questo SDK Java desktop non è una distribuzione mobile: per Android usare l'[SDK Android](../../../../../Extensions/Platform/Mobile/VeroScriptAndroid/Resources/Docs/User/it-IT/index.md) dedicato; iOS non dispone di un runtime JVM. Vedere la [guida all'SDK Java](../../../../../Extensions/Language/Java/Resources/Docs/User/it-IT/index.md).

<!-- docs-navigation -->

---

[en-US](../../en-US/toolchain/source-adapters.md) · [de-DE](../../de-DE/toolchain/source-adapters.md) · [es-ES](../../es-ES/toolchain/source-adapters.md) · [fr-FR](../../fr-FR/toolchain/source-adapters.md) · [it-IT](source-adapters.md) · [ja-JP](../../ja-JP/toolchain/source-adapters.md) · [ko-KR](../../ko-KR/toolchain/source-adapters.md) · [pt-BR](../../pt-BR/toolchain/source-adapters.md) · [ru-RU](../../ru-RU/toolchain/source-adapters.md) · [zh-CN](../../zh-CN/toolchain/source-adapters.md) · [zh-TW](../../zh-TW/toolchain/source-adapters.md)
