# Manutenzione degli adattatori di linguaggio sorgente

Usare questi punti di ingresso per le build da `Extensions/Language`. Mantenere la [guida consumer](../../User/it-IT/toolchain/source-adapters.md) allineata con il pacchetto esportato e le interfacce CLI. La registrazione del prodotto è indipendente dal progetto sorgente e dalle versioni dei pacchetti di ecosistema.

<a id="javascript"></a>

## JavaScript

Configurare [l'addon](../../../../Extensions/Language/JavaScript/VeroScriptJavaScript/CMakeLists.txt) con CMake 3.25 o successivo, C++17, un SDK Interop corrispondente e `VEROSCRIPT_NODE_INCLUDE_DIR` puntato agli header Node.js. Su Windows serve anche la libreria di importazione in `VEROSCRIPT_NODE_LIBRARY` per l'architettura Node di destinazione. L'addon verifica ABI Interop e versione minima del runtime al caricamento. Compilare il compilatore AOT host dal progetto fratello [VeroScriptJavaScriptAot](../../../../Extensions/Language/JavaScript/VeroScriptJavaScriptAot/CMakeLists.txt) rispetto a Core. Selezionarlo con `VEROSCRIPT_JAVASCRIPT_AOT_COMPILER` per includerlo nell'addon.

Per le build mobile React Native 0.76+ (`veroscript-react-native`, condiviso da JavaScript e TypeScript su Android API 26+ `arm64-v8a` / `x86_64` con allineamento di pagina a 16 KiB e iOS 15.1+ dispositivo `arm64` / simulatore `arm64` e `x86_64`), compilare e verificare il Turbo Native Module (JSI) in C++ puro in [VeroScriptJavaScriptMobile](../../../../Extensions/Language/JavaScript/VeroScriptJavaScriptMobile/README.md) rispetto all'SDK Interop mobile e al backend Bytecode VM corrispondenti.

<a id="typescript"></a>

## TypeScript

Il [manifest del pacchetto](../../../../Extensions/Language/TypeScript/package.json) gestisce le esportazioni separate di host, frontend, transpiling, generazione binding e AOT. La dipendenza TypeScript dichiarata gestisce gli strumenti sorgente. L'importazione host nativa verifica sia la versione sia le capacità dell'SDK JavaScript. Compilare il [generatore AOT](../../../../Extensions/Language/TypeScript/VeroScriptTypeScriptAot/CMakeLists.txt) sull'host con CMake 3.25 o successivo, C++17 e Core SDK 0.8.1 o successivo. I sorgenti AOT si trovano nella directory `Private` del generatore.

<a id="lua"></a>

## Lua

Configurare [VeroScriptLua](../../../../Extensions/Language/Lua/VeroScriptLua/CMakeLists.txt) con CMake 3.25 o successivo, C++17, i file di sviluppo PUC Lua 5.4 e l'SDK Interop corrispondente in `CMAKE_PREFIX_PATH`. Su Windows, configurare `VEROSCRIPT_LUA_SOURCE_DIR` sulla directory `src` di PUC Lua 5.4 per compilare e installare insieme un interprete e una DLL Lua corrispondenti nel componente `VeroScriptLua`. Mantenere il layout pubblico `vs-lua.lua` e `veroscript_tools` durante l'installazione degli strumenti sorgente e dell'helper CMake AOT.

Il componente installa l'avviso di licenza Lua sotto `share/licenses/VeroScriptLua`.

Per le build mobile Android (API 26+, `arm64-v8a` / `x86_64`) e iOS (15.0+, `arm64` / simulatore `arm64` e `x86_64`), configurare `VeroScriptLua` con `-DVEROSCRIPT_LUA_STATIC=ON`, `-DVEROSCRIPT_LUA_SOURCE_DIR=<lua-5.4-src>` (oppure una libreria Lua 5.4 target corrispondente) e `-DCMAKE_PREFIX_PATH=<VeroScriptInteropMobileSDK>`. Verificare l'integrazione statica mobile e l'allineamento di pagina ELF Android a 16 KiB (`-Wl,-z,max-page-size=16384`) con `Extensions/Language/Lua/Resources/Examples/MobileEmbedding`.

<a id="rust"></a>

## Rust

Il [workspace Cargo](../../../../Extensions/Language/Rust/Cargo.toml) usa edition 2024 e Rust 1.85 o successivo. Il suo punto di ingresso CMake richiede CMake 3.26 o successivo e un SDK Interop condiviso. Usare `cargo build -p veroscript-rust-tools` per gli strumenti sorgente autonomi. Il [progetto AOT](../../../../Extensions/Language/Rust/VeroScriptRustAot/CMakeLists.txt) host usa `VEROSCRIPT_RUST_BUILD_AOT_GENERATOR=ON`. Per configurazioni autonome, fornire `VeroScript_DIR`, `VEROSCRIPT_RUST_CPP_AOT_LIBRARY` e `VEROSCRIPT_RUST_CPP_AOT_INCLUDE_DIR` dalle build host corrispondenti. Installare il componente `VeroScriptRustAot`. Compilare il codice generato con l'helper CMake installato `veroscript_add_rust_aot_archive` facendo corrispondere target Interop di distribuzione, compilatore, standard C++, libreria runtime e identità di build.

Impostare `VEROSCRIPT_RUST_TEST_CLI`, `VEROSCRIPT_RUST_STDLIB`, `VEROSCRIPT_RUST_TEST_VM` e `VEROSCRIPT_RUST_TEST_JIT` per esercitare i corrispondenti percorsi di integrazione facoltativi.

Per le build mobile Android (`aarch64-linux-android`, `x86_64-linux-android`) e iOS (`aarch64-apple-ios`, `aarch64-apple-ios-sim`, `x86_64-apple-ios`), impostare `VEROSCRIPT_MOBILE_SDK_DIR` sull'SDK Interop mobile estratto affinché `veroscript-sys` validi i metadati della slice e colleghi la chiusura statica (`VeroScriptInterop`, `VeroScriptCpp`, `VeroScriptBytecodeVm`, `VeroScript`) più il runtime C++ di destinazione (`c++_shared` su Android con `-Wl,-z,max-page-size=16384`, `c++` su iOS). Verificare il collegamento mobile con `Extensions/Language/Rust/Resources/Examples/MobileEmbedding`.

<a id="visual-basic"></a>

## Visual Basic

Usare la [soluzione](../../../../Extensions/Language/VisualBasic/VeroScript.VisualBasic.slnx) e un SDK .NET con i target pack richiesti. I progetti desktop mirano a `net8.0` e `net9.0`. Il progetto comando mira a `net8.0`. Configurare `VeroScriptSourceRoot` per i riferimenti di progetto a C# nello stesso albero; altrimenti ripristinare i pacchetti C# corrispondenti selezionati da `VeroScriptSdkVersion`. `VeroScriptIncludeMobile=true` aggiunge i target mobile .NET 10 al progetto host. Per tali target sono necessari i workload installati e gli input nativi C# corrispondenti. Riutilizzare l'esempio di incorporamento nei sorgenti e `Tests/Aot/VerifyHostFrameworks.ps1` quando si modificano dipendenze host o la selezione del target framework generato.

<a id="java"></a>

## Java

Configurare [VeroScriptJava](../../../../Extensions/Language/Java/CMakeLists.txt) con CMake 3.25 o successivo, C++17, JDK 17+ (`--release 17`) e i target Core e Interop (`0x00000102`) corrispondenti. Eseguire i target di test JNI e AOT con `-Xcheck:jni`. `Java` è registrato come 40º componente in `LANGUAGE_DISTRIBUTIONS` ed escluso dal mobile in `MOBILE_EXCLUSIONS`. Vedere [Manutenzione di VeroScript Java](../../../../Extensions/Language/Java/Resources/Docs/Developer/it-IT/index.md).

<!-- docs-navigation -->

---

[en-US](../en-US/source-adapters.md) · [de-DE](../de-DE/source-adapters.md) · [es-ES](../es-ES/source-adapters.md) · [fr-FR](../fr-FR/source-adapters.md) · [it-IT](source-adapters.md) · [ja-JP](../ja-JP/source-adapters.md) · [ko-KR](../ko-KR/source-adapters.md) · [pt-BR](../pt-BR/source-adapters.md) · [ru-RU](../ru-RU/source-adapters.md) · [zh-CN](../zh-CN/source-adapters.md) · [zh-TW](../zh-TW/source-adapters.md)
