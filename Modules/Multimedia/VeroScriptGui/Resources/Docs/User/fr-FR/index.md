# Interface graphique

Gui fournit les arbres de widgets, les constructeurs, les attributs, les événements et ML/CSS. RmlUi est une implémentation de mise en page et de rendu sélectionnée séparément.

- [Framework et intégration RmlUi](Reference/Framework.md)
- [Balisage et styles](Reference/Markup.md)

`vs-gui` / `vs-rmlui`. CMake: `VeroScriptGui` / `VeroScriptRmlUi`; VS: `VS::Gui`.

[VS Code](../../../../../../../Extensions/Editor/VSCode/VeroScriptGuiVSCode/Resources/Docs/User/fr-FR/index.md) · [JetBrains GUI](../../../../../../../Extensions/Editor/JetBrains/VeroScriptGuiJetBrains/Resources/Docs/User/fr-FR/index.md)

`gui-compile` exige la prise en charge Application et produit le conteneur ZIP `.vsapp` standard. Celui-ci conserve le descripteur de démarrage, l’image GUI compilée, ses métadonnées de ressources et les fichiers explicitement intégrés. Les commandes GUI et les commandes CLI générales de vérification, d’exécution et inspect lisent le même conteneur. Pour exécuter un `.vsapp` GUI avec le Runtime autonome, installez et activez `vs-gui` et les paquets de backends compatibles requis dans l’environnement du projet. Recompilez les anciens fichiers GUI `.vsapp` bruts. Les backends suivent la politique de sélection de l’environnement installé ; l’hôte, le projet et les options peuvent la remplacer. Les éditeurs ne fixent pas RmlUi. [Gestionnaire de paquets](../../../../../../../VeroScriptPackageManager/Resources/Docs/User/fr-FR/index.md)

[Tutoriels: Collections, navigation et dialogues](../../../../../../../Resources/Docs/Tutorials/fr-FR/toolchain/24-gui-collections.md)

Les règles communes de sélection automatique, explicite et désactivée sont décrites dans [Sélection des backends de service](../../../../../../../VeroScript/Resources/Docs/User/fr-FR/introduction.md#backend-selection).

## Interactions bureau, contrôles, multi-fenêtre et extensibilité (0.6.1)

- **Dépôt de fichiers, boîtes de dialogue asynchrones et services bureau** : Platform, SDL3 et GUI prennent en charge `DropFiles` multi-fichiers (coordonnées logiques optionnelles, repli fenêtre, portée modale et dépôt texte distinct), les boîtes de dialogue asynchrones Ouvrir/Enregistrer/Dossier (`Context::ShowFileDialog`, `FileDialogOptions`, `FileDialogResult`) avec routage par génération de fournisseur/fenêtre/type/requestId, ainsi que les services bureau sur `Context` (presse-papiers typé, état de fenêtre, échelle d’affichage, thème système, réduction des animations/contraste élevé, ouvrir/révéler/imprimer un fichier, zone de notification, barre de menus native, notifications et glisser-déposer sortant).
- **Commandes, focus, contrôles et sélection multiple vérifiée** : Commandes et raccourcis de fenêtre (respectant la consommation de touche, l’IME, l’expiration des portées faibles et la portée modale), menus contextuels, `label-for`, `tab-index` local, `initial-focus`/`default-action`/`cancel-action` modaux, sélection multiple virtualisée vérifiée (`SelectionMode`, `SelectedKeys`, `SelectedKeysChanged`) sur `ListView`, `TableView` et `TreeView` (compatibilité `SelectedKey` préservée), `OnComplete` d’animation (`Completed`/`Cancelled`/`Replaced`), `CheckBox` tri-état, `ProgressBar` indéterminé, `ComboBox` filtrable, `FormField`, `ToolTip` au focus clavier (`OpenOnFocus`) et `ResolveDescription`.
- **Tableaux, virtualisation, grille réactive, gestes et espace de travail** : Redimensionnement/réordonnancement/édition en ligne/tri-filtre-regroupement typés et colonnes épinglées dans `TableView` ; lignes virtuelles à hauteur variable, virtualisation `TreeView` (`SetVirtualTree`) et ML déclaratif `bind:items`/`item-template`/`row-height`/`overscan` ; grille de formulaire réactive (`FGridTrack`, `FGridBreakpoint`, `ColumnSpan`/`RowSpan`) ; animations 2D `Transform` avec test d’impact inverse, pincement/rotation tactile `ImagePreview` (`PinchGesture`) et `transition` VSWCSS déclarative ; `DatePicker`, `TimePicker`, `ColorPicker`, `RichText`, `ToolBar`, `StatusBar`, `DockPanel` et `DockWorkspace` (`SerializeLayout`/`RestoreLayout`).
- **Multi-fenêtre, glisser-déposer, accessibilité, outillage, CSS externe et extensions** : `Gui::FApplication` multi-fenêtre, glisser-déposer pointeur/clavier intra-fenêtre (`FInWindowDragDropSession`) et migration inter-fenêtres (`FCrossWindowPanelMigrator`), instantané sémantique d’accessibilité (`CaptureAccessibilitySnapshot`) et pont UIA Win64 (`FWin32UiaBridge`), `gui-preview --inspect` et synchronisation JetBrains GUI, enregistrement/relecture déterministe (`FGuiRecorder`/`FGuiReplayer`), basculement atomique `SwitchResourceSnapshot` / `SwitchResourceSnapshotAtomic` avec rechargement à chaud `.vswcss` externe sans recompilation de script, pont d’extension dynamique `vs-gui-*` (`VeroScriptGuiExtensionBridge.h`), peinture de texture externe partagée (`FExternalTextureSurface`, `FPaintContext::DrawTexture`) et `FContext::SetWakeupCallback`, plus l’édition par graphèmes Unicode 17.0.0 UAX #29 en O(1).

- **Modules d'extension GUI optionnels (`vs-gui-media`, `vs-gui-cef`, `vs-gui-webview`)** : Installés indépendamment via le pont dynamique `vs-gui-*` (`OFF` par défaut dans CMake afin de préserver les builds GUI de base) : `vs-gui-media` (`VeroScriptGuiMedia`, basé sur `VeroScriptMedia` + `VeroScriptMediaGStreamer`) fournit les widgets de lecture multimédia ; `vs-gui-cef` (`VeroScriptGuiCEF`, basé sur `VeroScriptCEF`) fournit le rendu Chromium hors écran avec texture externe partagée et pont JS ; `vs-gui-webview` (`VeroScriptGuiWebView`, basé sur `VeroScriptWebView` + `VeroScriptWebViewBackend`) fournit les vues web natives du système (Windows WebView2, macOS WKWebView, Linux WebKitGTK).

<!-- docs-navigation -->

---

[Documentation utilisateur](../../../../../../../Resources/Docs/User/fr-FR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
