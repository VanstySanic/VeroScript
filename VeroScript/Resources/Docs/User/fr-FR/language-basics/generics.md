# Génériques

Les génériques permettent à un type ou à une fonction d'utiliser des paramètres de type et de valeur dans sa déclaration et de substituer des arguments concrets sur les sites d'utilisation. VeroScript prend en charge les structures, classes, interfaces et fonctions génériques, ainsi que les bornes d'interface `where`, les clauses finales de contraintes à la compilation `requires (...)` et les déclarations réutilisables `concept`.

## Types génériques

Déclarez les paramètres de type entre crochets après le nom du type :

```VeroScript
class Duo<T, U = int>
{
public:
	T first;
	U second;

	Duo(T first_value, U second_value)
	{
		first = first_value;
		second = second_value;
	}
};

Duo<string> text_pair = Duo<string>("score", 10);
Duo<int, string> number_pair = Duo<int, string>(10, "points");
```

Les paramètres de type de fin peuvent avoir des types par défaut, et une valeur par défaut peut faire référence à un paramètre de type antérieur. Les arguments de type explicites forment un préfixe ; les arguments ultérieurs peuvent être déduits du contexte ou des arguments d'appel. Les classes génériques, les structures et le type intégré `pair` prennent également en charge la **déduction d'arguments de modèle de classe (CTAD)** à partir des arguments de constructeur ou d'agrégat (par exemple `Duo("score", 10)` déduit `Duo<string, int>`, et `pair(1, "x")` / `pair{1, "x"}` déduit `pair<int, string>`).

## Fonctions génériques

Déclarez les paramètres de type de fonction après le nom de la fonction :

```VeroScript
T identity<T>(T value)
{
	return value;
}

string text = identity<string>("VeroScript");
int number = identity(42);
```

Lorsque les arguments fournissent suffisamment d’informations, les arguments de type peuvent être omis. Fournissez-les explicitement lorsqu'un type particulier doit être sélectionné.

`template<T>` est une autre orthographe lisible pour une déclaration générique. Il suit les mêmes règles génériques qu'un nom de type ou de fonction suivi de `<T>` :

```VeroScript
template<T>
T identity_again(T value)
{
	return value;
}
```

## Contraintes de type

Utilisez `where` pour exiger un contrat d'interface à partir d'un paramètre de type :

```VeroScript
interface IReadable
{
	virtual int read() const = 0;
};

T read_once<T>(T value) where T : IReadable
{
	return value;
}
```

Un paramètre de type peut avoir plusieurs contraintes d'interface :

```VeroScript
T describe<T>(T value) where T : IReadable, IName
{
	return value;
}
```

Les contraintes sont vérifiées au moment de la compilation. Un type concret utilisé pour appeler une fonction générique ou instancier un type générique doit satisfaire chaque contrainte déclarée.

Un alias de type d'interface ou une chaîne d'alias peut servir de contrainte : après `using Readable = IReadable;`, écrivez `where T : Readable`. Les alias d'interfaces génériques concrètes telles que `IBox<int>` sont également pris en charge. L'alias est résolu dans le module de la déclaration ; le type concret doit toujours implémenter l'interface obtenue.

## Contraintes à la compilation (`requires`), `concept` et `if constexpr`

VeroScript sépare les bornes d'interface, les contraintes booléennes à la compilation, les concepts structurels réutilisables et le branchement à la compilation dans le corps :

| Construction | Rôle | Exemple |
| --- | --- | --- |
| `template<...>` ou `<...>` après le nom | Déclarer des paramètres de modèle de type et de valeur | `template<T, int N>` ou `readBlock<T, int N>` |
| `template<Concept T>` | Raccourci de contrainte de concept à un paramètre | `template<Addable T>` ou `combine<Addable T>` |
| `where` | Exiger la conformité à une interface | `where T : IReader` |
| `requires (...)` | Filtrer un candidat par une expression `bool` à la compilation | `requires (N > 0 && N <= 64)` |
| `concept` | Nommer une contrainte ou une vérification d'expression réutilisable à la compilation | `concept Readable<T> = requires(T x) { x.read(); };` |
| `if constexpr (...)` | Sélectionner une branche à la compilation dans un corps déjà choisi | `if constexpr (std::Hashable<T>) { ... }` |

### Clauses finales `requires (...)`

Les fonctions libres génériques, modèles de méthodes, classes génériques, structures et interfaces acceptent une clause finale `requires` facultative après `where` (et après tout qualificatif de méthode ou liste d'héritage) :

```VeroScript
interface IReader
{
	virtual int read(int size) = 0;
};

class Reader : public IReader
{
public:
	int read(int size) override
	{
		return size;
	}
};

template<T, int N>
int readBlock(T input)
	where T : IReader
	requires (N > 0 && N <= 64)
{
	return input.read(N);
}

int main()
{
	print(readBlock<Reader, 16>(Reader())); // 16
	return 0;
}
```

- La condition doit s'évaluer en un `bool` à la compilation (les entiers ne sont pas convertis implicitement). L'évaluation en court-circuit standard (`&&`, `||`, `!`) s'applique, de sorte que `requires (N != 0 && 64 / N > 0)` s'évalue sûrement à `false` lorsque `N == 0`.
- Lorsque la condition entière est une unique référence de concept, les parenthèses extérieures peuvent être omises (`requires Readable<T>`).
- Les contraintes sont vérifiées dans l'ordre : `where` d'abord, puis les raccourcis de concepts de la liste de paramètres de gauche à droite, puis la clause finale `requires`. Une contrainte `false` élimine le candidat sans instancier son corps, permettant de sélectionner d'autres surcharges viables.
- **Limites du périmètre v1** : les clauses `requires` en préfixe autonomes, les contraintes sur modèles d'alias, les contraintes sur déclarations non modèles et la déclaration de deux surcharges de signature par ailleurs identique distinguées uniquement par des clauses `requires` différentes ne sont pas prises en charge actuellement.

### Déclarations `concept` et vérifications `requires(T x) { ... }`

Utilisez `concept` pour nommer des contraintes réutilisables sur des paramètres de type ou de valeur. Une expression `requires(params) { ... }` vérifie si des expressions sont valides et contrôle éventuellement leur type de résultat exact avec `{ expr } -> ExpectedType;` :

```VeroScript
template<T>
concept Addable = requires(T a, T b)
{
	a + b;
};

template<T>
concept ClosedAddable = requires(T a, T b)
{
	{ a + b } -> T;
};

template<Addable T>
T sum_two(T a, T b)
{
	return a + b;
}

int main()
{
	print(sum_two(20, 22)); // 42
	if constexpr (ClosedAddable<int>)
	{
		print("closed");
	}
	return 0;
}
```

- Les formes `template<T> concept Name = ...;` et `concept Name<T> = ...;` sont toutes deux prises en charge.
- `concept` et `requires` sont des mots-clés contextuels : les fonctions, variables ou types ordinaires nommés `concept` ou `requires` restent valides en dehors des positions de contrainte.
- Les sondes de concept vérifient la validité des expressions et l'accès sans exécuter de constructeurs, de méthodes ni de callbacks hôte.
- Pour les concepts intégrés de clés de conteneurs (`std::Equatable<T>` et `std::Hashable<K>`), voir [Conteneurs](containers.md). Pour les requêtes et transformations de types à la compilation (`std::traits`), voir [Traits de type à la compilation](../standard-library/traits.md).

## Paquets de paramètres variadiques et expressions de pliage

Les déclarations de modèles prennent en charge les **paquets de paramètres** en fin de liste pour les types (`typename... Ts`, `class... Ts`, `Concept... Ts` ou `<Ts...>` après le nom), les valeurs à la compilation (`int... Ns`) et les paramètres de fonction (`Ts... args`, `Ts&... refs`) :

- **Taille et expansion de paquet** : `sizeof...(Ts)` et `sizeof...(args)` s'évaluent au nombre d'éléments connu à la compilation. Les motifs suivis de `...` se développent élément par élément (par exemple `forward(args...)`, `array<int>{args...}` ou `Point{xs, ys}...`).
- **Quatre formes d'expressions de pliage** (toujours entre parenthèses) :
  - Pliage unaire à gauche : `(... op pack)` — par exemple `(... - xs)` pour `10, 3, 2` donne `((10 - 3) - 2) == 5`.
  - Pliage unaire à droite : `(pack op ...)` — par exemple `(xs - ...)` pour `10, 3, 2` donne `(10 - (3 - 2)) == 9`.
  - Pliage binaire à gauche : `(init op ... op pack)` — par exemple `(20 - ... - xs)` donne `(((20 - 10) - 3) - 2) == 5`.
  - Pliage binaire à droite : `(pack op ... op init)` — par exemple `(xs - ... - 20)` donne `(10 - (3 - (2 - 20))) == -11`.
- **Paquets vides** : `&&` unaire se plie en `true`, `||` unaire se plie en `false`, les pliages binaires évaluent `init` une seule fois et les pliages arithmétiques unaires vides sont rejetés.
- **Distinction par rapport aux variadiques typés** : un variadique typé homogène `int... xs` rassemble les arguments dans un `array<int>` (et ne prend en charge ni `xs...` ni `sizeof...(xs)`), tandis qu'un paquet de paramètres de modèle `Ts... xs` développe indépendamment chaque argument hétérogène.

```VeroScript
template<typename... Ts>
auto left_sub(Ts... xs)
{
	return (... - xs);
}

template<typename... Ts>
auto right_sub(Ts... xs)
{
	return (xs - ...);
}

template<typename... Ts>
int count_args(Ts... xs)
{
	return sizeof...(xs);
}

int main()
{
	assert(left_sub(10, 3, 2) == 5);
	assert(right_sub(10, 3, 2) == 9);
	assert(count_args(1, "a", true) == 3);
	assert(count_args() == 0);
	return 0;
}
```

## Membres et interfaces génériques

Un type générique peut hériter d'une interface ou d'un type de base générique, et une interface peut elle-même avoir des paramètres de type :

```VeroScript
interface IBox<T>
{
	virtual T get() const = 0;
};

class Box<T> : public IBox<T>
{
public:
	T value;

	T get() const override
	{
		return value;
	}
};
```

Les membres d'une déclaration générique suivent toujours les règles normales de contrôle d'accès, de méthodes virtuelles, de surcharges et de membres statiques. Les éléments statiques génériques disposent d'un stockage indépendant pour chaque type de béton ; voir [Membres statiques](static-members.md).

## Limites des paramètres de type

Un paramètre de type ne peut être utilisé qu'avec des opérations que le compilateur peut établir à partir de sa déclaration. Ajoutez une contrainte `where` avant d'appeler une méthode d'interface ou d'accéder à un membre contraint ; ne comptez pas sur des membres implicites non déclarés.

Un accès statique qualifié comme `T::member` est vérifié après substitution du type concret, qui doit fournir le champ ou la méthode statique accessible correspondant. Accès, surcharge, constance et références restent vérifiés. Voir [Membres statiques](static-members.md) pour les types propres, alias et valeurs par défaut de champs.

Les types imbriqués, les déclarations locales, les règles d’accès et les arguments génériques par segment sont décrits dans [Portées des types](scope.md).

## Modèles de méthodes et paramètres de valeur

`T`, `typename T` et `class T` déclarent le même paramètre de type. Les méthodes d’instance, statiques et auxiliaires non virtuelles d’interface avec corps peuvent avoir leurs propres paramètres. Un paramètre interne ne peut pas masquer un paramètre englobant. Un modèle de méthode ne peut être virtual, override ou final.

Les paramètres de valeur acceptent bool, les entiers de largeur fixe et les énumérations du script ou de l’hôte enregistré. Leur type peut dépendre d’un paramètre précédent : `template<typename T, T Value>`. Exemple : `template<typename T, int Count = 4> struct Buffer { T values[Count]; };`. Les valeurs sont des constantes de compilation immuables. Seuls les calculs scalaires purs, conversions contrôlées, membres d’énumération et initialiseurs const évaluables sont utilisés ; les fonctions [constexpr](../language-reference/constexpr.md) admissibles peuvent être évaluées, mais aucune autre fonction ni aucun rappel hôte n’est exécuté. Débordement, division par zéro, valeur hors plage et mauvaise identité d’énumération sont des erreurs. Les dimensions des tableaux fixes sont vérifiées après substitution.

Après la première valeur par défaut, tous les paramètres propres suivants doivent en avoir une. Les noms sont liés dans le contexte de déclaration ; les paramètres englobants ou précédents sont accessibles. Les appels appliquent le préfixe explicite, déduisent depuis la structure des types, puis complètent les valeurs par défaut. Les valeurs d’exécution ne servent pas à déduire les paramètres de valeur.

`box.echo<string>("x")` sélectionne explicitement les modèles ; `box.echo("x")` autorise la déduction. `f<>()` ne considère que les modèles. La qualité des conversions prime ; à égalité, le candidat ordinaire gagne. Ensuite seule une spécialisation structurelle démontrable départage les candidats. La recherche de type privilégie le nombre total exact de paramètres propres avant les valeurs par défaut ; plusieurs déclarations complétables sont ambiguës.

`identity<int>`, `box.echo<string>` et les références statiques créent des callables ; une signature fn explicite aide aussi la déduction. Les noms sous forme de chaînes dynamiques n’instancient pas les modèles ouverts. Une définition externe utilise un en-tête template par propriétaire générique et pour la méthode, avec correspondance positionnelle et sans répéter les valeurs par défaut.

Voir [method_templates.vs](../../../../Scripts/examples/method_templates.vs), [value_template_parameters.vs](../../../../Scripts/examples/value_template_parameters.vs) et [template_methods_main.vs](../../../../Scripts/examples/template_methods_main.vs). Ces fonctions utilisent Core VM/Mixed/JIT ou Core AOT. Les exporteurs source indépendants signalent les modèles non pris en charge avant toute sortie. Une bibliothèque compilée conserve les déclarations ouvertes pour de nouveaux arguments sans sources originales. La réflexion seule ne génère pas de corps exécutable.

<!-- docs-navigation -->

---

[Documentation utilisateur](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/fr-FR/index.md)

Langue: [en-US](../../en-US/language-basics/generics.md) · [de-DE](../../de-DE/language-basics/generics.md) · [es-ES](../../es-ES/language-basics/generics.md) · [fr-FR](generics.md) · [it-IT](../../it-IT/language-basics/generics.md) · [ja-JP](../../ja-JP/language-basics/generics.md) · [ko-KR](../../ko-KR/language-basics/generics.md) · [pt-BR](../../pt-BR/language-basics/generics.md) · [ru-RU](../../ru-RU/language-basics/generics.md) · [zh-CN](../../zh-CN/language-basics/generics.md) · [zh-TW](../../zh-TW/language-basics/generics.md)
