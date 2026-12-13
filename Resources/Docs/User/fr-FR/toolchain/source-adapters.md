# Adaptateurs de langage

Dans la collection de votre version de VeroScript, choisissez les téléchargements correspondant au système et à l’architecture de votre hôte. Pour intégrer le moteur natif, utilisez le [SDK Interop](../../../../../VeroScriptInterop/Resources/Docs/User/fr-FR/index.md) et la [machine virtuelle bytecode](../../../../../Modules/Execution/VeroScriptBytecodeVm/Resources/Docs/User/fr-FR/index.md) de la même version lorsque l’adaptateur les requiert. Le [SDK WebAssembly](../../../../../Extensions/Platform/WebAssembly/Resources/Docs/User/fr-FR/index.md) est disponible séparément.

<a id="javascript"></a>

## JavaScript

Utilisez Node.js 18 ou plus récent. Choisissez l’archive npm `veroscript` correspondant au processus Node.js et installez le fichier téléchargé avec `npm install`. Le paquet contient le module natif Node-API 8 et la bibliothèque Interop correspondante. Importez `veroscript` pour utiliser `Session`, dont `loadSource`, `run` et `close`.

Utilisez `veroscript/tools` ou `veroscript-js` pour analyser, transpiler ou générer des liaisons. Ces trois outils utilisent TypeScript 5.9.x pour l’analyse syntaxique. Pour l’AOT, utilisez `veroscript-js-aot` sur l’hôte ou indiquez son chemin à `veroscript-js aot` avec `--compiler`.

Par défaut, `veroscript-js transpile` valide son résultat avec le SDK natif. Utilisez `--no-check` pour la conversion de source seule. `bindgen --catalog` exige aussi le SDK natif.

Pour l’intégration mobile sur Android (API 26+, `arm64-v8a` / `x86_64`, alignement 16 Kio) et iOS (15.1+, appareil `arm64` et simulateur `arm64` / `x86_64`), installez l’archive npm partagée `veroscript-react-native` (`VeroScriptJavaScriptMobile`, React Native 0.76+ Turbo Native Module / JSI, backend Bytecode VM). Elle fournit `dist/index.cjs`, `dist/index.mjs` et `dist/index.d.ts`, préserve les allers-retours distincts `bytes` (`Uint8Array`) vs `string` (y compris octets NUL/hauts et textes proches de Base64) et libère proprement les sessions natives lors de l’invalidation/rechargement React Native (`SDK-01`). Sur Android, pointez la propriété Gradle `veroscriptInteropSdkDir` ou `VEROSCRIPT_MOBILE_SDK_DIR` vers le SDK Interop mobile correspondant ; sur iOS, enregistrez et liez via `VeroScriptReactNative.podspec`. Les cibles mobiles restent expérimentales.

<a id="typescript"></a>

## TypeScript

Utilisez Node.js 18.3 ou plus récent. Installez l’archive npm portable `veroscript-typescript`. Pour l’intégration sur bureau, installez aussi l’archive native `veroscript` de la même version pour votre hôte. Pour l’intégration mobile Android/iOS, utilisez les déclarations TypeScript incluses directement dans `veroscript-react-native` (`dist/index.d.ts`) ; les outils bureau `veroscript-typescript` restent optionnels. Les entrées du frontal, du transpileur et du générateur de liaisons fonctionnent indépendamment du moteur natif. Utilisez la résolution `NodeNext` pour les projets Node.js.

`vs-typescript aot` reçoit un fichier `.vs`. Passez-lui l’exécutable hôte `VeroScriptTypeScriptAot` avec `--generator`. Utilisez l’archive TypeScript Tools correspondante si elle est proposée pour votre hôte.

Les déclarations hôte utilisent la syntaxe TypeScript 5.0.

<a id="lua"></a>

## Lua

Extrayez l’archive du SDK Lua pour votre hôte et utilisez PUC Lua 5.4 avec des entiers signés de 64 bits et des nombres à double précision. Ajoutez `share/lua/5.4/?.lua` à `LUA_PATH` et le motif du module natif, par exemple `lib/lua/5.4/?.dll` ou `lib/lua/5.4/?.so`, à `LUA_CPATH`. Chargez ensuite `require("veroscript")`. Sous Windows, utilisez `bin/VeroScriptLuaInterpreter.exe` du SDK pour que l’interpréteur et le module utilisent la même DLL Lua.

Pour l’intégration mobile sur Android (API 26+, `arm64-v8a` / `x86_64`, alignement ELF 16 Kio `-Wl,-z,max-page-size=16384`) et iOS (15.0+, appareil `arm64` et simulateur `arm64` / `x86_64`), consommez l’archive `VeroScriptLuaMobileSDK` enregistrée via `find_package(VeroScriptLua CONFIG REQUIRED)` (modes Lua 5.4 intégré ou PUC Lua 5.4 externe relogeable, `SDK-03`), liez `VeroScript::VeroScriptLua` et enregistrez le module dans chaque `lua_State*` via `luaL_requiref(L, "veroscript", luaopen_veroscript, 0)` ou `veroscript_lua_register_module(L, stdlib_dir, localization_dir)`. La compilation depuis les sources (`-DVEROSCRIPT_LUA_STATIC=ON`) est décrite dans le guide développeur.

Lancez `lua "<sdk>/share/lua/5.4/vs-lua.lua"` avec `check`, `transpile` ou `bindgen` pour traiter du code Lua. Ces outils utilisent Lua 5.4. L’outil CMake pour l’AOT requiert aussi une CLI VeroScript compatible, et le résultat natif requiert un compilateur C++.

<a id="rust"></a>

## Rust

Utilisez Rust 1.85 ou plus récent. Extrayez le SDK Cargo portable et utilisez `VeroScriptRust` comme dépendance locale. Ajoutez le SDK Interop natif correspondant et indiquez son répertoire de bibliothèques dans `VEROSCRIPT_INTEROP_LIB_DIR`. `VEROSCRIPT_INTEROP_STATIC_ARCHIVE` sélectionne une archive statique précise. Les fichiers `.crate` individuels utilisent le format d’archive de registre de Cargo.

Pour l’intégration mobile sur Android (`aarch64-linux-android` / `arm64-v8a`, `x86_64-linux-android` / `x86_64`, API 26+) et iOS (`aarch64-apple-ios`, `aarch64-apple-ios-sim`, `x86_64-apple-ios`, iOS 15.0+) avec le backend Bytecode VM, définissez `VEROSCRIPT_MOBILE_SDK_DIR` sur le répertoire du SDK Interop mobile extrait. `veroscript-sys` sélectionne la tranche correspondante et lie la fermeture statique (`VeroScriptInterop`, `VeroScriptCpp`, `VeroScriptBytecodeVm`, `VeroScript`) ainsi que le runtime C++ cible (`c++_shared` sur Android, `c++` sur iOS). Sur Android, empaquetez `libc++_shared.so` correspondant, passez `-Wl,-z,max-page-size=16384` et conservez l’alignement ELF/ZIP sur 16 Kio. Le crate d’exemple `MobileEmbedding` se trouve dans l’arbre source à `Extensions/Language/Rust/Resources/Examples/MobileEmbedding/Cargo.toml` (et non dans l’archive `.crate` portable).

Dans l’espace de travail Cargo extrait, exécutez `cargo --config .cargo/config.toml install --offline --locked --path VeroScriptRustTools` pour installer `veroscript-rust`. Cet outil inspecte le code Rust, génère des liaisons et transpile le sous-ensemble pris en charge. La commande `aot` exige aussi le `--generator` hôte et la cible de déploiement `--target`.

<a id="visual-basic"></a>

## Visual Basic

Ajoutez `VeroScript.VisualBasic` depuis les paquets NuGet de la version avec le paquet unifié `VeroScript.CSharp` à 4 TFM correspondant (`net8.0`, `net9.0`, `net10.0-android`, `net10.0-ios`). La bibliothèque cible le bureau (`.NET 8` et `.NET 9`) et le mobile (`net10.0-android` API 26+ `arm64-v8a`/`x86_64`, `net10.0-ios` iOS 15.0+ appareil et simulateur `arm64`) avec l’ABI Interop `0x00000102` ; voir l’exemple `MobileLibrary` dans `Extensions/Language/VisualBasic/Resources/Examples/MobileLibrary/MobileLibrary.vbproj`. Sur bureau, utilisez le SDK Interop natif correspondant et renseignez au besoin son chemin absolu dans `VEROSCRIPT_INTEROP_LIBRARY`. L’exemple d’intégration accepte une bibliothèque VM compatible en premier argument.

Installez le paquet NuGet `VeroScript.VisualBasicTools` comme outil .NET pour obtenir `vs-vb`, avec `analyze`, `bind`, `transpile` et `aot`. Pour l’AOT, `--runtime` désigne l’exécutable Runtime correspondant. Le projet généré cible `net8.0` par défaut. Utilisez `--target-framework` si les projets hôtes exigent un autre framework compatible.

<a id="java"></a>

## Java

Utilisez JDK 17 ou ultérieur (`--release 17`). Extrayez l’archive SDK Java de bureau pour votre hôte (`win-x64`, `win-x86`, `win-arm64`, `linux-x64`, `linux-arm64`, `macos-x64`, `macos-arm64`) et déployez le JAR commun avec le JAR natif classifié correspondant (ou les bibliothèques explicites Interop `0x00000102` et Bytecode VM). L’archive hôte `VeroScriptJavaTools` fournit le frontend, BindGen, le transpileur et le générateur AOT. Ce SDK Java de bureau n’est pas une distribution mobile : sur Android, utilisez le [SDK Android](../../../../../Extensions/Platform/Mobile/VeroScriptAndroid/Resources/Docs/User/fr-FR/index.md) dédié ; iOS ne dispose pas de JVM. Voir le [guide du SDK Java](../../../../../Extensions/Language/Java/Resources/Docs/User/fr-FR/index.md).

<!-- docs-navigation -->

---

[en-US](../../en-US/toolchain/source-adapters.md) · [de-DE](../../de-DE/toolchain/source-adapters.md) · [es-ES](../../es-ES/toolchain/source-adapters.md) · [fr-FR](source-adapters.md) · [it-IT](../../it-IT/toolchain/source-adapters.md) · [ja-JP](../../ja-JP/toolchain/source-adapters.md) · [ko-KR](../../ko-KR/toolchain/source-adapters.md) · [pt-BR](../../pt-BR/toolchain/source-adapters.md) · [ru-RU](../../ru-RU/toolchain/source-adapters.md) · [zh-CN](../../zh-CN/toolchain/source-adapters.md) · [zh-TW](../../zh-TW/toolchain/source-adapters.md)
