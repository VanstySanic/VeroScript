# Interface graphique

Gui fournit les arbres de widgets, les constructeurs, les attributs, les événements et ML/CSS. RmlUi est une implémentation de mise en page et de rendu sélectionnée séparément.

- [Framework et intégration RmlUi](Reference/Framework.md)
- [Balisage et styles](Reference/Markup.md)

`vs-gui` / `vs-rmlui`. CMake: `VeroScriptGui` / `VeroScriptRmlUi`; VS: `VS::Gui`.

[VS Code](../../../../../../../Extensions/Editor/VSCode/VeroScriptGuiVSCode/Resources/Docs/User/fr-FR/index.md) · [JetBrains GUI](../../../../../../../Extensions/Editor/JetBrains/VeroScriptGuiJetBrains/Resources/Docs/User/fr-FR/index.md)

`gui-compile` exige la prise en charge Application et produit le conteneur ZIP `.vsapp` standard. Celui-ci conserve le descripteur de démarrage, l’image GUI compilée, ses métadonnées de ressources et les fichiers explicitement intégrés. Les commandes GUI et les commandes CLI générales de vérification, d’exécution et inspect lisent le même conteneur. Pour exécuter un `.vsapp` GUI avec le Runtime autonome, installez et activez `vs-gui` et les paquets de backends compatibles requis dans l’environnement du projet. Recompilez les anciens fichiers GUI `.vsapp` bruts. Les backends suivent la politique de sélection de l’environnement installé ; l’hôte, le projet et les options peuvent la remplacer. Les éditeurs ne fixent pas RmlUi. [Gestionnaire de paquets](../../../../../../../VeroScriptPackageManager/Resources/Docs/User/fr-FR/index.md)

[Tutoriels: Collections, navigation et dialogues](../../../../../../../Resources/Docs/Tutorials/fr-FR/toolchain/24-gui-collections.md)

Les règles communes de sélection automatique, explicite et désactivée sont décrites dans [Sélection des backends de service](../../../../../../../VeroScript/Resources/Docs/User/fr-FR/introduction.md#backend-selection).

## Interactions bureau, contrôles de base et édition Unicode 17.0.0 (0.5.1)

- **Glisser-déposer de fichiers et boîtes de dialogue natives** : Platform, SDL3 et GUI prennent en charge le dépôt multi-fichiers (coordonnées logiques optionnelles, portée modale) et les boîtes de dialogue asynchrones Ouvrir/Enregistrer/Dossier.
- **Interactions clavier et sélection** : Commandes et raccourcis de fenêtre, menus contextuels, étiquettes de formulaire et `TabIndex` local, focus initial et actions par défaut/annulation de `Dialog`, ainsi que la sélection multiple virtualisée pour `ListView`, `TableView` et `TreeView`.
- **Édition par grappes de graphèmes Unicode 17.0.0 (UAX #29)** : L'édition et la navigation dans `TextBox`/`TextArea` suivent les frontières de graphèmes Unicode 17.0.0 (alignées sur SheenBidi 3.0.0).
- **Basculement atomique des ressources** : `FContext::SwitchResourceSnapshot` valide et remplace les instantanés de ressources de manière atomique.

<!-- docs-navigation -->

---

[Documentation utilisateur](../../../../../../../Resources/Docs/User/fr-FR/index.md)

[en-US](../en-US/index.md) · [fr-FR](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
