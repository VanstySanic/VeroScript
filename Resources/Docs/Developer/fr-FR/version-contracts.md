# Registre des versions et contrats

Cette page définit les six couches de contrats de version et de compatibilité maintenues dans VeroScript, leurs emplacements canoniques, leurs valeurs 0.8.1 actuelles et les conditions d'incrément. La vérification automatisée se trouve dans `Resources/Tools/Packaging/tests/test_veroscript_version_contracts.py`.

## Matrice des six couches de contrat

| Couche | Identifiant du contrat | Valeur 0.8.1 actuelle | Définition canonique | Condition d'évolution |
| --- | --- | --- | --- | --- |
| 1. Version produit | `VEROSCRIPT_VERSION`, `nativeVersion`, 48 produits enregistrés, manifestes | `0.8.1` (`{0, 8, 1}`, 48 produits dont `Java`, `Media`, `CEF`, `WebView`, `GuiMedia`, `GuiCEF`, `GuiWebView`) | `VeroScript/Public/VeroScriptVersion.h`, `Resources/Tools/Packaging/ReleaseVersions.json`, `Modules/Multimedia/VeroScriptGui/Public/VeroScriptGuiVersion.h` | Toute publication utilisateur majeure, mineure ou corrective. Ne remplace jamais les contrôles de format ou d'ABI. |
| 2. Magique et version du bytecode | `VEROSCRIPT_BC_MAGIC`, `VEROSCRIPT_BC_VERSION`, `VEROSCRIPT_BYTECODE_LAYOUT` | Magique fixe permanent : `"VSBC"` (`0x43425356`) ; Version : `0.7.1` (`{0, 7, 1}`) (inchangée en 0.8.1) ; Disposition : `0x71C4B8E29A530F61ull` | `VeroScript/Public/VeroScriptBytecode.h`, `VeroScript/Public/VeroScriptVersion.h`, `VeroScript/Public/VeroScriptBytecodeIO.h` | `VEROSCRIPT_BC_MAGIC` reste définitivement fixé à `"VSBC"`. Incrémentez `VEROSCRIPT_BC_VERSION` lors de tout changement d'opcodes, de sérialisation ou d'invariants sémantiques compilés ; mettez à jour `VEROSCRIPT_BYTECODE_LAYOUT` en cas de changement binaire. Les anciens caches `.vsbc` s'invalident automatiquement. |
| 3. Image de paquet binaire (`VSPK`) | `VEROSCRIPT_PACKAGE_MAGIC`, `VEROSCRIPT_PACKAGE_FORMAT_MAJOR`, `VEROSCRIPT_PACKAGE_FORMAT_MINOR` | Magique fixe permanent : `"VSPK"` (`0x4B505356`) ; Format : `1.1` | `VeroScript/Public/VeroScriptPackage.h` | `VSPK` reste fixe. Régit les images `.vslib` et l'entrée compilée `program/entry.bin` d'un `.vsapp` (distinct du descripteur ZIP externe `.vsapp` en couche 6 et du cache `.vsbc` en couche 2). Les images incompatibles sont rejetées avant chargement et doivent être reconstruites depuis les sources. |
| 4. ABI C Interop | `VS_INTEROP_ABI_VERSION`, `veroscript/interop-identity.json` (`REL-05`) | `0x00000102` (ABI `0.1.2`) ; fichier compagnon wheel `veroscript/interop-identity.json` | `VeroScriptInterop/Public/VeroScriptInterop.h` (parité 3 voies avec `VeroScriptInterop.def` et `VeroScriptInteropCHeaderTest.c`) | Uniquement lors d'une modification de symboles exportés, de convention d'appel, de disposition de structure ou d'énumération. Inchangé en 0.8.1 ; les distributions vérifient l'appariement exact via `verify_bound_interop` et les wheels Python embarquent `veroscript/interop-identity.json` (`REL-05`) pour lier l'identité Interop native. |
| 5. Contrats de hachage automatiques Core | `VEROSCRIPT_JIT_PUBLIC_ABI`, `VEROSCRIPT_CORE_IMPLEMENTATION_ID`, `VEROSCRIPT_NATIVE_EXTENSION_CONTRACT` | Empreintes SHA-256 calculées à la compilation | `VeroScript/CMakeLists.txt` -> `Generated/VeroScriptJitBuild.h` | Automatique, jamais édité manuellement. Recalculé à chaque modification des en-têtes/implémentations hachés pour garantir l'appariement Core/VM/AsmJit/extensions natives. |
| 6. Descripteurs ZIP Application, Runtime, Build et manifestes de paquets | `veroscript-app.json`, `veroscript-app.files.json`, `veroscript-runtime.json`, `veroscript-build.json`, `veroscript-lock.json`, `PackageManagerCapabilityVersion`, `CompileInputProofVersion`, `cacheRevision` de Build, clés de réutilisation en mémoire, clé de cache `.vsbc` C++ et preuve compagnon | App/AppFiles/Runtime/Build : `formatVersion = "0.1.1"` ; Package/Lock/InstallState/Deployment : `"0.2.1"` ; Project/Component/Registry : `"0.1.1"` ; Capacité : `"0.8.1"` ; `CompileInputProofVersion = 3` ; `cacheRevision = 7` de Build ; clés mémoire : `vs-prep-v2`, `vs-pqs-v3`, `proof:v3` ; clé de cache C++ : `"vs-env-vsbc-v2"`, fichier compagnon de preuve : `"vs-env-proof-v1"` (`ver=3`) | `VeroScriptApplication/Resources/Schemas/*.schema.json`, `VeroScriptBuild/Resources/Schemas/veroscript-build.schema.json`, `VeroScriptPackageManager/Public/VeroScriptPackageContracts.h`, `VeroScriptPackageManager/Resources/Schemas/*.schema.json`, `VeroScript/Public/VeroScriptCompileInputs.h`, `VeroScriptBuild/Private/VeroScriptBuild.cpp`, `Extensions/Language/Cpp/VeroScriptCpp/Private/VeroScriptEngineInternal.cpp` | Le conteneur ZIP externe `.vsapp` valide le schéma, la correspondance exacte de `requirements.coreVersion` et l'identité de verrouillage (les entrées `source` compilent avec ce Core ; `compiled-image` valide aussi `VSPK` en couche 3). Incrémentez `formatVersion` ou les balises de cache/preuve (`vs-env-vsbc-v2`, `vs-env-proof-v1`, `CompileInputProofVersion`, `cacheRevision`) lors d'un changement incompatible de schéma, de verrouillage ou de règle de clé de cache. |

## Cache incrémental disque (`CORE-11`, `VSIC v3`)

`CORE-11` et `INC-01..06` maintiennent un cache incrémental disque indépendant du cache de démarrage `.vsbc`, des images `VSPK` (`.vslib`/`.vsapp`) et du conteneur ZIP `.vsapp` :

- **Fragments et en-tête** : fichiers par module `mod_<sha256_24>.vsic` contenant `Magic = "VSIC"`, `FormatVersion = 3`, la chaîne de contrat `VEROSCRIPT_CORE_IMPLEMENTATION_ID`, un condensat SHA-256 de la charge utile et des enregistrements `FRelocatableFunctionRecord` sans pointeur brut transportant `ProofFormatVersion`, `ProgramSurfaceDigest`, `ParameterScopeDigest`, les métadonnées complètes de constantes statiques locales et les preuves de dépendances transitives à la compilation. Les anciens fragments `VSIC v1` et `VSIC v2` s'invalident automatiquement et se mettent à niveau proprement.
- **Persistance, éviction et budgets de session** : écriture atomique par fichier temporaire puis renommage ; quota borné par `FCompileOptions::IncrementalCacheMaxBytes` (64 Mio par défaut) avec éviction par heure de modification (mtime), et `FCompileReuseSession` prend en charge des budgets de réutilisation en mémoire configurables via `FCompileReuseSessionOptions` (surcharge de constructeur PIMPL).
- **Repli silencieux en mémoire** : toute incompatibilité de contrat/version, corruption, processeur `Cacheable = false`, avertissement de compilation ou répertoire non accessible en écriture invalide le fragment ou bascule silencieusement vers la compilation en mémoire.
- **Frontière figée** : `VSIC v3` est un contrat local de cache ; il ne modifie **ni** le bytecode `VSBC` figé, **ni** la structure `.vsapp`/`.vslib` (`VSPK`), **ni** l'ABI C Interop `0x102`.

## ABI du pont d'extensions GUI dynamiques (`GUI-28`)

Les paquets d'extensions `vs-gui-*` chargés dynamiquement (`VeroScriptGuiMedia`, `VeroScriptGuiCEF`, `VeroScriptGuiWebView`) se lient à `VeroScriptGui` via le pont défini dans `Modules/Multimedia/VeroScriptGui/Public/VeroScriptGuiExtensionBridge.h` :

- **Point d'entrée et version** : les extensions exportent `veroscript_gui_extension_query` (`GuiExtensionQuerySymbol`) et vérifient `GuiExtensionBridgeAbiVersion = 1` sur `FGuiExtensionHostBridge` et `FGuiExtensionDescriptor`.
- **Empreinte de compatibilité binaire** : `FGuiExtensionDescriptor` transporte `PointerSize` (`sizeof(void*)`) et `BuildAbiFingerprint` issu de `GetGuiExtensionAbiFingerprint()` (compilateur, CRT/stdlib et largeur de pointeur) afin de rejeter proprement les binaires incompatibles avant l'initialisation.

## Règles de vérification

1. Maintenez `VEROSCRIPT_BC_MAGIC` définitivement fixé à `"VSBC"` (`0x43425356`).
2. Toute rupture binaire doit être vérifiée dans les deux sens (ancien lecteur / nouveau lecteur) avec invalidation et reconstruction automatiques du cache `.vsbc`.
3. Exécutez `python -m unittest discover -s Resources/Tools/Packaging/tests -p "test_veroscript_version_contracts.py"` après toute modification de contrat.

<!-- docs-navigation -->

---

[Documentation développeur](index.md)

Langue: [en-US](../en-US/version-contracts.md) · [de-DE](../de-DE/version-contracts.md) · [es-ES](../es-ES/version-contracts.md) · [fr-FR](version-contracts.md) · [it-IT](../it-IT/version-contracts.md) · [ja-JP](../ja-JP/version-contracts.md) · [ko-KR](../ko-KR/version-contracts.md) · [pt-BR](../pt-BR/version-contracts.md) · [ru-RU](../ru-RU/version-contracts.md) · [zh-CN](../zh-CN/version-contracts.md) · [zh-TW](../zh-TW/version-contracts.md)
