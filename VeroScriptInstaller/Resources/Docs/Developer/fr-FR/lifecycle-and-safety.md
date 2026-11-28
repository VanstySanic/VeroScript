# Cycle de vie et sécurité du programme d’installation

## Composants et préparation

`Core/` gère la validation des manifestes, les archives de distribution, les métadonnées des paquets, la sécurité des chemins, les informations de plateforme, les nouvelles tentatives et le moteur d’installation. `App/` fournit l’interface graphique et affiche la progression dans la langue choisie. `Tool/` fournit les points d’entrée pour la création de l’archive et la compilation. Le moteur peut être utilisé indépendamment de l’interface graphique.

Le moteur prépare les fichiers de chaque composant sélectionné, vérifie les copies, écrit un enregistrement d’installation puis valide la transition. Cet enregistrement contient l’identité du produit, les répertoires racines des composants, les fichiers gérés, l’empreinte du manifeste et les modifications apportées à `PATH` pour le runtime.

Avant toute modification de `PATH` ou des répertoires actifs, le moteur écrit de manière atomique un journal de transaction à côté de chaque racine de composant concernée. Il prend un verrou exclusif par répertoire parent. Un appel ultérieur d’installation, de réparation ou de désinstallation, ou un appel à `LoadRecordAsync`, récupère une transaction préparée et interrompue ou termine le nettoyage d’une transaction dont la validation a été enregistrée durablement. La réconciliation des journaux préserve une validation terminée en cas d’arrêt pendant l’écriture du marqueur final.

Une copie du journal, choisie de manière déterministe, fait foi pour la validation durable. Elle est supprimée en dernier. Un échec de nettoyage des sauvegardes après validation fait l’objet d’une nouvelle tentative lors d’une opération ultérieure. L’installation reste signalée comme réussie. Un retour à l’état antérieur mené à terme est également enregistrée comme état terminal avant la suppression des journaux. La suppression partielle des copies ne peut donc pas rejouer d’anciennes modifications de `PATH` après le démarrage d’une nouvelle installation.

`LoadRecordAsync` récupère les transactions trouvées à côté de la racine demandée avant d’ouvrir `.veroscript-install.json`. L’interface graphique suit ce chemin au démarrage d’une réparation ou d’une désinstallation, et `Tool/` l’utilise pour charger l’enregistrement. Un enregistrement déplacé temporairement dans une sauvegarde peut ainsi être restauré avant l’affichage. Si un autre programme d’installation détient le verrou, le chargement peut échouer avec une erreur de verrouillage. La récupération respecte ce verrou.

Avant de charger l’ancien enregistrement, le moteur vérifie les racines de destination sélectionnées et, s’il est fourni, le répertoire qui contient `ExistingInstallRecordPath`. Une nouvelle tentative peut donc récupérer un déplacement interrompu même si la destination choisie a changé. Les états de transaction sont `prepared`, `committed` et `rolledback`. Les journaux en état terminal servent au nettoyage et ne réappliquent aucune modification de `PATH`.

## Limites de sécurité

Les racines de destination ne doivent chevaucher ni les fichiers protégés du paquet ni une autre racine de destination. Le moteur contrôle les destinations gérées et leurs répertoires parents pour détecter les liens. Chaque chemin relatif est résolu sous la racine prévue. Le moteur refuse les tentatives de traversée ou de sortie par chemin absolu, les entrées étrangères et les cas où la propriété d’un fichier est ambiguë. Une nouvelle tentative sur le système de fichiers ne transforme jamais une opération partielle en succès.

## Réparation, déplacement et désinstallation

La réparation exige que la version du produit, la plateforme, l’architecture et l’empreinte du manifeste correspondent à l’enregistrement. Avant un déplacement, le moteur vérifie l’enregistrement existant, ceux des composants voisins, la propriété des fichiers, la sécurité de la destination et les chemins préparés. La désinstallation met d’abord de côté les fichiers qui ne sont pas gérés, retire l’entrée `PATH` qu’elle possède et valide tous les composants dans une seule transaction récupérable. Elle retire seulement les fichiers répertoriés et les entrées `PATH` qu’elle possède. Les autres fichiers sont conservés.

Un échec avant la validation durable entraîne un retour à l’état antérieur. Si celui-ci échoue, les journaux et les sauvegardes restent disponibles pour une récupération ultérieure. Le nettoyage qui suit la validation peut échouer sans que l’installation réussie soit signalée comme un échec.

Laissez en place les journaux de transaction, les répertoires de préparation et les sauvegardes pendant une opération active ou en attente de récupération. Relancez la même opération avec l’enregistrement ou la racine d’origine. Si la récupération échoue à nouveau, conservez ces fichiers et examinez l’erreur signalée pour le système de fichiers ou `PATH` avant de réessayer.

## Couverture de régression

Les tests couvrent l’installation, la mise à jour, le déplacement, le retrait d’un composant facultatif, la réparation et la désinstallation. Ils vérifient la conservation des fichiers de l’utilisateur et la gestion des entrées `PATH`. Les cas de récupération couvrent la réconciliation des journaux entre plusieurs répertoires parents, les journaux terminaux résiduels, le chargement de l’enregistrement avant l’ouverture de l’interface graphique et une nouvelle tentative de déplacement à partir de la racine d’origine. Suivez la [procédure de validation de publication](release-validation.md) pour vérifier le candidat, consigner les résultats et distinguer les tests du moteur des essais manuels de l’interface graphique.

<!-- docs-navigation -->

---

[Documentation développeur](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/fr-FR/index.md)

Langue: [en-US](../en-US/lifecycle-and-safety.md) · [fr-FR](lifecycle-and-safety.md) · [ja-JP](../ja-JP/lifecycle-and-safety.md) · [ko-KR](../ko-KR/lifecycle-and-safety.md) · [zh-CN](../zh-CN/lifecycle-and-safety.md) · [zh-TW](../zh-TW/lifecycle-and-safety.md)
