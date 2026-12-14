# Maintenance des adaptateurs de langage fournis en source

Ces entrées servent à compiler les adaptateurs de `Extensions/Language`. Maintenez le [guide utilisateur](../../User/fr-FR/toolchain/source-adapters.md) en accord avec les interfaces de paquets et les commandes réellement exportées. L’enregistrement pour publication est indépendant des versions du projet source et des paquets d’écosystème.

<a id="javascript"></a>

## JavaScript

Configurez [le module natif](../../../../Extensions/Language/JavaScript/VeroScriptJavaScript/CMakeLists.txt) avec CMake 3.25 ou ultérieur, C++17 et le SDK Interop correspondant. Faites pointer `VEROSCRIPT_NODE_INCLUDE_DIR` vers les en-têtes Node.js. Sous Windows, fournissez aussi la bibliothèque d’importation de l’architecture Node cible via `VEROSCRIPT_NODE_LIBRARY`. Au chargement, le module vérifie l’ABI Interop et la version minimale d’exécution. Compilez le compilateur AOT hôte depuis le projet voisin [VeroScriptJavaScriptAot](../../../../Extensions/Language/JavaScript/VeroScriptJavaScriptAot/CMakeLists.txt), lié à Core. `VEROSCRIPT_JAVASCRIPT_AOT_COMPILER` permet de l’inclure avec le module natif.

Pour les builds mobiles React Native 0.76+ (`veroscript-react-native`, partagé par JavaScript et TypeScript sur Android API 26+ `arm64-v8a` / `x86_64` avec alignement de page 16 Kio et iOS 15.1+ appareil `arm64` / simulateur `arm64` et `x86_64`), compilez et vérifiez le Turbo Native Module (JSI) C++ dans [VeroScriptJavaScriptMobile](../../../../Extensions/Language/JavaScript/VeroScriptJavaScriptMobile/README.md) avec le SDK Interop mobile et le backend Bytecode VM correspondants.

<a id="typescript"></a>

## TypeScript

Le [manifeste du paquet](../../../../Extensions/Language/TypeScript/package.json) déclare séparément les exports hôte, frontal, transpileur, générateur de liaisons et AOT. Sa dépendance TypeScript sert aux outils source. L’import hôte contrôle la version et les fonctionnalités du SDK JavaScript. Compilez le [générateur AOT](../../../../Extensions/Language/TypeScript/VeroScriptTypeScriptAot/CMakeLists.txt) sur l’hôte avec CMake 3.25 ou ultérieur, C++17 et le SDK Core 0.8.1 ou ultérieur. Le code du générateur AOT se trouve dans son dossier `Private`.

<a id="lua"></a>

## Lua

Configurez [VeroScriptLua](../../../../Extensions/Language/Lua/VeroScriptLua/CMakeLists.txt) avec CMake 3.25 ou ultérieur, C++17, les fichiers de développement PUC Lua 5.4 et le SDK Interop correspondant sur `CMAKE_PREFIX_PATH`. Sous Windows, indiquez le dossier `src` de PUC Lua 5.4 dans `VEROSCRIPT_LUA_SOURCE_DIR` pour compiler et installer l’interpréteur et sa DLL ensemble avec le composant `VeroScriptLua`. Conservez la disposition publique de `vs-lua.lua` et `veroscript_tools` lors de l’installation des outils source et de l’assistant CMake pour l’AOT.

Le composant installe l’avis de licence Lua dans `share/licenses/VeroScriptLua`.

Pour les builds mobiles Android (API 26+, `arm64-v8a` / `x86_64`) et iOS (15.0+, `arm64` / simulateur `arm64` et `x86_64`), configurez `VeroScriptLua` avec `-DVEROSCRIPT_LUA_STATIC=ON`, `-DVEROSCRIPT_LUA_SOURCE_DIR=<lua-5.4-src>` (ou une bibliothèque Lua 5.4 cible compatible) et `-DCMAKE_PREFIX_PATH=<VeroScriptInteropMobileSDK>`. Vérifiez l’intégration statique mobile et l’alignement ELF 16 Kio Android (`-Wl,-z,max-page-size=16384`) avec `Extensions/Language/Lua/Resources/Examples/MobileEmbedding`.

<a id="rust"></a>

## Rust

L’[espace de travail Cargo](../../../../Extensions/Language/Rust/Cargo.toml) utilise l’édition 2024 et Rust 1.85 ou ultérieur. Son entrée CMake requiert CMake 3.26 ou ultérieur et le SDK Interop partagé. Compilez les outils seuls avec `cargo build -p veroscript-rust-tools`. Le [projet AOT](../../../../Extensions/Language/Rust/VeroScriptRustAot/CMakeLists.txt) hôte utilise `VEROSCRIPT_RUST_BUILD_AOT_GENERATOR=ON`. En configuration autonome, fournissez `VeroScript_DIR`, `VEROSCRIPT_RUST_CPP_AOT_LIBRARY` et `VEROSCRIPT_RUST_CPP_AOT_INCLUDE_DIR` issus du build hôte correspondant. Installez le composant `VeroScriptRustAot`. Compilez le code généré avec `veroscript_add_rust_aot_archive` et reprenez les mêmes cible, compilateur, norme C++, bibliothèque d’exécution et identité de build que le SDK Interop déployé.

Définissez `VEROSCRIPT_RUST_TEST_CLI`, `VEROSCRIPT_RUST_STDLIB`, `VEROSCRIPT_RUST_TEST_VM` et `VEROSCRIPT_RUST_TEST_JIT` pour couvrir les parcours d’intégration facultatifs correspondants.

Pour les builds mobiles Android (`aarch64-linux-android`, `x86_64-linux-android`) et iOS (`aarch64-apple-ios`, `aarch64-apple-ios-sim`, `x86_64-apple-ios`), définissez `VEROSCRIPT_MOBILE_SDK_DIR` sur le SDK Interop mobile extrait afin que `veroscript-sys` vérifie les métadonnées de tranche et lie la fermeture statique (`VeroScriptInterop`, `VeroScriptCpp`, `VeroScriptBytecodeVm`, `VeroScript`) ainsi que le runtime C++ cible (`c++_shared` sur Android avec `-Wl,-z,max-page-size=16384`, `c++` sur iOS). Vérifiez l’édition de liens mobile avec `Extensions/Language/Rust/Resources/Examples/MobileEmbedding`.

<a id="visual-basic"></a>

## Visual Basic

Utilisez la [solution](../../../../Extensions/Language/VisualBasic/VeroScript.VisualBasic.slnx) et un SDK .NET muni des packs cibles nécessaires. Les projets de bureau ciblent `net8.0` et `net9.0`. L’outil en ligne de commande cible `net8.0`. Définissez `VeroScriptSourceRoot` pour référencer les projets C# du même arbre. Sinon, restaurez les paquets C# sélectionnés par `VeroScriptSdkVersion`. `VeroScriptIncludeMobile=true` ajoute les cibles mobiles .NET 10 au projet hôte. Elles requièrent les charges de travail et les composants natifs C# correspondants. Reprenez l’exemple d’intégration et `Tests/Aot/VerifyHostFrameworks.ps1` lors d’un changement de dépendances hôtes ou du choix du framework généré.

<a id="java"></a>

## Java

Configurez [VeroScriptJava](../../../../Extensions/Language/Java/CMakeLists.txt) avec CMake 3.25+, C++17, JDK 17+ (`--release 17`) et les cibles Core et Interop (`0x00000102`) correspondantes. Exécutez les tests JNI et AOT avec `-Xcheck:jni`. `Java` est enregistré comme 40e produit dans `LANGUAGE_DISTRIBUTIONS` et exclu du mobile dans `MOBILE_EXCLUSIONS`. Voir [Maintenance de VeroScript Java](../../../../Extensions/Language/Java/Resources/Docs/Developer/fr-FR/index.md).

<!-- docs-navigation -->

---

[en-US](../en-US/source-adapters.md) · [de-DE](../de-DE/source-adapters.md) · [es-ES](../es-ES/source-adapters.md) · [fr-FR](source-adapters.md) · [it-IT](../it-IT/source-adapters.md) · [ja-JP](../ja-JP/source-adapters.md) · [ko-KR](../ko-KR/source-adapters.md) · [pt-BR](../pt-BR/source-adapters.md) · [ru-RU](../ru-RU/source-adapters.md) · [zh-CN](../zh-CN/source-adapters.md) · [zh-TW](../zh-TW/source-adapters.md)
