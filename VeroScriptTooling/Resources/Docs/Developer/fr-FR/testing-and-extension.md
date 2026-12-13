# Tests et règles d’extension de Tooling

Cette page décrit les règles de compatibilité à respecter pour étendre la couche d’outillage.

## Couverture fonctionnelle et des protocoles

Chaque fonctionnalité publique doit être testée au niveau des résultats qu’elle renvoie. Une fonctionnalité qui passe par LSP ou DAP exige aussi des tests de sérialisation et de transport. Les tests LSP couvrent le découpage des messages en trames, la corrélation JSON-RPC, les entrées mal formées, l’initialisation, les notifications de cycle de vie, la synchronisation incrémentale, les versions de document, l’annulation, les diagnostics et la configuration. Ils couvrent aussi la complétion, la génération de redéfinitions et d’implémentations de membres d’interface, le survol, la navigation, les symboles, les jetons sémantiques, l’aide à la signature, les références, la mise en évidence, le renommage, le formatage, les symboles de l’espace de travail, l’arrêt et la sortie, ainsi que les erreurs de méthode non prise en charge.

Les tests de complétion vérifient le classement selon la correspondance textuelle, `sortText`, la règle prudente de `preselect`, le regroupement des surcharges par nom visible et la génération de squelettes de méthode compilables. Les tests de jetons sémantiques vérifient les plages de repli de l’analyse lexicale, la récupération sur un document incomplet, l’emploi de `keyword` pour les types primitifs et celui de `type` pour les types conteneurs. Les tests de types intégrés vérifient aussi le survol localisé, l’absence de définition dans le code source et le refus du renommage.

Pour une complétion qualifiée, vérifiez que les champs `Label` et `InsertText` gardent le nom final utilisé pour l’insertion. `LabelDescription` doit être sérialisé dans `labelDetails.description`. Le champ facultatif `$valencePresentation` doit contenir des plages d’affichage UTF-16 exactes et préserver le filtrage et le tri.

Pour les segments d’espace de noms, vérifiez que la complétion d’une expression ou d’une instruction ajoute `::` uniquement si la plage remplacée n’est pas suivie d’un séparateur. Pour une cible de `using namespace`, la complétion insère seulement le nom final.

Les tests d’espace de travail couvrent les versions de fichiers fournies en mémoire, l’analyse des fichiers importés, les chemins d’importation, les définitions et macros prédéfinies, les imports circulaires, l’accès à l’échelle du projet, l’ordre des catalogues de liaisons, les définitions en double, le rechargement des catalogues et la suppression des diagnostics obsolètes. Les tests de localisation vérifient la concordance des clés et des paramètres de substitution, la langue de repli, la stabilité des identifiants de diagnostic et le texte localisé des types intégrés. Ils vérifient aussi la préservation des identifiants du protocole et du langage ainsi que la localisation des descriptions de complétion générée et des titres `refactor.rewrite`, avec leurs paramètres de signature. Les tests découvrent les répertoires des catalogues à l’exécution. Ne supposez aucun nombre fixe de langues.

## Limite d’extension

Ajoutez la sémantique du langage au cœur en premier. Tooling utilise les API publiques relatives au code source, à l’AST, aux diagnostics, aux métadonnées de module et au débogage. Toute requête d’outillage doit respecter cette limite et laisser privés les états internes du compilateur et de la VM.

Pour chaque nouvelle fonctionnalité, mettez à jour ces contrats ensemble.

1. Types publics des résultats et options, y compris les règles liées à la source, aux plages, aux versions et aux échecs.
2. Service direct et comportement dans l’espace de travail.
3. Sérialisation du protocole et annonce des capacités lorsque le comportement est sûr et complet.
4. Localisation des textes destinés à l’utilisateur.
5. Tests ciblés de fonctionnalité, de localisation et de transport.

Chaque capacité LSP annoncée doit correspondre à un gestionnaire opérationnel et sûr. Un gestionnaire doit uniquement renvoyer des modifications et des emplacements fondés sur le résultat réel. Le serveur annonce la résolution d’éléments de complétion, la définition de type, l’implémentation, les plages de sélection, les liens de document, les jetons sémantiques complets et différentiels et le formatage du document, d’une plage et à la saisie. Les types d’action annoncés sont `source.formatDocument`, `source.organizeImports` et `refactor.rewrite`. L’organisation des imports est proposée si des imports strictement identiques peuvent être supprimés en toute sécurité. La réécriture peut générer une méthode héritée ou une implémentation de méthode d’interface à l’emplacement vide du curseur dans le corps d’un type. Le formatage d’une plage étend la sélection aux lignes physiques complètes et renvoie la plage effectivement remplacée.

## Échecs et récupération

Les documents mal formés, entrées incomplètes, requêtes invalides, annulations, définitions de catalogue en double, langues non prises en charge et états d’espace de travail obsolètes sont des situations attendues. La récupération doit laisser l’hôte réactif et s’appuyer sur les déclarations, plages, diagnostics et modifications réellement disponibles.

Un résultat vide, un échec de transport ou de protocole, un diagnostic du langage, une erreur de trame et une requête JSON-RPC invalide sont des résultats distincts. Le service direct, l’adaptateur et l’hôte doivent préserver cette distinction. Ignorez les changements dont la version est inférieure ou égale à celle suivie. Publiez une liste vide de diagnostics lorsqu’un document devient valide. Effacez les diagnostics précédents d’un fichier importé qui disparaît d’un nouveau résultat d’analyse.

## Points à vérifier

Avant de publier une modification, vérifiez les points suivants.

- Les en-têtes publics et l’implémentation s’accordent sur la forme des résultats et des options.
- Les plages de code source et les modifications utilisent les mêmes conventions de coordonnées.
- L’identité des documents, la durée de vie des versions en mémoire et les contrôles de version sont préservés.
- Les diagnostics de fichiers importés et le nettoyage des résultats obsolètes sont testés.
- Chaque capacité annoncée a un gestionnaire et un test.
- Les messages localisés sont testés et préservent leurs paramètres de substitution.
- Le classement des complétions correspond à `sortText`. Les correspondances faibles ou ex æquo ne sont jamais présélectionnées de force.
- Les clés de survol des types intégrés sont présentes pour chaque langue. Leur identifiant, l’absence de définition dans le code source et le refus de renommage restent invariants.
- Les légendes des jetons sémantiques et les plages de récupération lexicale sont documentées et testées.
- Les jetons du protocole, identifiants, chemins et fragments de code restent exacts.
- Les pages utilisateur correspondantes sur Tooling et LSP décrivent le contrat.

## Couverture du débogage et de DAP

Les tests de débogage couvrent le chargement du code source et des fichiers, les versions en mémoire, les points d’arrêt conditionnels, les motifs d’arrêt à l’entrée et en mode pas à pas, la sortie standard et la sortie d’erreur, et l’indépendance du succès par rapport au code de sortie du script. Ils couvrent aussi les variables locales et leurs éléments enfants, l’évaluation d’expressions, l’écriture dans ces valeurs, la profondeur maximale d’appel, les instantanés de stratégie JIT et la sélection de `Vm` en présence d’un débogueur.

Pour les points d’arrêt, testez la ligne d’arrêt des déclarations et initialiseurs sur plusieurs lignes, la correspondance des lignes après prétraitement, les échecs hors plage ou sur ligne inactive, les imports dont le nom de fichier est identique et l’absence de coût d’instructions pour les marqueurs d’arrêt du compilateur.

Les tests de l’adaptateur DAP vérifient tout le cycle, de l’initialisation au lancement ou à l’attachement, puis les points d’arrêt, la fin de configuration, les arrêts, les sorties, la fin du processus, la terminaison de session et la déconnexion. Testez dans le rappel d’arrêt les méthodes qui y sont réservées. Lors d’une exécution locale, une déconnexion reprend l’exécution si elle est suspendue. Une fois l’exécution terminée, `ConfigurationDone` nettoie la session avant de rendre la main. Les pointeurs de liaisons actives et le catalogue sérialisé exigent des tests séparés, dans le processus et hors processus. Vérifiez aussi les points d’arrêt en attente avant le lancement, les identifiants DAP stables, les lignes vérifiées après ajustement, les messages localisés des points d’arrêt non vérifiés et les événements `breakpoint` avec `reason: "changed"` après chargement.

Les nouveaux adaptateurs de protocole utilisent `VeroScriptDebugSession` et `VeroScriptDapAdapter` pour la compilation, l’inspection de la VM, la résolution des points d’arrêt et la durée de vie des valeurs. Les tests du transport vérifient séparément le JSON et le découpage en trames tout en préservant le contrat DAP dans le processus. Les tests TCP couvrent l’écoute en IPv4, `Port == 0`, `OnListening`, les sessions successives de `MaxSessions`, le traitement d’une terminaison normale et la déconnexion du client. Les tests des requêtes DAP couvrent les métadonnées d’initialisation, la langue, les arguments du script, les racines de la bibliothèque standard, le répertoire de travail, l’environnement limité à la session, l’entrée initiale et la validation des limites des collections.

<!-- docs-navigation -->

---

[Documentation développeur](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/fr-FR/index.md)

Langue: [en-US](../en-US/testing-and-extension.md) · [de-DE](../de-DE/testing-and-extension.md) · [es-ES](../es-ES/testing-and-extension.md) · [fr-FR](testing-and-extension.md) · [it-IT](../it-IT/testing-and-extension.md) · [ja-JP](../ja-JP/testing-and-extension.md) · [ko-KR](../ko-KR/testing-and-extension.md) · [pt-BR](../pt-BR/testing-and-extension.md) · [ru-RU](../ru-RU/testing-and-extension.md) · [zh-CN](../zh-CN/testing-and-extension.md) · [zh-TW](../zh-TW/testing-and-extension.md)
