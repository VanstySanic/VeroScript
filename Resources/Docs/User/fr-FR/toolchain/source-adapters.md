# Adaptateurs de langage

Dans la collection de votre version de VeroScript, choisissez les téléchargements correspondant au système et à l’architecture de votre hôte. Pour intégrer le moteur natif, utilisez le [SDK Interop](../../../../../VeroScriptInterop/Resources/Docs/User/fr-FR/index.md) et la [machine virtuelle bytecode](../../../../../Modules/Execution/VeroScriptBytecodeVm/Resources/Docs/User/fr-FR/index.md) de la même version lorsque l’adaptateur les requiert. Le [SDK WebAssembly](../../../../../Extensions/Platform/WebAssembly/Resources/Docs/User/fr-FR/index.md) est disponible séparément.

<a id="javascript"></a>

## JavaScript

Utilisez Node.js 18 ou plus récent. Choisissez l’archive npm `veroscript` correspondant au processus Node.js et installez le fichier téléchargé avec `npm install`. Le paquet contient le module natif Node-API 8 et la bibliothèque Interop correspondante. Importez `veroscript` pour utiliser `Session`, dont `loadSource`, `run` et `close`.

Utilisez `veroscript/tools` ou `veroscript-js` pour analyser, transpiler ou générer des liaisons. Ces trois outils utilisent TypeScript 5.9.x pour l’analyse syntaxique. Pour l’AOT, utilisez `veroscript-js-aot` sur l’hôte ou indiquez son chemin à `veroscript-js aot` avec `--compiler`.

Par défaut, `veroscript-js transpile` valide son résultat avec le SDK natif. Utilisez `--no-check` pour la conversion de source seule. `bindgen --catalog` exige aussi le SDK natif.

<a id="typescript"></a>

## TypeScript

Utilisez Node.js 18.3 ou plus récent. Installez l’archive npm portable `veroscript-typescript`. Pour intégrer le moteur, installez aussi l’archive native `veroscript` de la même version pour votre hôte. Les entrées du frontal, du transpileur et du générateur de liaisons fonctionnent indépendamment du module natif. Utilisez la résolution `NodeNext` pour les projets Node.js.

`vs-typescript aot` reçoit un fichier `.vs`. Passez-lui l’exécutable hôte `VeroScriptTypeScriptAot` avec `--generator`. Utilisez l’archive TypeScript Tools correspondante si elle est proposée pour votre hôte.

Les déclarations hôte utilisent la syntaxe TypeScript 5.0.

<a id="lua"></a>

## Lua

Extrayez l’archive du SDK Lua pour votre hôte et utilisez PUC Lua 5.4 avec des entiers signés de 64 bits et des nombres à double précision. Ajoutez `share/lua/5.4/?.lua` à `LUA_PATH` et le motif du module natif, par exemple `lib/lua/5.4/?.dll` ou `lib/lua/5.4/?.so`, à `LUA_CPATH`. Chargez ensuite `require("veroscript")`. Sous Windows, utilisez `bin/VeroScriptLuaInterpreter.exe` du SDK pour que l’interpréteur et le module utilisent la même DLL Lua.

Lancez `lua "<sdk>/share/lua/5.4/vs-lua.lua"` avec `check`, `transpile` ou `bindgen` pour traiter du code Lua. Ces outils utilisent Lua 5.4. L’outil CMake pour l’AOT requiert aussi une CLI VeroScript compatible, et le résultat natif requiert un compilateur C++.

<a id="rust"></a>

## Rust

Utilisez Rust 1.85 ou plus récent. Extrayez le SDK Cargo portable et utilisez `VeroScriptRust` comme dépendance locale. Ajoutez le SDK Interop natif correspondant et indiquez son répertoire de bibliothèques dans `VEROSCRIPT_INTEROP_LIB_DIR`. `VEROSCRIPT_INTEROP_STATIC_ARCHIVE` sélectionne une archive statique précise. Les fichiers `.crate` individuels utilisent le format d’archive de registre de Cargo.

Dans l’espace de travail Cargo extrait, exécutez `cargo --config .cargo/config.toml install --offline --locked --path VeroScriptRustTools` pour installer `veroscript-rust`. Cet outil inspecte le code Rust, génère des liaisons et transpile le sous-ensemble pris en charge. La commande `aot` exige aussi le `--generator` hôte et la cible de déploiement `--target`.

<a id="visual-basic"></a>

## Visual Basic

Ajoutez `VeroScript.VisualBasic` depuis les paquets NuGet de la version et rendez le paquet `VeroScript.CSharp` correspondant disponible dans le flux. La bibliothèque de bureau cible .NET 8 et 9. Utilisez le SDK Interop natif correspondant et renseignez au besoin son chemin de bibliothèque absolu dans `VEROSCRIPT_INTEROP_LIBRARY`. L’exemple d’intégration accepte une bibliothèque VM compatible en premier argument.

Installez le paquet NuGet `VeroScript.VisualBasicTools` comme outil .NET pour obtenir `vs-vb`, avec `analyze`, `bind`, `transpile` et `aot`. Pour l’AOT, `--runtime` désigne l’exécutable Runtime correspondant. Le projet généré cible `net8.0` par défaut. Utilisez `--target-framework` si les projets hôtes exigent un autre framework compatible.

<!-- docs-navigation -->

---

[en-US](../../en-US/toolchain/source-adapters.md) · [fr-FR](source-adapters.md) · [ja-JP](../../ja-JP/toolchain/source-adapters.md) · [ko-KR](../../ko-KR/toolchain/source-adapters.md) · [zh-CN](../../zh-CN/toolchain/source-adapters.md) · [zh-TW](../../zh-TW/toolchain/source-adapters.md)
