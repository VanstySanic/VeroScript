# VeroScript

<!-- locale-navigation -->

[English](../../../README.md) · [Deutsch](README.de-DE.md) · [Español](README.es-ES.md) · **Français** · [Italiano](README.it-IT.md) · [日本語](README.ja-JP.md) · [한국어](README.ko-KR.md) · [Português](README.pt-BR.md) · [Русский](README.ru-RU.md) · [简体中文](README.zh-CN.md) · [繁體中文](README.zh-TW.md)

VeroScript est un langage de script embarquable et multiplateforme. Il fournit un compilateur, une bibliothèque standard, une machine virtuelle indépendante pour le bytecode, un JIT natif facultatif et des outils en ligne de commande. Il propose une API d’intégration C++, une ABI de processus C11, des SDK Python, C# et Java pour ordinateur, des intégrations multilingues de bureau et mobiles ainsi qu’un SDK WebAssembly.

[Site officiel](https://veroscript.org/) · [Code source](https://github.com/VanstySanic/VeroScript)

<a id="releases"></a>

## Premiers pas

VeroScript est encore en début de développement. De nouvelles versions peuvent introduire des changements incompatibles avec les versions précédentes. Avant toute mise à niveau, consultez les [notes de version](../Releases/fr-FR/index.md) pour connaître les changements de compatibilité et les éventuelles étapes de migration.

1. Consultez les [téléchargements du runtime](https://github.com/VanstySanic/VeroScript/releases) pour votre système d’exploitation et votre architecture de processeur. Si aucun paquet adapté n’est proposé, consultez le [guide de compilation à partir des sources](../../../VeroScriptInstaller/Resources/Docs/Developer/fr-FR/build-and-bundle.md).
2. [Installez ou extrayez le runtime](../../../VeroScriptInstaller/Resources/Docs/User/fr-FR/index.md), puis assurez-vous que `veroscript` est accessible via `PATH`.
3. [Exécutez votre premier script](../Tutorials/fr-FR/getting-started/01-first-script.md) et vérifiez que le terminal affiche `Hello, World!`.

## Plateformes

| Déploiement | Configurations cibles |
| --- | --- |
| Runtime et SDK principaux de bureau | Windows (x86, x64, ARM64), Linux (x64, ARM64), macOS (x64, ARM64) |
| SDK et adaptateurs de langages hôtes | C++, C (Interop), Python, C#, Java (JVM de bureau), ainsi que [JavaScript, TypeScript, Lua, Rust et Visual Basic](../User/fr-FR/toolchain/source-adapters.md) |
| Intégration mobile | Adaptateurs natifs Android et iOS, ainsi que l’intégration mobile C#, Visual Basic, Python, JavaScript/TypeScript (React Native), Lua et Rust (expérimental) |
| Navigateurs et hôtes WebAssembly | SDK WebAssembly |

La disponibilité et le niveau de validation varient selon le produit et la version. Consultez les guides, les dépendances et les capacités des moteurs dans la [présentation du déploiement multiplateforme](../Overview/fr-FR/index.md#déploiement-multiplateforme).

## Documentation

[Vue d’ensemble](../Overview/fr-FR/index.md) · [Guide utilisateur](../User/fr-FR/index.md) · [Tutoriels](../Tutorials/fr-FR/index.md) · [Exemples](../../../VeroScript/Resources/Scripts/examples/README.md) · [Guide de développement](../Developer/fr-FR/index.md) · [Index de la documentation](../README.md) · [Notes de version](../Releases/fr-FR/index.md) · [VeroScript 0.7.1](../Releases/fr-FR/0.7.1.md)

## Dépôt

Le runtime, les outils, les services facultatifs et les intégrations pour les langages, les plateformes et les éditeurs sont maintenus dans le même dépôt. Chaque module utilisable séparément possède un README dans ses sources. Les guides détaillés sont maintenus dans le répertoire `Resources/Docs` du module concerné.

[Organisation des sources](../source-layout.md) · [Règles de contribution](../Standards/fr-FR/README.md) · [Préparation des versions](../../../VeroScriptInstaller/Resources/Docs/Developer/fr-FR/release-validation.md#release-source-preparation)

## Approche de développement

La grande majorité du code a été développée avec l’aide de l’IA. Le responsable du projet assure la maintenance, le traitement des problèmes et les décisions de publication.

VeroScript vise aussi à faciliter l’écriture de scripts assistée par l’IA et les itérations rapides. Le projet encourage l’expérimentation avec le vibe coding.

## Licence

Le code propre à VeroScript est distribué sous licence MIT, qui autorise notamment l’utilisation commerciale, la modification et la redistribution. Toute copie ou partie substantielle du logiciel, y compris sous forme binaire, doit conserver la mention de droit d’auteur et le texte de la licence. Le code source modifié ne demande pas de mention distincte signalant les changements. [Licence MIT](../../../LICENSE)

Les paquets distribués contiennent la notice complète dans `LICENSE`. Une application exécutable en un seul fichier peut intégrer cette notice et l’afficher dans une vue ou via une commande dédiée. Conservez le texte complet avec la distribution, même lorsqu’elle comporte un identifiant SPDX ou un lien.

Les composants tiers conservent leurs propres licences. [Mentions relatives aux composants tiers](../../Licenses/README.md)
