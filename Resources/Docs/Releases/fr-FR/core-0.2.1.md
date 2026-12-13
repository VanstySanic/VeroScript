# Guide de la version Core 0.2.1

Ce guide présente les changements du code source de Core 0.2.1 et des produits associés. Chaque produit a sa propre version et son propre calendrier de distribution. Avant la mise à niveau, vérifiez les [téléchargements](https://github.com/VanstySanic/VeroScript/releases) et le manifeste de distribution du produit pour votre cible. Le tableau indique les versions des produits associées à Core 0.2.1.

## Changements pour les auteurs de scripts

- Les dictionnaires et les ensembles, y compris leurs variantes ordonnées et celles qui acceptent des clés répétées, acceptent des instances de classes de script comme clés. Les alias d’une même instance partagent une clé. Deux instances aux champs identiques restent deux clés distinctes. Les clés nulles ou de type interface sont refusées. Consultez les [règles des clés de conteneur](../../../../VeroScript/Resources/Docs/User/fr-FR/language-basics/containers.md).
- `yield;`, `yield value;` et `await expression` permettent à l’hôte de piloter la suspension si elle est activée dans la session C++ et prise en charge par la VM choisie. Les appels d’exécution ordinaires de la CLI et d’Interop restent synchrones. `task.await()` reste bloquant. Consultez les [règles du langage](../../../../VeroScript/Resources/Docs/User/fr-FR/standard-library/concurrent.md#host-driven-coroutines) et le [tutoriel pour hôte C++](../../Tutorials/fr-FR/standard-library/09-concurrency-and-events.md#host-driven-coroutine-example).
- `context.declarations(target, module, owner)` filtre les déclarations dans les processeurs de compilation. `context.has_top_level_function(name)` vérifie qu’une fonction de premier niveau existe dans le module en cours. Consultez le [guide des extensions de compilation](../../../../VeroScript/Resources/Docs/User/fr-FR/standard-library/compiler.md).

## Avant la mise à niveau

1. Installez des outils, des SDK et des fournisseurs natifs compatibles pour votre cible. Utilisez les en-têtes et les bibliothèques issus de la même compilation, avec une architecture et des paramètres d’environnement C++ compatibles.
2. Vérifiez à nouveau les sources `.vs` et reconstruisez les caches `.vsbc`, les applications `.vsapp` et les bibliothèques `.vslib` avec la chaîne d’outils correspondante. Régénérez les sorties AOT que vous déployez. Dans cette édition, Core et son bytecode utilisent la version `0.2.1`. Les ABI C d’Interop et de WebAssembly restent chacune en `0.1.1`. Consultez les [règles de version et de compatibilité](../../../../VeroScript/Resources/Docs/User/fr-FR/language-reference/versioning.md).

## Produits et outils

| Produit | Version enregistrée | À consulter |
| --- | --- | --- |
| Runtime | 0.2.1 | [Changements de la CLI, du débogage et du déploiement d’applications](runtime-0.2.1.md) |
| SDK Core | 0.2.1 | [Inspection des déclarations et intégration de la compilation](../../../../VeroScript/Resources/Docs/Releases/fr-FR/0.2.1.md) |
| SDK C++ | 0.2.1 | [Coroutines de session, rechargement et valeurs hôtes](../../../../Extensions/Language/Cpp/Resources/Docs/Releases/fr-FR/0.2.1.md) |
| SDK Interop | 0.2.1 | [ABI C, clés objets et rattachement à la session](../../../../VeroScriptInterop/Resources/Docs/Releases/fr-FR/0.2.1.md) |
| VM de bytecode | 0.2.1 | [Prise en charge de la suspension et sélection du moteur](../../../../Modules/Execution/VeroScriptBytecodeVm/Resources/Docs/Releases/fr-FR/0.2.1.md) |
| AsmJit | 0.2.1 | [Exécution native et diagnostics](../../../../Modules/Execution/VeroScriptAsmJit/Resources/Docs/Releases/fr-FR/0.2.1.md) |
| SDK C# | 0.2.1 | [Durée de vie managée, NuGet et sorties AOT](../../../../Extensions/Language/CSharp/Resources/Docs/Releases/fr-FR/0.2.1.md) |
| GUI | 0.2.1 | [Imports du balisage, réutilisation des images et animations](../../../../Modules/Multimedia/VeroScriptGui/Resources/Docs/Releases/fr-FR/0.2.1.md) |
| RmlUi | 0.2.1 | [Édition de texte et traitement des entrées](../../../../Modules/Multimedia/Backend/VeroScriptRmlUi/Resources/Docs/Releases/fr-FR/0.2.1.md) |
| SDK Python | 0.2.1 | [Guide du SDK](../../../../Extensions/Language/Python/Resources/Docs/User/fr-FR/index.md). Le code source protège les valeurs conservées pendant les appels natifs et harmonise les clés objets dans l’[AOT Python](../../../../Extensions/Language/Python/Resources/Docs/User/fr-FR/aot.md). |
| SDK WebAssembly | 0.2.1 | [Guide du SDK](../../../../Extensions/Platform/WebAssembly/Resources/Docs/User/fr-FR/index.md). Le JSON des résultats remplace les séquences UTF-8 invalides par `U+FFFD`. Déployez le chargeur, le Wasm, les liaisons et les déclarations issus de la même compilation. |
| Extensions VS Code | 0.2.1 chacune | Débogage de programmes préparés dans [VeroScript](../../../../Extensions/Editor/VSCode/VeroScriptVSCode/CHANGELOG.md#021) et tâches à chemins absolus sans espace de travail actif dans VeroScript et [VeroScript GUI](../../../../Extensions/Editor/VSCode/VeroScriptGuiVSCode/CHANGELOG.md#021). |
| Plugins JetBrains | 0.2.1 chacun | [VeroScript](../../../../Extensions/Editor/JetBrains/VeroScriptJetBrains/Resources/Docs/User/fr-FR/index.md) ajoute le débogage de programmes préparés sur les hôtes compatibles. [VeroScript GUI](../../../../Extensions/Editor/JetBrains/VeroScriptGuiJetBrains/Resources/Docs/User/fr-FR/index.md) améliore la validation des noms d’application et la navigation depuis les diagnostics. |
| Resources | 0.2.1 | La distribution Resources fournit séparément le [guide d’utilisation et les tutoriels](../../User/fr-FR/index.md) ainsi que des exemples de scripts pour une utilisation hors connexion. |

Consultez l’index de distribution de votre cible pour connaître les produits disponibles. Vérifiez les versions des dépendances, l’ABI et l’identité de compilation indiquées pour chaque paquet.

Consultez le [guide d’installation](../../../../VeroScriptInstaller/Resources/Docs/User/fr-FR/index.md) du produit qui vous intéresse. Les modules optionnels ont leurs propres entrées de distribution et exigences de cible. Les adaptateurs Android et iOS sont enregistrés en version `0.2.1`.

---

[Notes de version](index.md)

<!-- locale-navigation -->

[English](../en-US/core-0.2.1.md) · [Deutsch](../de-DE/core-0.2.1.md) · [Español](../es-ES/core-0.2.1.md) · **Français** · [Italiano](../it-IT/core-0.2.1.md) · [日本語](../ja-JP/core-0.2.1.md) · [한국어](../ko-KR/core-0.2.1.md) · [Português](../pt-BR/core-0.2.1.md) · [Русский](../ru-RU/core-0.2.1.md) · [简体中文](../zh-CN/core-0.2.1.md) · [繁體中文](../zh-TW/core-0.2.1.md)
