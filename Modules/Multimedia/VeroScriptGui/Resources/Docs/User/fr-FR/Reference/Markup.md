# VSWML et VSWCSS

> Cette page décrit le chargement natif `FMarkupProgram`. Les imports VS, le schéma des annotations, les builders, les propriétés/événements personnalisés et les fabriques typées sont décrits dans le [guide du framework](Framework.md). Les restrictions ci-dessous concernent cette API native.

Utilisez l’API publique `VeroScriptGuiMarkup.h` pour charger le balisage dans un arbre `FWidget` avec des propriétés typées et des événements routés, puis rattachez-le à un contexte existant. Texte, polices, images, dessin personnalisé et contrôles de base sont pris en charge. Le chargeur natif ne déclare que `Widget` par défaut ; utilisez la compilation VS avec Schema pour la bibliothèque de contrôles et ses propriétés/événements typés, ou fournissez explicitement des fabriques natives. Le format ne nécessite aucun moteur de mise en page ou de rendu particulier.

## Chargement

```cpp
#include "VeroScriptGuiMarkup.h"
#include <utility>

bool LoadMarkupUi(const std::string& Entry,
				  std::shared_ptr<VeroScript::Gui::FWidget>& OutRoot,
				  std::string& Error)
{
	using namespace VeroScript;
	Gui::FMarkupSource Source;
	Gui::FMarkupDiagnostic Diagnostic;
	if (!Gui::ReadMarkupFile({}, Entry, Source, Error))
	{
		return false;
	}
	Gui::FMarkupCompileOptions Options;
	Options.Read = Gui::ReadMarkupFile;
	auto Program = Gui::FMarkupProgram::Compile(Source, Options, Diagnostic);
	if (!Program)
	{
		Error = Diagnostic.Format();
		return false;
	}
	auto Root = Program->Create({}, Diagnostic);
	if (!Root)
	{
		Error = Diagnostic.Format();
		return false;
	}
	OutRoot = std::move(Root);
	Error.clear();
	return true;
}
```

Rattachez la racine renvoyée à un `FContext` existant avec `SetRoot`, puis effectuez un `Update` réussi avant le rendu. La fonction de chargement ne crée ni fenêtre, ni périphérique, ni backend.

L’hôte choisit le chemin d’entrée. Les références `src` internes se résolvent relativement au fichier déclarant, indépendamment du répertoire de travail ; un `FMarkupReader` personnalisé peut employer des identités de modules ou de ressources opaques. `GetDependencies` expose les instantanés immuables des sources directement lues ; Core gère les imports VS transitifs. La compilation ne nécessite ni fenêtre ni GPU. Chaque `Create` produit des widgets et un état script indépendants. Les instances survivent au programme compilé. Le rechargement et la recompilation via `FMarkupProgram::Create` sont explicites, sans rechargement à chaud ni migration automatique d’état ; pour le rechargement à chaud de feuilles `.vswcss` externes sans recompiler les scripts, utilisez `FContext::SwitchResourceSnapshotAtomic`.

Les chemins de fichiers passés en chaînes sont en UTF-8. Lorsque des sources MSVC ou des macros générées contiennent des chemins non-ASCII, compilez ces sources avec `/utf-8`.

## Balisage et composants

- UTF-8, une seule racine, syntaxe XML sensible à la casse, attributs entre guillemets, commentaires, CDATA, cinq entités XML nommées et entités numériques. `bind:` et `on:` sont intégrés ; ne déclarez pas `xmlns`.
- Tout widget enregistré peut être la racine d’instance ordinaire. Chaque widget peut contenir plusieurs enfants ; balises appariées et auto-fermantes sont équivalentes.
- Directives racine : plusieurs `import`/`style`, au plus un `script`. Les imports `.vswml` doivent contenir des composants ; les imports `.vs` contiennent du script. Les styles acceptent `src` ou du contenu en ligne. Les directives imbriquées dans des widgets sont rejetées.
- Les noms originaux de propriétés et leurs Marks fonctionnent, par exemple `Width`/`width`, `HitTest`/`hit-test` ; les doubles orthographes pour une même propriété sont rejetées. ML réserve `id` et `class` en minuscules ; leurs valeurs sont sensibles à la casse.
- Les attributs ordinaires sont des littéraux fixes. `bind:gap="ReadGap"` ou `bind:gap="{ Count + 1 }"` installe un getter. `on:pointer-down="Increment"` ou `on:pointer-down="{ Count = Count + 1; }"` installe un gestionnaire. Le code entre accolades utilise des expressions/instructions VS normales.

```xml
<Widget id="root">
    <import src="card.vswml" />
    <style src="page.vswcss" />
    <preview-card id="first"><Widget Height="20px" /></preview-card>
    <PreviewCard id="second" />
</Widget>
```

```xml
<!-- card.vswml -->
<component type="Demo::PreviewCard" mark="preview-card" base="Widget">
	<template><Widget id="content" Height="40px" /></template>
	<style>:root { padding: 8px; } #content { background-color: #4080c0; }</style>
</component>
```

`type` est le nom de type VS qualifié ; son nom court et le `mark` facultatif servent de balises. Un composant possède exactement un `template`. `base` peut désigner un composant ML importé ou une fabrique native enregistrée. Modèles et styles se déploient de la base vers le dérivé ; la récursion est rejetée. Il s’agit d’héritage de modèles au niveau frontal, et non du protocole complet d’export/héritage de classes VS/ML arbitraires.

Les modèles de composants disposent d’espaces privés d’ID, de styles et de script. Les pages voient la racine du composant, pas ses éléments internes. `FMarkupProgram::Find(componentRoot, "content")` interroge la portée du composant. Les enfants ajoutés au site d’utilisation conservent leur portée de déclaration. Les enfants internes existants des fabriques natives sont également privés. Un `AddChild` natif arbitraire après création n’ajoute pas automatiquement l’appartenance à une portée ML. Les ID dupliqués échouent, y compris lors de changements d’ID atomiques.

## Styles et propriétés

```css
:root { --space: 8px; layout: vertical; padding: 12px; gap: var(--space); }
preview-card { height: 80px; background-color: #203040; }
#first { padding: 10px 12px; }
Widget > .accent { width: 50%; }
preview-card:hover { background-color: #4080c0; }
```

Sélecteurs : type original/Mark, `*`, `.class`, `#id`, composés, descendant, `>`, listes séparées par des virgules ; états : `:root`, `:hover`, `:active`, `:focus`, `:focus-within`, `:disabled`, `:checked`, `:read-only`. Les états se rafraîchissent dans `Update` après la distribution des entrées. Transférez les événements Platform normalisés d’annulation, de focus/cycle de vie et de réinitialisation ; une réinitialisation efface l’état GUI.

Priorité : défaut → thème → styles du modèle → styles d’utilisation → littéral/getter local. Dans une portée, on compare la spécificité ID, classe/état et type, puis l’ordre source. La priorité des portées passe avant la spécificité entre portées. `FMarkupProgram::SetTheme` définit/retire le thème du runtime des instances. `SetClasses`/`SetId` affectent la mise à jour suivante. Seules les propriétés autorisées pour les styles sont acceptées en CSS. Les propriétés de base exposent des getters ; le compilateur utilise les schémas `GuiProperty` pour distinguer les valeurs simples des propriétés `Attribute` liables sur les contrôles concrets.

| Noms originaux | Marks CSS | CSS autorisé |
| --- | --- | --- |
| Width, Height, Padding, Gap | width, height, padding, gap | Oui |
| Layout, Visibility, Opacity, Background | layout, visibility, opacity, background-color | Oui |
| HitTest, Enabled, Focusable | hit-test, enabled, focusable | Non ; ML/configuration locale uniquement |

Les longueurs acceptent nombres, `px`/`dp`, pourcentages et `auto`, selon la validation de la propriété. Padding accepte une à quatre longueurs en pixels positives ou nulles. Background accepte le RGB/RGBA hexadécimal, `rgb`/`rgba` et les couleurs nommées de base, convertissant le sRGB en RGBA linéaire natif. L’analyse ne modifie pas la locale du processus. Les propriétés personnalisées héritent des valeurs calculées du parent et prennent en charge `var(--name, fallback)` avec replis imbriqués. Variables manquantes, cycles et types résultants invalides indiquent leur position source. L’héritage des variables reste dans un même runtime ML ; la typographie hérite comme décrit ci-dessous, tandis que les autres propriétés ordinaires n’adoptent pas les règles d’héritage HTML.

Sélecteurs non pris en charge, RCSS arbitraire, `!important`, règles `@` et animations CSS à images clés (`@keyframes`) sont diagnostiqués (les propriétés déclaratives `transition` VSWCSS sont prises en charge en 0.6.1). Contrôles/propriétés/événements inconnus et nœuds texte bruts sont des erreurs. `Set` remplace un getter local ; `Clear` supprime la source locale et révèle le style/défaut courant sans restaurer un ancien getter. Les erreurs de getter font échouer la mise à jour.

## Scripts VS facultatifs

Compilez avec `-DVEROSCRIPT_GUI_SCRIPTING=ON` et liez `VeroScript::GuiScript`. Il réutilise la cible `VeroScriptCpp` de l’hôte ou trouve le SDK C++ Runtime correspondant via `CMAKE_PREFIX_PATH`. Le balisage/les styles statiques ne nécessitent aucune dépendance Core. Configurez `FMarkupScriptOptions.Engine` comme pour une intégration VS ordinaire, puis passez `MakeMarkupScriptFactory(options)` à `Program->Create`.

```xml
<Widget>
    <script><![CDATA[
    public:
        int64 Count = 0;
        @GuiMethod(Mark = "increment")
        void Increment()
        {
            Count = Count + 1;
        }
    ]]></script>
    <Widget id="bar" Height="32px"
            bind:width="{ VS::Gui::Length::Percent(20 + cast&lt;double&gt;(Count % 8) * 10) }"
            on:pointer-down="increment" />
</Widget>
```

Le script en ligne contient des membres de classe. Les pages reçoivent un objet d’état indépendant ; l’état d’un composant dérive de `VS::Gui::Widget` et référence sa racine native existante. L’arbre complet est construit avant la construction de l’état script puis l’installation des getters/événements. Les constructeurs peuvent consulter les `elements` initialisés, mais montage et mise en page ne sont pas encore terminés. Les liaisons se rafraîchissent à chaque `Update` selon les règles habituelles de cache, de dépendances et de lecture seule.

Une page ordinaire peut utiliser `<script src="logic.vs" type="App::Logic" />`. Le `context` généré est une instance de cette classe. Les membres publics non qualifiés s’y résolvent, les variables locales les masquent normalement et les règles d’accès VS s’appliquent. Les expressions sans état fonctionnent sans bloc script. L’hôte peut fournir un `IMarkupScriptContext` comme troisième argument de `Create` à la place d’un bloc script ; les deux ne peuvent pas coexister. Les composants utilisent leur propre contexte.

Les noms intégrés sont `self`, `context`, `elements` ; les gestionnaires reçoivent aussi `sender`, `event`, `arg0`/`arg1`. Le contexte en ligne est l’état courant ; le `this` d’un composant expose les méthodes de base `GetX`/`SetX`/`ClearX`. `elements.Find(id)` peut renvoyer nul ; `Require(id)` échoue s’il manque. Les vues retiennent les widgets faiblement. Les méthodes nommées exigent `@GuiMethod` ; nom original et Mark facultatif fonctionnent tous deux. Les noms d’annotation GUI et leurs options ignorent la casse ASCII ; les annotations Core restent sensibles à la casse par défaut, et `find_arguments(name)` compare exactement le nom enregistré. Les valeurs Mark restent sensibles à la casse. Les gestionnaires routés acceptent zéro argument, `Event`, `Widget` sender, ou sender plus `Event` ; les signatures incompatibles/ambiguës échouent. Les gestionnaires routés renvoient `void`. Les délégués `GuiEvent` personnalisés conservent leurs types déclarés via le compilateur.

`Event` expose Target/CurrentTarget, X/Y/DeltaX/DeltaY/Pressure, Type/Key/ScanCode/Button/Modifiers/Buttons, PointerId/DeviceId/WindowId/TimestampNanoseconds, Text/SelectionStart/SelectionLength, Repeat/Synthetic. Les valeurs numériques suivent les contrats Platform. `StopPropagation`, `StopImmediatePropagation` et `PreventDefault` ne sont valides que pendant la distribution synchrone. Un événement conservé garde des données d’entrée et des références faibles, non une pile native empruntée.

Les expressions ordinaires de la bibliothèque standard fonctionnent : après import d’`attribute.vs`, `{ Value.get() }` lit un `std::attribute<double>` et un événement peut appeler `Value.set(...)` pour la mise à jour suivante. Localisation et formatage utilisent les appels VS ordinaires et les services Core ; `Text` et les contrôles éditables sont disponibles ; aucune syntaxe implicite de clé de localisation ML n’existe.

Les directives `import` ML utilisent le lecteur fourni ; `ReadMarkupFile` ne résout que des références relatives au système de fichiers. Pour importer une bibliothèque standard depuis ML, fournissez un lecteur adapté ou effectuez l’import Core normal dans un fichier VS externe.

La configuration du moteur conserve les règles habituelles de durée de vie d’intégration. Les catalogues `ModuleEnvironment` existants sont composés avec Gui sans muter l’environnement publié ; les conflits sont des erreurs. Compilation, création, appels et destruction s’effectuent sur le thread propriétaire. Si un état script est libéré ailleurs, appelez `CollectMarkupScripts` sur son thread créateur avant d’arrêter l’hôte.

Les fabriques natives doivent retourner des widgets neufs sur le thread propriétaire, descendants compris ; les nœuds déjà initialisés ou associés au ML sont rejetés. Les expressions/blocs de liaison réservent `self`, `context`, `elements`, `sender`, `event`, `arg0` et `arg1` : variables locales, paramètres lambda, variables foreach/catch et alias de type locaux ne peuvent pas les redéclarer.

## Périmètre pris en charge

Les schémas GuiWidget/GuiProperty/GuiEvent, builders, artefacts compilés, imports ML directs et aperçu CLI sont disponibles. Les contrôles de base, collections, navigation et dialogues modaux sont fournis. Les compagnons d’éditeur sont documentés séparément. La CLI avec GUI enregistre `gui-check`, `gui-compile` et `gui-preview` ; consultez le [guide du framework](Framework.md) pour les commandes et les fabriques typées. Les fonctionnalités non prises en charge ne basculent jamais silencieusement vers HTML/RML.

Utilisez les exemples de [compteur](../../../../Examples/Markup/counter.vswml), de [composant](../../../../Examples/Markup/card.vswml) et de [style partagé](../../../../Examples/Markup/layout.vswcss). Ces exemples sont inclus dans la documentation Resources intégrée ; ne supposez pas qu’une archive SDK fonctionnelle contient un dossier d’exemples.

## Valider un candidat ou remplacer une feuille de style en C++

<a id="native-gui-validation"></a>

Utilisez un SDK GUI dont `VeroScriptGuiContext.h` déclare `ValidateCandidate` et `ReplaceStyleSheet`. Appelez `ValidateCandidate` sur le `FContext` actif depuis le thread propriétaire de l’interface au repos. Préparez le candidat dans un contexte distinct et appelez `Update` sur ce contexte pour en vérifier la disposition. L’arbre en place et ses abonnements sont en lecture seule pendant le rappel. Les lectures sur l’arbre en place utilisent les valeurs déjà validées, y compris pour les propriétés héritées. Une propriété sans valeur validée renvoie `gui.binding_uninitialized`. Une valeur de retour fausse rejette le candidat. L’hôte effectue le changement de contexte après une validation réussie.

Pour une mise à jour des styles, compilez la feuille de remplacement avec `FStyleSheet::Compile` ou `CompileTyped` selon le type de propriétés, en gardant l’identité de source d’origine. Appelez `FContext::ReplaceStyleSheet(scope, sourceIdentity, replacement, error)` avec la portée de déclaration du rattachement. Pour une portée de balisage, obtenez-la sur sa racine avec `GetDeclarationScope()`. La portée et l’identité doivent désigner une seule feuille rattachée. La méthode vérifie la cascade de remplacement avant de l’accepter. Un refus laisse la feuille précédente en place. Après la réussite, appelez `Update` avant le rendu. Les widgets existants sont réutilisés et les règles ordinaires de placement et de focus s’appliquent.

## Texte, polices, images et dessin

Text est une chaîne UTF-8, liée éventuellement par attribute, jamais interprétée comme RML. Le texte brut ML et le contenu mixte ne sont pas acceptés. Polices, styles du texte, direction et langue héritent du parent. Direction définit la base auto/ltr/rtl de chaque paragraphe ; auto suit son premier caractère fort, avec LTR par défaut. Language agit uniquement sur le façonnage. RmlUi gère les séquences bidirectionnelles en conservant les valeurs UTF-8 et sélections logiques. ML `Direction="auto" Language="ar"` et CSS `direction: auto; language: ar;` désignent les mêmes propriétés ; left/right gardent leur sens physique.

Voir [Contrats du framework GUI — Texte, polices, images et dessin](Framework.md#image-resources).

La disposition par défaut place l’image, le texte puis les widgets enfants ; cet ordre est conservé après modification des propriétés ou reconstruction de l’arbre.

Les getters Image, BackgroundImage et MaskImage renvoient des identités/URL résolues pour les valeurs directes comme liées ; un transfert à un autre module conserve ainsi leur origine.

Voir [Contrats du framework GUI — Texte, polices, images et dessin](Framework.md#compositor-properties).

[Framework](Framework.md)

| Propriété | Nom CSS | Utilisable en style |
| --- | --- | --- |
| Text, Image | text, image | Non |
| FontFamily, FontSize, FontWeight, FontStyle | font-family, font-size, font-weight, font-style | Oui |
| TextColor, TextAlign, WhiteSpace, TextOverflow | color, text-align, white-space, text-overflow | Oui |
| LineHeight, LetterSpacing, Direction, Language | line-height, letter-spacing, direction, language | Oui |
| CornerRadius, ClipContent | border-radius, clip-content | Oui |
| BorderWidth, BorderColor | border-width, border-color | Oui |
| Cursor | cursor | Oui |
| BackgroundImage, MaskImage, BoxShadow | background-image, mask-image, box-shadow | Oui |
| Transform, Filter, BackdropFilter | transform, filter, backdrop-filter | Oui |

Voir [Contrats du framework GUI — Texte, polices, images et dessin](Framework.md#native-resource-services).

Cursor est de type `VS::Gui::Cursor`. En ML, utilisez `Cursor="pointer"` ; en CSS, `cursor: pointer`. La propriété est héritée et accepte les liaisons Attribute. `Auto` choisit le comportement du contrôle et `None` masque le curseur. Voir [Framework](Framework.md) pour les services de pointeur et les notifications de frontière de fenêtre.

Les propriétés personnalisées commencent par `--`. `var(--name, fallback)` utilise la valeur héritée ou le repli, qui peut être imbriqué. Par exemple, ce style fixe un écart de 8 pixels ; retirez `--space` pour obtenir le repli de 4 pixels :

```css
:root
{
	--space: 8px;
	gap: var(--space, 4px);
}
```

## Collections déclaratives, transitions et rechargement CSS externe (0.6.1)

- **Collections virtualisées déclaratives** : `ListView`, `TableView` et `TreeView` prennent en charge les attributs ML `bind:items`, `item-template`, `row-height` et `overscan`, ainsi que la sélection multiple (`selection-mode`, `selected-keys`, `on:selected-keys-changed`).
- **Focus, étiquettes et attributs modaux** : Les widgets acceptent `label-for`, `tab-index` local, ainsi que `initial-focus`, `default-action` et `cancel-action` modaux. `Grid` accepte `column-tracks`, `row-tracks` et `breakpoints` en ML et VSWCSS.
- **Transitions VSWCSS déclaratives et rechargement à chaud CSS externe** : VSWCSS prend en charge `transition` (`FStyleTransition`) pour les propriétés de présentation animables (y compris `transform` 2D). Les feuilles `.vswcss` externes référencées par `<style src="..." />` peuvent être recompilées et échangées sur un ou plusieurs contextes via `FContext::SwitchResourceSnapshot` / `FContext::SwitchResourceSnapshotAtomic` sans recompiler les scripts.

<!-- docs-navigation -->

---

[GUI](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/fr-FR/index.md)

[en-US](../../en-US/Reference/Markup.md) · [de-DE](../../de-DE/Reference/Markup.md) · [es-ES](../../es-ES/Reference/Markup.md) · [fr-FR](Markup.md) · [it-IT](../../it-IT/Reference/Markup.md) · [ja-JP](../../ja-JP/Reference/Markup.md) · [ko-KR](../../ko-KR/Reference/Markup.md) · [pt-BR](../../pt-BR/Reference/Markup.md) · [ru-RU](../../ru-RU/Reference/Markup.md) · [zh-CN](../../zh-CN/Reference/Markup.md) · [zh-TW](../../zh-TW/Reference/Markup.md)
