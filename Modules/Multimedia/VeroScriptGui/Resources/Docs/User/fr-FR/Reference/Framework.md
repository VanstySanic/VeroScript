# Contrats du framework GUI

## Périmètre

Les API natives utilisent `VeroScript::Gui`, les scripts `VS::Gui`. Le framework fournit l’arbre de widgets, les identifiants par portée, le cycle de vie, les propriétés typées, les attributs, les événements, Context/Application, les thèmes, les animations de présentation et les instantanés i18n. Les contrôles de base, les collections, la navigation et les dialogues modaux sont inclus. Les compagnons d’éditeur sont documentés séparément.

Cette référence suit le code source actuel de Gui. Si vous utilisez un SDK installé, choisissez des fournisseurs compatibles avec le contrat GUI et la compilation de ce SDK.

## Compilation de scripts

Enregistrez les liaisons GUI natives et configurez le moteur avant la compilation. Le framework est importé implicitement. Les API natives `VeroScript::Gui` et script `VS::Gui` sont distinctes.

Une CLI avec GUI configure automatiquement les dépendances du framework lorsque la compilation ordinaire ou `--check` utilise ses fonctions. Les programmes GUI existants ne demandent aucun nouveau commutateur. Les tâches explicites `gui-*` et l’appel natif `ConfigureGuiScriptEngine` conservent l’import implicite du framework.

Le seul nom `Gui` pour une variable, un champ ou un paramètre ne provoque pas l’import du framework. Les références d’espace de noms, annotations GUI, macros et imports non inspectables conservent leurs règles de nécessité ou de traitement conservateur.

```cpp
@GuiWidget(Mark="frame")
export class Frame : public VS::Gui::Widget
{
public:
	Frame()
	{
		part = VS::Gui::Widget::Create();
		AddInternalChild(part);
	}
	@GuiMethod(Mark="advance")
	void Advance()
	{
		SetAmount(GetAmount() + 1);
	}
private:
	void OnAmountChanged()
	{
		part.SetGap(GetAmount());
	}

	@GuiProperty(Style, Mark="amount")
	std::attribute<double> Amount = std::attribute<double>(2);
	VS::Gui::Widget part;
};

void main()
{
	Frame frame = Frame::Create().Amount(4)[{
		VS::Gui::Widget::Create().Id("content")
	}];
}
```

GUI enregistre les noms d’annotations avec comparaison ASCII insensible à la casse ; son processeur de compilation reconnaît aussi les noms de paramètres sans distinction de casse ASCII. Les noms d’annotation Core restent sensibles à la casse par défaut. La réflexion `find_arguments(name)` compare toujours exactement le nom enregistré du paramètre, y compris pour une annotation GUI. Les valeurs Mark/Id, les balises/attributs ML et les identifiants CSS restent sensibles à la casse. Les noms originaux de déclaration et les valeurs Mark facultatives fonctionnent tous deux. En ML, `id` et `class` restent en minuscules.

Les builders conservent des configurations indépendantes et capturent un instantané des tableaux d’enfants. La conversion crée un widget neuf, applique son modèle, puis la configuration de l’appelant, puis la synchronisation initiale. Les constructeurs peuvent créer des enfants internes. L’évaluation des getters et les hooks de changement sont différés jusqu’à la fin de la configuration. Le contenu externe remplace uniquement les enfants externes.

Chaque type de widget déclarant possède sa propre portée interne de noms. `elements.Find` / `Require` résolvent dans cette portée. Les portées des composants imbriqués restent privées. Les pages ordinaires possèdent un état de script interne distinct et renvoient le type racine réel de la balise. `elements.Find("part")` rend `nullptr` si aucun widget n’est trouvé ; `elements.Require("part")` exige le succès de la recherche par une assertion.

`AddInternalChildren(values)` ajoute en un lot les enfants internes du composant, dans l’ordre fourni. Utilisez-la pour créer plusieurs widgets internes. `AddInternalChild` ajoute un enfant à la fin et `PrependInternalChild` en place un avant les autres enfants internes. `SetChildren` remplace le contenu déclaré et conserve les enfants internes. Modifiez la structure en dehors des getters de propriétés.

## ML et CSS compilés

`page.vswml` peut importer le type `Frame` ci-dessus :

```xml
<Widget Layout="Vertical">
    <import src="frame.vs" />
    <style src="page.vswcss" />
    <script><![CDATA[
    public:
        double Counter = 3;
        @GuiMethod(Mark="read-amount")
        double ReadAmount() const { return Counter; }
        @GuiMethod void Increment() { Counter++; }
    ]]></script>
    <frame id="card" class="card"
           bind:amount="read-amount"
           on:pointer-down="Increment">
        <Widget id="extra" Height="20px" />
    </frame>
</Widget>
```

`page.vswcss` :

```css
:root { padding: 12px; gap: 8px; }
.card { amount: 5; }
.card:hover { background-color: #335577; }
```

La liaison prime sur la valeur `amount` du style. Les éléments enfants restent du contenu normal. L’événement modifie l’état de la page ; une mise à jour GUI ultérieure réévalue la liaison. `bind:` et `on:` sont des préfixes intégrés sans déclaration `xmlns`. Les propriétés ordinaires n’acceptent que des littéraux fixes ; les propriétés `Attribute` acceptent aussi des getters nommés ou des liaisons `{ expression }`.

Les gestionnaires nommés utilisent `GuiMethod` ; les événements délégués personnalisés utilisent `GuiEvent`. Les gestionnaires routés natifs acceptent zéro argument, `Event`, un expéditeur compatible, ou expéditeur plus `Event`. Les événements personnalisés conservent leurs types de retour et de paramètres déclarés. Les blocs d’événements en ligne utilisent `{ statements }` ; les attributs inconnus et le CSS non pris en charge sont diagnostiqués.

## Propriétés, mises à jour et cycle de vie

Les sources sont les valeurs par défaut du type, les styles, les valeurs/liaisons locales et une présentation d’animation indépendante. `SetX` remplace une liaison locale ; `ClearX` retire la configuration locale et révèle le style ou la valeur par défaut courant. Un getter optionnel sans valeur laisse la priorité au niveau inférieur ; les exceptions font échouer la mise à jour.

Les getters sont évalués lors de cycles de synchronisation sûrs et mis en cache par cycle/révision. En dehors de ces cycles, les propriétés liées renvoient la dernière valeur validée. La récursion sur la même propriété et la mutation depuis un getter échouent. Les hooks personnalisés ne valident leur cache qu’après une exécution réussie.

L’initialisation s’exécute des enfants vers les parents et réussit une fois par instance ; le montage suit les parents puis les enfants ; le démontage suit l’ordre inverse. Les changements d’état des hooks de montage sont synchronisés avant la mise en page ; ceux des hooks de mise en page le sont au prochain `Update`. Les notifications de mise en page échouées ou non exécutées restent en attente pour une mise à jour ultérieure ; celles déjà réussies ne se répètent pas sans nouveau changement. Les rappels de mise en page peuvent lire toute la géométrie actuelle, tandis que les entrées et le rendu exigent une mise à jour réussie.

`Context.Update` reçoit des secondes écoulées strictement croissantes. `Post` est sûr entre threads ; les rappels acceptés et leur nettoyage s’exécutent sur le thread propriétaire, par lots stables. Le travail posté par un rappel s’exécute lors d’une mise à jour ultérieure. Les modifications structurelles pendant l’évaluation ou le cycle de vie doivent passer par `Post`.

La fermeture rejette les nouvelles opérations même si le nettoyage du backend exige un nouvel essai. Les dernières références libérées sur un autre thread sont différées ; appelez la collecte sur `Context`/`Application`/adaptateur depuis le thread créateur avant l’arrêt de l’hôte.

`Application` convertit les exceptions de nettoyage des fournisseurs en erreurs et conserve les ressources restantes ainsi que le bail de la pompe d’événements. Un `Close` explicite peut être réessayé ; après la libération de la dernière référence, un nettoyage échoué est réessayé via `CollectRetired` sur le thread propriétaire.

## Thèmes, animations et localisation

`Context.SetTheme` accepte du CSS typé ; `ClearTheme` le retire. Les thèmes forment la couche de style la plus basse dans chaque portée de déclaration, y compris sans feuille locale. Les styles locaux et les valeurs de setter conservent la priorité. Les candidats de style invalides ne publient pas de cycle partiel.

Les API natives `Animate`/`StopAnimation`/`GetPresentation` et script `AnimateX`/`StopXAnimation`/`GetPresentedX` prennent en charge `Width`, `Height`, `Padding`, `Gap`, `Opacity` et `Background`. Les bornes de longueur doivent partager une unité autre que `auto`. `AnimationOptions` fournit `Duration`, `Delay`, `MaxStep`, `Easing` et `HoldEnd`. Le temps démarre au prochain échantillon ; les widgets détachés se mettent en pause. La fin révèle la valeur de base courante sauf si `HoldEnd` est activé. `GetX` continue de renvoyer la propriété de base.

`Context.SetLocalization` rattache un contexte i18n du Core. `GetLocalizationSnapshot` renvoie la vue immuable capturée une fois au début de la frame GUI. Les changements de langue ou de fournisseur deviennent visibles à la frame suivante. Les descriptions de messages et les arguments typés du Core sont conservés ; Gui n’analyse pas la syntaxe ICU et ne traite pas les chaînes ordinaires comme des clés de localisation.

## Fabriques et ressources

Importez une ressource ML avant de charger sa fabrique :

```cpp
import "page.vswml";
using namespace VS::Gui;

void main()
{
	auto factory = VS::Gui::LoadFactory<VS::Gui::Widget>("page.vswml");
	VS::Gui::Widget page = factory.Create();
}
```

`LoadFactory` valide le type racine demandé avant la construction. Une page n’a pas de contexte, possède un contexte externe automatique, ou exige un contexte fourni. Ces modes ne se combinent pas. Les composants s’utilisent eux-mêmes comme contexte. Les contextes fournis sont actuellement encapsulés selon leur type statique exact ; effectuez un transtypage vers le type déclaré avant de passer un objet dérivé.

Un hôte peut déclarer les contextes métier requis et les codecs de valeurs dans `FGuiCompilationConfiguration`. Les analyseurs de littéraux et de styles sont des fonctions VS visibles ordinaires recevant `string` et renvoyant le type de valeur déclaré ; le profil immuable participe à l’identité de compilation.

Les références du système de fichiers sont relatives au module ML/CSS/VS déclarant. Les identités de ressources opaques du Core conservent fournisseur/module/groupe/chemin et utilisent `ReadResource`. Elles ne sont jamais normalisées comme chemins de fichiers. Les entrées manquantes participent au registre de dépendances du Core.

`BakeGuiApplication` produit une image applicative Core interne avec ses métadonnées GUI. Les consommateurs natifs de cette image utilisent `ReadPackage`, `RegisterGuiArtifactBindings` et `LoadPackage` de Session. La commande `gui-compile` utilise en plus Application pour l’envelopper dans un conteneur ZIP `.vsapp` standard, chargé via `FApplication`/`LoadApplication`. Compiler ou charger ce conteneur exige Application ; la vérification et l’aperçu des sources restent disponibles sans ce service.

`CompileGuiSource`/`CompileGuiFile` utilisent le compilateur complet sans exécuter les initialiseurs ni créer de fenêtres/périphériques. Pour charger directement une image native, appelez `RegisterGuiArtifactBindings` avant `LoadPackage` de Session. Le manifeste conserve la résolution relative à l’appelant après suppression des sources/informations de débogage ; scripts et styles compilés n’exigent plus leurs sources, mais les ressources externes nécessitent toujours leurs fournisseurs.

L’API native `FMarkupProgram` reste disponible avec des profils natifs et un `IMarkupScriptContext` facultatif. Utilisez le compilateur complet pour les types de composants VS exportés, les builders générés et les schémas de propriétés/événements personnalisés.

## Backends et entrées

`Application` accepte séparément des fabriques Platform, Graphics et Gui. Un hôte disposant déjà de fenêtres utilise `Context` directement. Une source d’événements n’a qu’une seule pompe. `MakeRegisteredServiceFactories` crée ces fabriques à partir des fournisseurs natifs Core correspondants ; le fournisseur GUI renvoie `IBackendService`.

Le fournisseur RmlUi conserve son bail de service géré par Core tant qu’un backend ou un nettoyage différé existe. L’hôte chargeur possède Core. Les ressources du backend ne ferment jamais le périphérique ou la cible empruntés.

`Visibility` et `HitTest` sont indépendants. `Hidden` conserve la disposition et masque son sous-arbre ; `Collapsed` produit une disposition vide. L’entrée utilise la même géométrie et le même ordre validés que le rendu. Le routage capture le chemin ancêtres/écouteurs ; les écouteurs déconnectés ou détruits sont ignorés. Les méthodes de contrôle d’événement ne sont valides que pendant la distribution ; les événements conservés gardent des instantanés d’entrée.

Les coordonnées natives utilisent les unités GUI. `SetWindowMetrics` convertit les entrées fenêtre selon densité/`DisplayScale` ; le dessin utilise `DisplayScale`. Mettez à jour les métriques après tout changement de taille en pixels ou d’échelle d’affichage. Ne supposez pas que la densité égale l’échelle d’interface.

Les validations Windows/Linux ne certifient pas macOS, Android, iOS ou les navigateurs. Ces cibles nécessitent leurs propres vérifications d’exécution, de rendu, de polices/entrées et de déploiement.

## CLI et tâches hôtes

Utilisez le Runtime correspondant dans un projet où `vs-gui` est activé. Les commandes GUI disponibles sont `gui-check INPUT`, `gui-compile INPUT --output app.vsapp` et `gui-preview INPUT [--frames N] [--inspect] [-- SCRIPT_ARGS]`. La vérification et la compilation n’exécutent pas les initialisations et ne créent pas de services UI. Une borne de frames `--frames N` n’est disponible que pour la boucle de prévisualisation ML générée ; les entrées VS contrôlent leur propre durée de vie.

`--platform-backend`, `--graphics-backend` et `--gui-backend` précèdent la commande ou le script et concernent aussi les applications VS ordinaires. Un choix explicite du script prime sur la configuration de l’appel ou de l’environnement. Une valeur vide hérite du choix ; `auto` demande à la fabrique de choisir un fournisseur disponible ; `none` désactive le service. Désactiver la plateforme, le GUI ou Graphics lorsque le rendu est actif produit une erreur. Sans choix par défaut pour ce service, un hôte natif conserve les replis habituels sdl3/sdl3/rmlui. `--backend` reste réservé à la VM et au JIT.

Placez les options de backend GUI avant les options qui chargent l’environnement de paquets ; la CLI rejette une sélection tardive une fois cet environnement préparé.

Les hôtes embarqués utilisent `CreateCommandLineService` en conservant l’Owner de l’enregistrement tant que les descripteurs empruntés existent. `SetEngineOptions`/`SetRuntimeServices` fournissent les entrées d’invocation ; `RegisterBindings`/`ConfigureEngine` préparent l’exécution ordinaire, et `UseArtifact` installe le manifeste des ressources compilées. Évitez de stocker un environnement propriétaire de cet enregistrement dans son propre état.

Le module facultatif `VeroScriptGuiToolsModule` transfère uniquement vers la CLI hôte et les services typés de tâches GUI ; il ne lie jamais un second Core. Son point d’entrée statique est `veroscript_gui_tools_query`. Une CLI dotée de commandes GUI intégrées possède déjà cet enregistrement.

Le schéma distingue les délégués directs des définitions routées natives, phases et actions par défaut. `Style` n’accorde pas automatiquement le support d’animation : les six mappages de présentation natifs portent des identités d’interpolation, tandis que les propriétés personnalisées n’ont ni interpolation ni mappage implicites.

Les choix de backend doivent aussi précéder les options chargeant l’environnement de paquets. L’hôte les transmet à la sélection des fournisseurs avant publication. Check et preview acceptent les `.vsapp` GUI compilés comme les sources. Un adaptateur rencontrant `HasHostRegistration` réutilise l’enregistrement de commandes de l’hôte.

Exemple partagé : [main.vs](../../../../Examples/Framework/main.vs), [page.vswml](../../../../Examples/Framework/page.vswml), [page.vswcss](../../../../Examples/Framework/page.vswcss).

## Texte, polices, images et dessin

FreeType 2.13.3 et HarfBuzz 10.4.0 assurent le texte. Lato Latin régulier, inchangé, est intégré sous Vero Sans. Chargez les polices et replis des autres écritures avec Context.LoadFont. La variante à six arguments précise graisse, italique, repli et index de collection.

Text est une chaîne UTF-8, liée éventuellement par attribute, jamais interprétée comme RML. Le texte brut ML et le contenu mixte ne sont pas acceptés. Polices, styles du texte, direction et langue héritent du parent. Direction définit la direction de base du paragraphe : auto/ltr/rtl. Auto suit le premier caractère fort de chaque paragraphe, avec LTR par défaut ; Language agit uniquement sur le façonnage. RmlUi résout les séquences bidirectionnelles Unicode, puis façonne et réordonne chaque ligne affichée. Les valeurs UTF-8 restent dans l’ordre logique ; left/right gardent leur sens physique.

<a id="image-resources"></a>

`Image` charge une image de contenu. `BackgroundImage` accepte `url(...)` et les dégradés linéaires, radiaux, coniques et répétés. Les images relatives sont résolues depuis leur source VS/ML/CSS, y compris pour les getters d’attribut différés. L’hôte natif configure `FResourceReader` et, si nécessaire, `FImageDecoder` ; les pixels décodés utilisent du RGBA8 sRGB à alpha non prémultiplié. Les formats dépendent du [service Image](../../../../../../VeroScriptImage/Resources/Docs/User/fr-FR/index.md) choisi ; voir [Stb](../../../../../../Backend/VeroScriptStb/Resources/Docs/User/fr-FR/index.md) pour `image/stb`. SVG et animations nécessitent un décodeur ou lecteur hôte adapté.

La disposition par défaut place l’image, le texte puis les widgets enfants ; cet ordre est conservé après modification des propriétés ou reconstruction de l’arbre.

Les getters Image, BackgroundImage et MaskImage renvoient des identités/URL résolues pour les valeurs directes comme liées ; un transfert à un autre module conserve ainsi leur origine.

<a id="compositor-properties"></a>

`CornerRadius`, `ClipContent`, `Transform`, `Filter`, `BackdropFilter`, `MaskImage` et `BoxShadow` partagent le même chemin de propriétés, liaisons et styles. Le backend choisi détermine les opérations de composition et limites de ressources ; voir [composition et ressources RmlUi](../../../../../../Backend/VeroScriptRmlUi/Resources/Docs/User/fr-FR/index.md#composition-resources) pour ce fournisseur.

OnPaint(PaintContext canvas) dessine dans le contenu après le fond et avant les enfants. VS expose FillRect, DrawLine, DrawImage, PushClip/PopClip, GetWidth/GetHeight ; le `FPaintContext` natif ajoute maillages et transformations. Les clips restent dans les coordonnées du contenu et les transformations touchent les géométries suivantes. Le canevas expire à la sortie ; aucune modification GUI ni conservation du canevas.

Utilisez FGuiAssetOptions avec BakeGuiApplication ou répétez --asset dans gui-compile pour intégrer images et polices. Les chemins de liste suivent le répertoire de travail, les références restent relatives au module. Le SDK installe les licences des dépendances.

```cpp
@GuiWidget
export class CanvasView : public VS::Gui::Widget
{
protected:
	void OnPaint(VS::Gui::PaintContext canvas) override
	{
		canvas.FillRect(8, 8, 80, 24, VS::Gui::Color(0, 0.4, 1, 1));
		canvas.DrawLine(8, 40, 88, 40, 2, VS::Gui::Color(1, 1, 1, 1));
	}
};
// String attribute getters may call std::i18n using the frame's localization snapshot.
VS::Gui::Widget title = VS::Gui::Widget::Create().Text("Hello, VeroScript!").FontSize(24);
```

```xml
<Widget>
    <style>
        .title { font-size: 24px; color: #ffffff; }
        .surface { border-radius: 12px; clip-content: true;
                   background-image: linear-gradient(90deg, #173b70, #438bd0); }
    </style>
    <Widget class="title" Text="Hello, VeroScript!" />
    <Widget class="surface" Width="240px" Height="80px" />
    <Widget Image="assets/logo.png" />
</Widget>
```

<a id="native-resource-services"></a>

VeroScriptImage et VeroScriptFont définissent les interfaces communes. VeroScriptStb fournit `image/stb` ; VeroScriptFontBackend fournit `font/font-backend` et le service distinct `text-layout/font-backend`. Un hôte GUI natif injecte images et polices par `FBackendOptions.Images` / `Fonts` / `TextLayouts`. Choisissez un hôte et des SDK compatibles avec les contrats Font et de disposition sélectionnés ; installez les paquets de services et de fournisseurs nécessaires avec leurs notices.

`ApplicationOptions.FontBackend` et `TextLayoutBackend` sélectionnent les services indépendamment. Les valeurs vides héritent des choix de l’hôte ou de la CLI (`--font-backend`, `--text-layout-backend`) ; `auto` délègue le choix du fournisseur et `none` désactive ce service facultatif. Sans choix par défaut pour ce service, l’hôte natif utilise `font-backend` comme repli habituel. L’hôte fournit `FApplicationFactories.Font`/`TextLayout` ou les instances `Fonts`/`TextLayouts`. Choisissez des fournisseurs compatibles avec la compilation de Gui installée. Les contrats de service Font et `text-layout` sont respectivement en `0.1.2` et `0.1.0` dans ce code source. Conservez les services tant que leurs contextes existent et fermez tous les contextes avant de remplacer la configuration partagée. Passez le service choisi en premier argument de `FTextLayout::Create`.

## Contrôles de base

ProgressBar, Slider et ScrollBar ramènent GetActualValue aux dernières bornes configurées avant de calculer GetNormalizedValue, même si le changement de plage n’est pas encore synchronisé. Les plages invalides restent refusées lors de la synchronisation.

`VS::Gui` fournit Text, Image, Border, Spacer, Separator, Stack, Overlay, Button, CheckBox, ToggleSwitch, ProgressBar, Slider, ScrollBar, ScrollView, TextBox et TextArea. Enfants, Builder, Attribute, événements et ML/CSS sont communs. Border utilise BorderWidth/BorderColor ; les éditeurs utilisent Value.

Clicked, CheckedChanged, ValueChanged, Scrolled et TextChanged/Submitted signalent les actions utilisateur. Les propriétés non liées acceptent la modification ; les Getter liés sont conservés et signalent une proposition. Les setters et mises à jour ordinaires n’émettent pas ces événements. IsXBound() expose la liaison. Les événements hérités gardent leur sender CheckBox/TextBox. Minimum/Maximum/Step normalisent les valeurs ; Step=0 est continu et GetActualValue retourne la valeur affichée.

Souris, tactile, Space/Enter, Tab/Shift+Tab, flèches, Home/End et PageUp/PageDown sont pris en charge. PreventDefault bloque l’action par défaut ; :checked/:read-only complètent les styles. ScrollView accepte molette/tactile/clavier. ScrollX/Y sont des demandes, GetActualScrollX/Y et GetScrollWidth/Height lisent la dernière géométrie.

Navigation et édition par grappes de graphèmes étendues Unicode 17.0.0 UAX #29 (alignées sur SheenBidi 3.0.0), sélection en points de code logiques `Select(start,end)`, presse-papiers, annuler/rétablir, lecture seule, texte indicatif et IME sont disponibles. La fin de Select est exclusive ; une plage logique peut couvrir plusieurs intervalles visuels. Flèches, pointage et caret IME utilisent les mêmes lignes affichées ; Backspace/Delete conservent l’ordre logique. L’extrémité active et l’affinité du caret sont préservées lors des restaurations, changements de focus et reconstructions. Limites : texte UTF-8 de 1 Mio, chaque historique de 128 instantanés/8 Mio. Application raccorde la plateforme ; les hôtes intégrés fournissent FTextInputServices. Un échec du presse-papiers restaure l’édition. IME physique, accessibilité et autres plateformes demandent une validation ou implémentation distincte. [ML](../../../../Examples/Controls/main.vs), [page](../../../../Examples/Controls/page.vswml), [styles](../../../../Examples/Controls/page.vswcss), [code](../../../../Examples/Controls/code.vs).

Checked, Value, bornes/pas, ReadOnly et défilement se règlent en code/ML ; les styles règlent l’apparence et l’orientation. TextBox retire les sauts de ligne/tabulations des valeurs non liées ; GetActualValue lit le texte effectif.

Les bornes restent accessibles si Step ne divise pas l’intervalle. Le glissement tactile de Slider/ScrollBar prévaut sur le défilement des ancêtres. Select utilise les indices de points de code du texte validé ; une sélection sans focus est conservée jusqu’au focus, et une sélection valide annule la préédition. Remplacer le texte ou changer le type d’éditeur efface annuler/rétablir, même pendant une reconstruction de l’arbre. La bibliothèque complète augmente le coût de compilation des sources ; utilisez gui-compile pour éviter cette compilation au démarrage.

ScrollWidth/Height excluent Padding : soustraire la taille de la zone de contenu donne la plage de défilement réelle du backend. Pour une interface scriptée intégrée, entrez une seule fois dans la session par image et appelez Context.Update ou Application.Tick/Run depuis cette fonction script. FScriptServices.Invoke sert de repli pour chaque rappel hôte et ajoute un coût d’entrée de session. Un Context purement natif n’utilise pas ce pont script.

Si le défilement demandé dépasse la plage du contenu actuel, les entrées de molette, de clavier et tactiles partent de la position ramenée dans cette plage ; les événements successifs avant la prochaine mise en page continuent de se cumuler. Retirer la souris ou le périphérique tactile qui effectue une sélection de texte termine ce glissement sans annuler l’appui actif d’un autre périphérique. Si le conteneur interne ne peut plus défiler, la molette est transmise à un ancêtre pouvant défiler ; un déplacement nul ne signale aucun changement. Lors du retrait d’un périphérique, sa capture est libérée même si le service de saisie de texte hôte renvoie une erreur ou lève une exception, et cet échec est signalé.

## Disposition, sélection, saisie et éléments flottants

Grid utilise des colonnes de même largeur, Columns (int64, 1–4096), et Gap pour les espacements. La hauteur suit le plus grand enfant de chaque ligne ; Collapsed ne réserve pas de cellule. Grid détermine la largeur des enfants ; outre les colonnes de même largeur (`Columns`), il prend en charge en 0.6.1 les pistes et portées réactives (`FGridTrack`, `FGridBreakpoint`, `column-tracks`/`row-tracks`, `breakpoints`, `ColumnSpan`/`RowSpan`). Wrap revient à la ligne horizontalement par défaut ; le flux vertical demande Layout=Vertical et une Height limitée. Splitter accepte deux enfants ordinaires au maximum, hors éléments flottants. Value est la fraction du premier panneau après retrait de DividerSize. Minimum/Maximum restent dans [0,1], Step vaut 0.01 et DividerSize 6 par défaut. Vertical active la division haut/bas. Glissement et clavier émettent ValueChanged(Splitter,double) ; ReadOnly bloque les modifications.

RadioGroup.SelectedKey choisit une RadioButton.Key non vide et unique dans le groupe le plus proche. Les groupes imbriqués sont indépendants ; une clé absente laisse le groupe sans sélection. RadioButton expose IsChecked/Select/Focus et Selected(RadioButton), le groupe SelectionChanged(RadioGroup,string). Les flèches parcourent les choix éligibles en boucle ; pointeur, Space et Enter sélectionnent. Les attributs liés conservent leur Getter et signalent le candidat. Une configuration programmée ne produit pas d'événement utilisateur.

NumberBox expose double Value/Minimum/Maximum/Step (0/0/100/1 par défaut), ReadOnly, Placeholder, Focus, Select, GetActualValue et ValueChanged/Submitted(NumberBox,double). Les brouillons incomplets restent éditables jusqu'à Enter ou un changement de focus. La validation accepte les nombres décimaux/exponentiels finis et applique bornes et Step ; un brouillon invalide restaure la dernière valeur. Up/Down utilise Step (ou 1 si nul), Escape annule. Le point décimal est indépendant de la locale ; utilisez les services du noyau pour un affichage localisé. PasswordBox hérite de TextBox et conserve sélection, IME et signatures des événements, avec affichage masqué. Les getters renvoient le texte réel.

Popup est non modal et ancré au parent logique. Son élément est placé au-dessus du contenu normal, hors flux et hors découpage des ancêtres, tout en conservant propriété et chemin des événements. OffsetX/Y et le viewport limitent la position, éventuellement au-dessus de l'ancre. Open vaut false par défaut. Escape ou un appui extérieur (DismissOnOutside=true) signale OpenChanged(Popup,bool) et consomme l'appui. Une liaison reste intacte ; le focus est explicite et la fermeture restaure le précédent focus encore éligible. La composition IME traite Escape en premier. ToolTip et ses descendants sont non interactifs. AutoOpen=true utilise le survol du parent et Delay (0.5 seconde), puis masque au départ ou à la réinitialisation de la souris ; false utilise Open. IsActuallyOpen lit l'état récent. Modal=true active le confinement ; Dialog fournit ce réglage par défaut.

Columns, DividerSize, Vertical, OffsetX/Y et Delay sont des propriétés CSS ; les autres valeurs et politiques de liaison viennent du code/ML. Les contrôles réutilisent les générateurs et événements existants. Les moteurs qui implémentent ces contrôles déclarent `bExtendedControls=true`. [Entrée](../../../../Examples/AdditionalControls/main.vs), [ML](../../../../Examples/AdditionalControls/page.vswml), [CSS](../../../../Examples/AdditionalControls/page.vswcss).

Le contenu Image/Text occupe aussi des cellules de même largeur avant les widgets enfants. La hauteur initiale de Splitter est de 120 unités GUI.

Si le conteneur est plus petit que DividerSize, le séparateur est limité à l’espace disponible. Les rappels de RadioGroup voient la sélection entière mise à jour ; s’ils choisissent une autre option, aucun événement Selected périmé de la demande initiale n’est émis. NumberBox valide aussi le brouillon lors de la perte du focus de la fenêtre ou de la réinitialisation des entrées. Si la validation et la libération des entrées par l’hôte échouent toutes les deux, l’erreur de validation initiale est conservée ; un Update ultérieur réessaie la libération après le rétablissement de l’hôte. Un nombre accepte au plus un signe initial.

Lors du remplacement de FTextInputServices, un échec de l’arrêt conserve l’ancien service et le focus logique pour permettre une nouvelle tentative. Le changement de focus revérifie le contexte et la cible après les rappels de validation numérique, qui peuvent fermer le contexte ou retirer la cible.

## Visibilité du focus et erreurs de rappel

Après la mise en page, Tab/Shift+Tab et Focus() utilisent la dernière géométrie pour rendre la cible visible dans les ScrollView ancêtres avec le déplacement minimal, de l’intérieur vers l’extérieur. Les contrôles surdimensionnés ne basculent pas entre les bords. Un contenu flottant ne fait pas défiler ses ancêtres logiques. Scrolled est émis seulement si un décalage doit changer ; les propriétés liées conservent leur Getter et l’application accepte les décalages candidats via cet événement. La géométrie change au prochain Update. Le focus donné par un pointeur ne déplace pas le conteneur, afin de garder le contrôle sous le pointeur.

Activate/Focus directs et la distribution des entrées partagent la gestion des exceptions de rappel. Toutes deviennent des erreurs gui.callback_exception sans sortir de l’interface à retour d’erreur. Les valeurs déjà validées et effets applicatifs ne sont pas annulés ; traiter l’erreur avant de réessayer.

Le framework conserve les dernières coordonnées de fenêtre de chaque souris et refait le test de pointage après la mise en page. Les styles de survol et ToolTip automatiques suivent dans Update sans événements de pointeur synthétiques. Annulation, retrait du périphérique, réinitialisation, perte de focus et fermeture effacent les positions concernées pour éviter un survol périmé sous une souris immobile.

## Curseurs et capture de souris

Cursor est une propriété héritée VS::Gui::Cursor, utilisable dans les styles. Le générateur et SetCursor acceptent une valeur ou std::attribute<VS::Gui::Cursor> ; ML : Cursor="pointer", CSS : cursor: pointer. ClearCursor restaure la source héritée ou le style ; Auto rétablit le comportement du contrôle.

Auto choisit la main pour les boutons, cases, commutateurs, choix radio, curseurs de valeur et barres de défilement ; le curseur texte pour les saisies ; une flèche de redimensionnement uniquement sur le séparateur de Splitter. Les zones ordinaires et contrôles désactivés utilisent la flèche, sauf style explicite, par exemple :disabled { cursor: not-allowed; }. Les enfants suivent le contrôle interactif ; un portail ne reprend pas le curseur automatique de son bouton d’ancrage.

Valeurs : Auto, Default, Text, Wait, Crosshair, Progress, ResizeNWSE, ResizeNESW, ResizeEW, ResizeNS, Move, NotAllowed, Pointer, None. Marques CSS : auto, default, text, wait, crosshair, progress, nwse-resize, nesw-resize, ew-resize, ns-resize, move, not-allowed, pointer, none. None masque le curseur ; le graphique Showcase utilise crosshair.

Application raccorde les capacités Platform. Les hôtes intégrés fournissent éventuellement `FContext::SetPointerServices(FPointerServices, Error)` ; les rappels restent sur le thread propriétaire et ne modifient pas le GUI. Sans service, le routage interne reste disponible. Les mises à jour identiques sont évitées ; le curseur n’est activé qu’après une entrée souris. Le tactile ne demande pas de capture souris.

Le glissement conserve curseur et capture hors fenêtre. Relâchement, annulation, retrait du périphérique, perte de focus, réinitialisation et fermeture nettoient les états. La mise en page actualise aussi une souris immobile. MouseEntered/MouseLeft sont des notifications de fenêtre, exposées à la racine comme mouse-entered/mouse-left ; la sortie efface survol et ToolTip sans annuler un glissement ni le focus clavier. Les hôtes externes les transmettent.

Erreurs et exceptions sont retournées. Un échec d’acquisition annule la capture logique ; Update peut réessayer un curseur. Remplacement du service et Close conservent le nettoyage inachevé ; le détachement restaure une flèche visible et libère la capture détenue.

La capture est synchronisée avant l’évaluation du curseur : une erreur de curseur ne bloque donc pas sa libération native. Un hôte qui fournit seulement SetMouseCapture n’évalue pas Cursor pour ce service. Les opérations publiques maintiennent le contexte en vie jusqu’au retour des rappels, même si l’hôte y libère sa dernière référence.

Si la fenêtre native est déjà fermée, Application considère la désactivation de la saisie, la libération de capture et la restauration du curseur visible par défaut comme terminées. Activer la saisie ou appliquer un autre curseur reste une erreur.

Application.Run utilise WaitMilliseconds comme intervalle maximal entre les frames au repos (16 ms par défaut), en déduisant le temps de mise à jour et de rendu précédent avant l’attente. Les événements peuvent réveiller la boucle plus tôt. Tick n’ajoute aucune attente ; l’hôte le planifie. Les propriétés natives non configurées évitent le sondage côté script. Les attributs configurés conservent leurs règles de synchronisation ; une valeur directe ou Clear supprime la liaison correspondante.

`Run(beforeUpdate)` et `Tick(beforeUpdate)` exécutent le rappel avant la synchronisation GUI, normalement après les entrées. Si la racine n’a pas encore de disposition, la mise à jour initiale avant les entrées l’exécute également : le premier pas peut donc l’appeler deux fois. La surcharge Run conserve le budget d’attente pour les animations et le modèle ; Tick reste une étape sans attente. Les exceptions sont propagées et le nettoyage actualise toujours la référence de la vue racine.

Les getters liés, y compris ceux dont le résultat optional est vide, sont évalués à chaque cycle de synchronisation requis. Les setters directs et Clear remplacent ou retirent la liaison locale. Les notifications de changement ne sont validées qu’après la réussite du hook ; un échec peut être retenté lors d’une mise à jour ultérieure. Les valeurs personnalisées conservent les règles normales de copie du langage.

GUI reprend la configuration de l’hôte. Utilisez `--backend=vm` ou `--jit-backend="/path/to/Jit" --backend=jit`, avant `gui-preview`. Les hôtes C++ définissent FEngineConfig.ExecutionBackend et JitBackendFactory (LoadJitBackend). Le mode mixed sans fabrique JIT, le débogage, l’initialisation persistante et le nettoyage borné utilisent la VM. Les fonctions ordinaires d’une session persistante peuvent utiliser le backend JIT sélectionné. Vérifiez le résultat de `VeroScriptSession::ApplyConfig` et transmettez la raison du refus avant de charger les sources.

Les paquets de distribution sont `vs-gui` et `vs-rmlui`. Choisissez un ensemble de paquets compatibles pour votre cible en consultant leurs manifestes de distribution. Gui dépend de Platform/Graphics/Image/Font ; RmlUi dépend de Gui. Les backends restent sélectionnables. Utiliser `find_package(VeroScriptGui)` ; ajouter `COMPONENTS Bindings` et les SDK Core/C++ Runtime correspondants pour les scripts. L’entrée compatible `VeroScriptGuiFramework` est conservée.

## Contrats des scripts et de l’hôte

Les types fermés des propriétés et événements conservent les paramètres de modèle de type et de valeur du cœur, notamment bool, les entiers de taille fixe et les énumérations. Le code généré conserve exactement le type et la plage des entiers, décode les types imbriqués des conteneurs intégrés, références et signatures de fonctions, et préserve l’ordre des dimensions des tableaux natifs. GuiWidget exige une classe fermée, non statique, déclarée dans un espace de noms ; les classes locales et imbriquées sont refusées. GuiMethod et les hooks de changement de propriété doivent être des méthodes d’instance sans paramètres de modèle, y compris de valeur.

CompileGuiSource/File conservent FCompileOptions.ConstantEvaluationLimits et utilisent l’évaluation constexpr du cœur. Les attributs dynamiques restent évalués lors des cycles normaux de synchronisation GUI.

Context.Post conserve les rappels et leurs captures jusqu’à leur exécution ou leur abandon. Les objets capturés peuvent rester en vie jusqu’au nettoyage différé. Context.SetFocus transmet les notifications des contrôles de façon synchrone.

TextArea conserve CR, LF, CRLF, NEL (U+0085), LS (U+2028) et PS (U+2029) dans la valeur logique. Chaque séquence produit un seul saut de ligne ; Backspace/Delete suppriment CRLF ensemble. Les sélections et le presse-papiers comptent et préservent la séquence originale. Les contrôles sur une seule ligne filtrent ces séparateurs. Les tabulations gardent leur filtrage existant ; les espaces du texte indicatif sont normalisés uniquement pour l’affichage.

L’affinité leading/trailing distingue les positions visuelles aux frontières de direction. Le déplacement horizontal s’effectue par grappes de graphèmes étendues Unicode 17.0.0 UAX #29, franchit les lignes repliées selon la direction de base du paragraphe et rejoint le bord visuel correspondant, même pour une ligne composée uniquement d’un segment de direction opposée. Cette politique ne garantit pas le même comportement que tous les éditeurs système. Les carets précis dans les ligatures restent distincts.

Les callbacks de saisie de texte de l’hôte peuvent consulter l’état GUI. Les mutations du contexte ou des widgets montés, le remplacement des services et Close sont refusés jusqu’au retour du callback.

Après une modification de l’ABI publique du cœur ou du format interne du bytecode, reconstruisez GuiScript et les fournisseurs natifs avec les SDK Core et C++ Runtime correspondants. Un numéro de version produit identique ne suffit pas à garantir la compatibilité binaire ; régénérez le bytecode avec le format correspondant.

## Liaisons notifiées et mises à jour groupées

`Observable<T>.Get()/Set()` conserve une donnée observable. `Set` compare avec `==` et ne notifie pas une valeur identique ; appelez `Notify()` après une modification interne d’un objet mutable. `ChangeSignal.Notify()` représente aussi les entrées d’un autre service. Utilisez `AsBinding()` pour une source, ou `Binding<T>(getter, inputs)` avec un tableau explicite de signaux. Les champs ordinaires du script ne sont pas suivis automatiquement. Les appels AsBinding réutilisent un Binding vivant via un cache faible, sans cycle de possession.

Les getters doivent être en lecture seule et déclarer toutes leurs entrées variables. Le résultat, y compris une valeur optional vide, est mémorisé selon les révisions ; les widgets partageant le même Binding partagent le calcul. `Binding<T>::FromAttribute(attribute, inputs)` adopte explicitement ce contrat. Les dépendances inconnues, le temps et l’expiration des propriétaires weak demandent des signaux adaptés. Les liaisons `std::attribute<T>` directes gardent leur interrogation périodique et leur repli.

Les notifications répétées sont regroupées dans une file native ; chaque widget concerné est réveillé une seule fois par publication. `BindingUpdates.Batch(work)` accepte les appels imbriqués et diffère le travail GUI à la prochaine mise à jour sûre. Les données changent immédiatement et ne sont pas annulées en cas d’exception. Context.Update, Application.Tick et Application.Run sont interdits dans un lot. La construction conserve l’ordre habituel d’initialisation et de cycle de vie parent/enfant.

La file est publiée après la capture de tous les instantanés de services. La synchronisation existante lit les attributs concernés ; un résultat identique ne provoque ni hook de changement ni invalidation de propriété native superflue. Les données de trame doivent signaler après leur capture ; les entrées non observables restent des attributs dynamiques ordinaires. Les mises à jour programmatiques ne déclenchent pas d’événements d’entrée. SetX/ClearX déconnectent l’ancien abonnement et IsXBound conserve sa sémantique. Dispose et la libération finale déconnectent les abonnements ; le démontage conserve la configuration. Un getter échoué garde la dernière valeur validée et utilise la reprise du cycle de vie existant. FromAttribute capture la configuration transmise ; remplacer ensuite celle de l’attribut original ne remplace pas ce Binding. FromAttribute conserve le parcours du repli pour les changements indépendants des attributs par défaut et styles natifs ; le résultat du getter transmis reste mémorisé selon les révisions de notification.

VS, les Builder générés et les blocs VS de .vswml utilisent les mêmes setters. `bind:` conserve sa sémantique périodique et .vswcss reste une couche de style. Notifications et traitement s’exécutent sur le thread propriétaire de la GUI.

```cpp
auto amount = VS::Gui::Observable<double>(0.25);
VS::Gui::ProgressBar bar = VS::Gui::ProgressBar::Create().Value(amount.AsBinding());

// Setters need a mutable value capture; read-only getters do not.
VS::Gui::BindingUpdates::Batch([amount]() mutable -> void
{
	amount.Set(0.4);
	amount.Set(0.6);
});
// The next Context.Update/Application.Tick commits 0.6 once.

array<VS::Gui::ChangeSignal> inputs = {amount};
VS::Gui::Binding<string> caption = VS::Gui::Binding<string>([amount]() -> string
{
	return to_string(amount.Get());
}, inputs);
VS::Gui::Text label = VS::Gui::Text::Create().Text(caption);
```

## Collections, navigation et dialogues

ListView/ListItem et TreeView/TreeItem offrent une sélection unique par SelectedKey (chaîne), FindItem, GetActualSelectedKey, Select, Activate et les événements SelectionChanged/ItemActivated. Key utilise à défaut Id puis l'indice ; préférez des clés explicites stables. Select demande une sélection existante ; Activate exige aussi un élément interactif. Flèches et Home/End naviguent, Entrée/Espace active. L'arbre ajoute Expanded, IsActuallyExpanded et ExpandedChanged ; les enfants restent montés et conservent leur Visibility.

TableView utilise TableColumn/Row : Key, ColumnWidth positif en pixels, Sortable et une cellule widget par colonne. SetColumns, SetRows, GetCellText/SetCellText et SortBy réutilisent ces widgets. Le tri UTF-8 ordinal est stable, conserve les objets et la sélection, sans déduire de tri numérique/localisé. AutoSort=true traite les clics d'en-tête ; événements ColumnClicked, Sorted et sélection. Les sources de données proposent une virtualisation à hauteur fixe, sans édition de tableur ; préférez SetChildren/SetRows en lot pour les enfants écrits à la main.

ComboBox reçoit des ListItem : SelectedKey, Open, Placeholder, DropDownHeight, Select, SetItems, GetList, RequestOpen et événements associés. Il gère son Text depuis l'élément sélectionné. TabView reçoit des TabItem avec Key/Title ; sans liaison, la première page disponible est sélectionnée. Select/SelectionChanged changent la page sans démontage et sans remplacer Visibility ; flèches gauche/droite et Home/End naviguent entre en-têtes.

Menu/MenuItem fournissent des sous-menus, Command, Checkable/Checked, Invoked, Invoke/OpenMenu/CloseMenu. Les portails se placent dessous/à droite ; un appui extérieur ferme toute la chaîne active et est consommé. Les menus natifs du système et accélérateurs restent du ressort de l'hôte.

Popup reste non modal par défaut : Placement=below/right/center, MatchAnchorWidth et DismissOnEscape. GetDismissReason renvoie escape/outside ou une chaîne vide. Dialog utilise Modal=true, placement centré et DismissOnOutside=false : Show, Close(result), Closed(Dialog,string), confinement du focus et restauration du focus valide. Il réutilise la boucle existante. Les liaisons Open conservent leur source après les demandes candidates.

Builders : OnXxx ; instances : AddXxx. SetChildren des composites vise leur contenu ; GetChildren/parents gardent l'arbre réel, GetContentChildren lit les enfants de contenu. Différez les modifications structurelles hors des getters/mises à jour avec Context.Post. Grid utilise par défaut des colonnes égales via `Columns` et prend en charge les pistes et portées réactives 0.6.1 (`FGridTrack`, `FGridBreakpoint`, `column-tracks`/`row-tracks`, `ColumnSpan`/`RowSpan`) ; TableColumn donne des largeurs de colonnes indépendantes. [Exemple](../../../../Examples/CompositeControls/main.vs), [ML](../../../../Examples/CompositeControls/page.vswml), [CSS](../../../../Examples/CompositeControls/page.vswcss).

`MenuItem.IsActuallyChecked()` lit la valeur candidate ; les demandes consécutives la basculent avant que la synchronisation restaure le modèle Checked lié. Closed conserve le résultat précédant les rappels OpenChanged, même s’ils rouvrent le dialogue.

Les listes et tables de données proposent une virtualisation automatique à hauteur fixe : `ListView.SetVirtualItems(labels,rowHeight=28,overscan=2)` et `TableView.SetVirtualRows(rows,rowHeight=28,overscan=2)` ne créent et ne recyclent que les lignes proches de la zone visible. `SetVirtualItemText(index,text)` et `SetCellText(key,column,text)` modifient aussi les données hors écran. Pour des lignes personnalisées, `SetVirtualSource(keys,rowHeight,factory,overscan=2)` appelle factory avec `(string key, CollectionItem recycled)`. Elle renvoie cette ligne ou un nouveau widget non attaché ; une table exige TableRow. Réinitialiser l’état lié à l’ancienne clé. `RefreshVirtualItems()` réassocie les lignes visibles ; `SetVirtualOrder(keys)` fournit un ordre contenant toutes les clés. Les tables de données intégrées conservent le tri textuel stable ; une source personnalisée traite ColumnClicked et fournit son ordre.

`GetItemCount()` compte les lignes logiques ; `GetItems()`, `GetRealizedItemCount()` et `FindItem()` décrivent uniquement les lignes réalisées. La sélection conserve sa clé, et `ScrollToItem(key)` révèle une ligne hors écran. Une ligne ayant le focus, une pression ou une capture de pointeur reste réalisée. La réalisation utilise la phase différée sûre de Context.Update ; un changement découvert pendant la mise en page est traité à la mise à jour suivante. Les lignes ont une hauteur border-box fixe et découpent leur contenu ; le padding doit tenir dans cette hauteur. Clés non vides et uniques, overscan de 0 à 256, hauteur totale limitée à 16 777 216 pixels logiques. Ne pas remplacer ni réordonner la source dans factory ou un getter. Les erreurs de factory sont propagées et peuvent être retentées à une mise à jour ultérieure ; la vue possède les lignes renvoyées. Les enfants écrits à la main, SetItems et SetRows gardent leur cycle de vie. Les lignes virtuelles à hauteur variable et la virtualisation `TreeView` (`SetVirtualTree`) sont également prises en charge.

Un appel ScrollToItem précédant la première mise en page est corrigé lorsque la zone visible réelle est connue ; un défilement explicite ultérieur reste prioritaire.

## Backend par défaut de Context

Avec le pont standard des fabriques d’application, `VS::Gui::Context("", width, height)` donne priorité au backend explicite du constructeur, sinon au choix de l’invocation, puis au défaut de la fabrique application/environnement. Sans choix à ces niveaux, GUI utilise `rmlui`. Une chaîne vide renvoyée par le rappel hôte de sélection laisse ce niveau non spécifié ; elle ne désactive pas le service. `auto` ou `none` explicite n’est pas remplacé par `rmlui`. Une valeur de configuration d’environnement explicitement vide est normalisée en `none`, selon les règles communes. Une fabrique Context personnalisée de l’hôte gère elle-même les noms de backend.

<a id="context-callback-reentrancy"></a>

## Restrictions des callbacks du Context

Effectuez les changements de configuration du Context hors des callbacks invoqués pendant le remplacement des thèmes, services d’image, de pointeur ou de saisie. La configuration récursive du même Context est refusée. Utilisez `Post` pour planifier le travail ultérieur sur le thread propriétaire.

## Interactions bureau, contrôles, multi-fenêtre et extensibilité (0.6.1)

- **Points d’entrée publics, instantanés de ressources et services plateforme (`GUI-01..06`, `PLAT-01..12`)** :
  - **C++ et hôte** : `FContext::SwitchResourceSnapshot` et `FContext::SwitchResourceSnapshotAtomic` pré-valident les ressources requises et remplacements de feuilles de style avant validation atomique (avec annulation complète en cas d’échec), permettant le rechargement à chaud `.vswcss` externe sans recompilation de script (`GUI-27`). `FContext::SetFileDialogServices` route les boîtes de dialogue asynchrones Ouvrir/Enregistrer/Dossier par génération de fournisseur, identifiant de fenêtre, type et `RequestId`. `MakeRegisteredServiceFactories` transmet `ServiceConfiguration`/`ServiceResources` et respecte la priorité de `ReadResource`. `FContext::RegisterCommand` garantit le cycle de vie des callbacks et empêche une portée faible expirée de basculer en portée fenêtre globale.
  - **Script (`VS::Gui`)** : `Context::ShowFileDialog(FileDialogOptions, callback)` fournit `FileDialogResult` (`RequestId`, `Kind`, `Status`, `Paths`, `FilterIndex`, `Error`) ; les widgets reçoivent `DropFiles` multi-fichiers. `Context` expose aussi `RegisterCommand`, `UnregisterCommand`, `ExecuteCommand`, `OpenContextMenu`, `GetContextMenuTarget` et les opérations bureau (`HasClipboardFormat`, `SetClipboardFiles`/`GetClipboardFiles`, `GetWindowState`, `MaximizeWindow`, `RestoreWindow`, `SetWindowFullscreen`, `GetDisplayScale`, `GetSystemTheme`, `IsReducedMotionEnabled`/`IsHighContrastEnabled`, `OpenLocalFile`, `RevealLocalFile`, `GetSupportedPrintFormats`, `PrintFile`, `ShowNotification`, `DismissNotification`, `StartFileDragOut`, `CaptureInspectorSnapshotJson`).
- **Sélection multiple vérifiée, focus, animations et formulaires (`GUI-07..12`)** :
  - `ListView`, `TableView` et `TreeView` exposent tous la sélection multiple virtualisée vérifiée (`SelectionMode`, `SelectedKeys`, `GetActualSelectedKeys()`, `SelectedKeysChanged`) via `FMultiSelectionModel` tout en conservant la compatibilité `SelectedKey`.
  - Prise en charge de `label-for` (`LabelFor`), `tab-index` local (`TabIndex`), `initial-focus`/`default-action`/`cancel-action` modaux, `ResolveDescription`, `ToolTip` au focus (`OpenOnFocus`), `CheckBox` tri-état (`ThreeState`, `Indeterminate`, `IndeterminateChanged`), `ProgressBar` indéterminé, `ComboBox` filtrable (`Searchable`), `FormField`, et `OnComplete` d’animation (`Completed` / `Cancelled` / `Replaced`).
- **Tableaux, virtualisation, grille réactive, gestes et espace de travail (`GUI-13..21`)** :
  - `TableView` ajoute redimensionnement/réordonnancement de colonnes, édition en ligne (`Editable`, `TableCellEditEvent`), tri typé, filtrage (`SetFilterText`, `SetRowFilter`, `ClearFilter`, `GetFilteredRowCount`), regroupement (`GroupBy`, `TableGroupHeader`) et colonnes épinglées (`Pinned`, `PinColumn`, `IsColumnPinned`, `GetPinnedColumns`).
  - Lignes virtuelles à hauteur variable, virtualisation `TreeView` (`SetVirtualTree`, `VirtualTreeNode`, `VirtualTreeData`), ML déclaratif (`bind:items`, `item-template`, `row-height`, `overscan`), `Grid` réactif (`FGridTrack`, `FGridBreakpoint`, `ColumnSpan`/`RowSpan`), animations 2D `FTransform2D` avec test d’impact inverse, `ImagePreview` (`PinchGesture`), `transition` VSWCSS (`FStyleTransition`), `DatePicker`, `TimePicker`, `ColorPicker`, `RichText` (`TextSpan`), `ToolBar`, `StatusBar`, `DockPanel` et `DockWorkspace` (`SerializeLayout`/`RestoreLayout`).
- **Multi-fenêtre, glisser-déposer, accessibilité, outillage, images et extensions (`GUI-22..29`, `PLAT-03/05`, `IMG-01/02`)** :
  - `Gui::FApplication` multi-fenêtre (`CreateWindow`, `CloseWindow`, `GetContext(windowId)`, `GetWindowCount`, `CreateTrayIcon`), `FInWindowDragDropSession`, `FCrossWindowPanelMigrator`, `CaptureAccessibilitySnapshot`/`PerformAccessibilityAction` et pont UIA Win64 (`FWin32UiaBridge`, renvoie `gui.uia_unavailable` hors Windows), `gui-preview --inspect` (`FInspectorSnapshot`), `FGuiRecorder`/`FGuiReplayer`, pont d’extension `vs-gui-*` (`VeroScriptGuiExtensionBridge.h`), peinture de texture externe partagée (`FExternalTextureSurface`, `FPaintContext::DrawTexture`), `FContext::SetWakeupCallback`, décodage SVG statique hôte (`IMG-01`), horloge GIF animé (`FAnimatedImagePlayer`, `IMG-02`) et édition Unicode 17.0.0 UAX #29 en O(1) (`FONT-01`).

<!-- docs-navigation -->

---

[GUI](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/fr-FR/index.md)

[en-US](../../en-US/Reference/Framework.md) · [de-DE](../../de-DE/Reference/Framework.md) · [es-ES](../../es-ES/Reference/Framework.md) · [fr-FR](Framework.md) · [it-IT](../../it-IT/Reference/Framework.md) · [ja-JP](../../ja-JP/Reference/Framework.md) · [ko-KR](../../ko-KR/Reference/Framework.md) · [pt-BR](../../pt-BR/Reference/Framework.md) · [ru-RU](../../ru-RU/Reference/Framework.md) · [zh-CN](../../zh-CN/Reference/Framework.md) · [zh-TW](../../zh-TW/Reference/Framework.md)
