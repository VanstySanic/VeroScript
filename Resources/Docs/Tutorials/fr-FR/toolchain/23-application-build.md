# Construire bibliothèque et application

Prérequis : CLI compatible avec services Build/Application, stockage accessible en écriture et exemple hello distribué. Contenu de script seulement, sans fournisseur natif ni service réseau.

Remplacez `/absolute/hello` par un chemin absolu de votre système, par exemple `C:/work/hello` sous Windows.

1. Repérez l’exemple `hello` à partir du lien vers le manifeste. Copiez le dossier entier vers le chemin absolu accessible en écriture que vous avez choisi. Conservez `src` et `package`. Consultez le plan, puis construisez la cible `application` avec le profil `release`. La bibliothèque requise est construite automatiquement.

   [veroscript-build.json](../../../../../VeroScriptBuild/Resources/Examples/hello/veroscript-build.json)

```sh
veroscript build --path /absolute/hello --profile release --target application --plan --json
veroscript build --path /absolute/hello --profile release --target application
veroscript /absolute/hello/dist/release/portable/application/sample.vsapp
```

2. Le plan décrit les dépendances sans exécuter d’étapes personnalisées. La construction réussie produit dist/release/portable/application/sample.vsapp et la bibliothèque. L’application affiche result: 42 et rend 0. Corrigez tout échec avant exécution ; produire un fichier ne prouve pas son exécution.

3. Remplacez la réponse de bibliothèque par 43, recréez le plan et reconstruisez : result: 43 attendu. Ne modifiez pas le conteneur généré, gardez sources/configuration comme entrées.

[Build](../../../../../VeroScriptBuild/Resources/Docs/User/fr-FR/index.md) · [Application](../../../../../VeroScriptApplication/Resources/Docs/User/fr-FR/index.md)

## Entrées sources

- [veroscript-build.json](../../../../../VeroScriptBuild/Resources/Examples/hello/veroscript-build.json)
- [src/main.vs](../../../../../VeroScriptBuild/Resources/Examples/hello/src/main.vs)
- [src/library.vs](../../../../../VeroScriptBuild/Resources/Examples/hello/src/library.vs)
- [package/veroscript-package.json](../../../../../VeroScriptBuild/Resources/Examples/hello/package/veroscript-package.json)
- [package/scripts/library.vs](../../../../../VeroScriptBuild/Resources/Examples/hello/package/scripts/library.vs)

## Flux des dépendances externes verrouillées

Pour empaqueter une application bureau dont les dépendances s'installent au premier lancement depuis un manifeste verrouillé :

1. Utilisez une cible concrète non portable (`"platform": "host"`) dans `veroscript-build.json`, placez `veroscript-project.json` et `veroscript.lock` à la racine du projet et ajoutez une cible bundle avec `"environment": {"mode": "external", "provision": "locked"}`.
2. Construisez le bundle (`veroscript build --path /absolute/project`).
3. Vérifiez le comportement en lecture seule avant le premier lancement (`--check` et `--no-install` quittent avec un code non nul sans créer `--application-data-root`), puis lancez à froid, à chaud et testez l'export manuel :

```sh
veroscript-runtime --check --offline --application-data-root /absolute/data-root /absolute/ext-locked.vsapp
veroscript-runtime --offline --application-data-root /absolute/data-root /absolute/ext-locked.vsapp -- arg1
veroscript-runtime --offline --no-install --application-data-root /absolute/data-root /absolute/ext-locked.vsapp -- arg1
veroscript-runtime --check --offline --application-data-root /absolute/data-root /absolute/ext-locked.vsapp

# Export manuel pour Runtime consommateur :
veroscript-runtime --export-dependencies /absolute/export-dir /absolute/ext-locked.vsapp
veroscript install --path /absolute/export-dir --locked --offline
veroscript-runtime --path /absolute/export-dir /absolute/ext-locked.vsapp -- arg1
```

Résultat attendu : le premier `--check` échoue sans créer `/absolute/data-root` ; le lancement à froid installe l'environnement verrouillé exact ; le lancement à chaud et le second `--check` réussissent sans réinstaller ; `--export-dependencies` exporte `veroscript-project.json` et `veroscript.lock`.

<!-- docs-navigation -->

---

[Tutoriels](../index.md)

Langue: [en-US](../../en-US/toolchain/23-application-build.md) · [de-DE](../../de-DE/toolchain/23-application-build.md) · [es-ES](../../es-ES/toolchain/23-application-build.md) · [fr-FR](23-application-build.md) · [it-IT](../../it-IT/toolchain/23-application-build.md) · [ja-JP](../../ja-JP/toolchain/23-application-build.md) · [ko-KR](../../ko-KR/toolchain/23-application-build.md) · [pt-BR](../../pt-BR/toolchain/23-application-build.md) · [ru-RU](../../ru-RU/toolchain/23-application-build.md) · [zh-CN](../../zh-CN/toolchain/23-application-build.md) · [zh-TW](../../zh-TW/toolchain/23-application-build.md)
