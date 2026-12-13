# Runtime 0.2.1

- Sous Windows, la CLI reconnaît les extensions prises en charge dans les chemins UTF-8 même si le nom contient des caractères absents de la page de codes système.
- L’adaptateur de débogage prend en charge le lancement préparé et l’attachement à un programme préparé si l’hôte annonce la capacité correspondante. Un hôte compatible peut signaler l’activité des coroutines en gardant la connexion de débogage ouverte pendant la suspension. Consultez le [débogage de programmes préparés par l’hôte](../../../../VeroScriptTooling/Resources/Docs/User/fr-FR/debugging.md#prepared-host-debugging).
- Le serveur de langage reconnaît la syntaxe des coroutines dans les contextes appropriés. Si un renommage LSP signale un retour chariot isolé, convertissez les documents concernés en LF ou CRLF et réessayez. Consultez les [fins de ligne pour le renommage](../../../../VeroScriptTooling/Resources/Docs/User/fr-FR/lsp.md#rename-line-endings).

Pour la mise à niveau, installez ou extrayez le [runtime correspondant](../../../../VeroScriptInstaller/Resources/Docs/User/fr-FR/index.md) avec sa bibliothèque standard et son répertoire `Vm/`. Vérifiez l’exécutable sélectionné avec `veroscript --version`. Reconstruisez les anciens bytecodes et applications avant le déploiement. Même une application `.vsapp` contenant les sources déclare la version exacte de Core dans son manifeste. Consultez les [conteneurs d’application](../../../../VeroScriptApplication/Resources/Docs/User/fr-FR/index.md) et la [référence de la CLI](../../../../VeroScriptCli/Resources/Docs/User/fr-FR/index.md).

---

[Notes de version](index.md) · [Guide de la version Core 0.2.1](core-0.2.1.md)

<!-- locale-navigation -->

[English](../en-US/runtime-0.2.1.md) · [Deutsch](../de-DE/runtime-0.2.1.md) · [Español](../es-ES/runtime-0.2.1.md) · **Français** · [Italiano](../it-IT/runtime-0.2.1.md) · [日本語](../ja-JP/runtime-0.2.1.md) · [한국어](../ko-KR/runtime-0.2.1.md) · [Português](../pt-BR/runtime-0.2.1.md) · [Русский](../ru-RU/runtime-0.2.1.md) · [简体中文](../zh-CN/runtime-0.2.1.md) · [繁體中文](../zh-TW/runtime-0.2.1.md)
