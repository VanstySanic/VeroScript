# Registre des versions et contrats

Cette page définit les six couches de contrats de version et de compatibilité maintenues dans VeroScript, leurs emplacements canoniques, leurs valeurs 0.5.1 actuelles et les conditions d'incrément. La vérification automatisée se trouve dans `Resources/Tools/Packaging/tests/test_veroscript_version_contracts.py`.

## Matrice des six couches de contrat

| Couche | Identifiant du contrat | Valeur 0.5.1 actuelle | Définition canonique | Condition d'évolution |
| --- | --- | --- | --- | --- |
| 1. Version produit | `VEROSCRIPT_VERSION`, `nativeVersion`, 40 produits enregistrés, manifestes | `0.5.1` (`{0, 5, 1}`, 40 produits dont `Java`) | `VeroScript/Public/VeroScriptVersion.h`, `Resources/Tools/Packaging/ReleaseVersions.json`, `Modules/Multimedia/VeroScriptGui/Public/VeroScriptGuiVersion.h` | Toute publication utilisateur majeure, mineure ou corrective. Ne remplace jamais les contrôles de format ou d'ABI. |
| 2. Magique et version du bytecode | `VEROSCRIPT_BC_MAGIC`, `VEROSCRIPT_BC_VERSION`, `VEROSCRIPT_BYTECODE_LAYOUT` | Magique fixe permanent : `"VSBC"` (`0x43425356`) ; Version : `0.5.1` (`{0, 5, 1}`) ; Disposition : `0xD5F91E6A8B704C32ull` | `VeroScript/Public/VeroScriptBytecode.h`, `VeroScript/Public/VeroScriptVersion.h`, `VeroScript/Public/VeroScriptBytecodeIO.h` | `VEROSCRIPT_BC_MAGIC` reste définitivement fixé à `"VSBC"`. Incrémentez `VEROSCRIPT_BC_VERSION` lors de tout changement d'opcodes, de sérialisation ou d'invariants sémantiques compilés ; mettez à jour `VEROSCRIPT_BYTECODE_LAYOUT` en cas de changement binaire. Les anciens caches `.vsbc` s'invalident automatiquement. |
| 3. Format de paquet binaire | `VEROSCRIPT_PACKAGE_MAGIC`, `VEROSCRIPT_PACKAGE_FORMAT_MAJOR`, `VEROSCRIPT_PACKAGE_FORMAT_MINOR` | Magique fixe permanent : `"VSPK"` (`0x4B505356`) ; Format : `1.1` | `VeroScript/Public/VeroScriptPackage.h` | `VSPK` reste fixe. Incrémentez la version lors d'une évolution incompatible du conteneur `.vslib`/`.vsapp`, des métadonnées ou de la sémantique (0.5.1 passe de `1.0` à `1.1`). |
| 4. ABI C Interop | `VS_INTEROP_ABI_VERSION` | `0x00000102` (ABI `0.1.2`) | `VeroScriptInterop/Public/VeroScriptInterop.h` (parité 3 voies avec `VeroScriptInterop.def` et `VeroScriptInteropCHeaderTest.c`) | Uniquement lors d'une modification de symboles exportés, de convention d'appel, de disposition de structure ou d'énumération. Inchangé en 0.5.1 ; les distributions vérifient l'appariement exact via `verify_bound_interop`. |
| 5. Contrats de hachage automatiques Core | `VEROSCRIPT_JIT_PUBLIC_ABI`, `VEROSCRIPT_CORE_IMPLEMENTATION_ID`, `VEROSCRIPT_NATIVE_EXTENSION_CONTRACT` | Empreintes SHA-256 calculées à la compilation | `VeroScript/CMakeLists.txt` -> `Generated/VeroScriptJitBuild.h` | Automatique, jamais édité manuellement. Recalculé à chaque modification des en-têtes/implémentations hachés pour garantir l'appariement Core/VM/AsmJit/extensions natives. |
| 6. Manifestes Application, Runtime, Build et verrouillage de paquets | `veroscript-app.json`, `veroscript-app.files.json`, `veroscript-runtime.json`, `veroscript-build.json`, `veroscript-lock.json`, `PackageManagerCapabilityVersion`, `.vsbc.proof` | App/AppFiles/Runtime/Build : `"0.1.1"` ; Package/Lock/InstallState/Deployment : `"0.2.1"` ; Project/Component/Registry : `"0.1.1"` ; Capacité : `"0.5.1"` ; Preuve cache : `"vs-env-proof-v1"` | `VeroScriptApplication/Resources/Schemas/*.schema.json`, `VeroScriptBuild/Resources/Schemas/veroscript-build.schema.json`, `VeroScriptPackageManager/Public/VeroScriptPackageContracts.h`, `VeroScriptPackageManager/Resources/Schemas/*.schema.json`, `Extensions/Language/Cpp/VeroScriptCpp/Private/VeroScriptEngineInternal.cpp` | Incrémentez `formatVersion` ou la balise de preuve lors de changements incompatibles de schéma ou de verrouillage ; les champs optionnels additifs conservent la version actuelle et déclarent leurs capacités. |

## Règles de vérification

1. Maintenez `VEROSCRIPT_BC_MAGIC` définitivement fixé à `"VSBC"` (`0x43425356`).
2. Toute rupture binaire doit être vérifiée dans les deux sens (ancien lecteur / nouveau lecteur) avec invalidation et reconstruction automatiques du cache `.vsbc`.
3. Exécutez `python -m unittest discover -s Resources/Tools/Packaging/tests -p "test_veroscript_version_contracts.py"` après toute modification de contrat.

<!-- docs-navigation -->

---

[Documentation développeur](index.md)

Langue: [en-US](../en-US/version-contracts.md) · [fr-FR](version-contracts.md) · [ja-JP](../ja-JP/version-contracts.md) · [ko-KR](../ko-KR/version-contracts.md) · [zh-CN](../zh-CN/version-contracts.md) · [zh-TW](../zh-TW/version-contracts.md)
