# Constantes

Une constante est une variable ou un membre qui ne peut pas être modifié via son nom déclaré. VeroScript utilise `const` pour les constantes.

`const` garantit un accès en lecture seule, sans imposer une initialisation à la compilation. Utilisez [constexpr](../language-reference/constexpr.md) pour exiger une valeur scalaire connue à la compilation.

## Variables constantes

`const` peut être utilisé pour les variables locales et au niveau du module. Une constante doit être initialisée lors de sa déclaration :

```VeroScript
const int max_count = 100;

int main()
{
	const string product_name = "VeroScript";
	print(product_name);
}
```

Après initialisation, une constante ne peut pas être affectée via ce nom :

```VeroScript
const int limit = 10;
// limit = 20; // Compile error.
```

La constante a toujours le type écrit dans sa déclaration. `const` ne convertit pas la valeur et ne modifie pas sa portée.

## Membres constants

Une structure ou une classe peut déclarer un champ constant :

```VeroScript
class Settings
{
public:
	const int version = 1;
};
```

Un champ non statique (avec ou sans initialiseur par défaut de déclaration) peut être initialisé ou remplacé dans la liste d'initialisation du constructeur :

```VeroScript
struct Settings
{
	const int version = 1;

	Settings()
	{
	}

	Settings(int initial_version)
		: version(initial_version)
	{
	}
};

int main()
{
	Settings a = Settings();
	Settings b = Settings(7);
	assert(a.version == 1 && b.version == 7);
	return 0;
}
```

La liste ne peut nommer que les champs d'instance déclarés directement par le type actuel. Les entrées de base directe de la liste d'initialisation s'exécutent d'abord ; les entrées de champ de cette liste s'exécutent ensuite dans l'ordre de déclaration des champs, avant le corps du constructeur. Lorsqu'une liste d'initialisation de constructeur initialise explicitement un champ qui possède également une valeur par défaut de déclaration (avec `x(expr)`, `x{expr}`, `x()` ou `x{}`), la valeur par défaut de déclaration est ignorée (évaluée 0 fois) ; les champs omis continuent d'utiliser leurs valeurs par défaut de déclaration. Un même champ ne peut pas apparaître deux fois dans la même liste d'initialisation. Une écriture dans le corps du constructeur reste une affectation ordinaire et ne peut donc pas modifier un champ `const`.

## `const` à deux niveaux et permissions des enveloppes

Pour les types valeur (scalaires et structures), le préfixe `const T` et le suffixe `T const` sont équivalents. Pour les handles de classe (`class C`) et les enveloppes partagées (`shared<T>` / `handle<T>`), le `const` externe et le `const` interne contrôlent des permissions distinctes :

| Déclaration | Peut réaffecter l'emplacement/enveloppe ? | Peut modifier l'objet cible/la charge utile ? | Remarques |
| --- | --- | --- | --- |
| `C` | Oui | Oui | Emplacement de handle mutable et objet mutable. |
| `const C` | Oui | Non | L'emplacement de handle peut être réaffecté ; l'objet cible est en lecture seule. |
| `C const` | Non | Oui | L'emplacement de handle est fixe ; l'objet cible reste mutable. |
| `const C const` | Non | Non | L'emplacement de handle et l'objet cible sont tous deux en lecture seule. |
| `const shared<int>` | Non | Non | L'emplacement d'enveloppe est en lecture seule ; la charge utile entière ne peut pas être modifiée par ce chemin. |
| `const shared<C>` (ou `const handle<C>`) | Non | Oui | L'emplacement d'enveloppe ne peut pas être réaffecté vers une autre charge utile, tandis que l'objet `C` mutable à l'intérieur reste modifiable. |
| `shared<const C>` (ou `handle<const C>`) | Oui | Non | L'emplacement d'enveloppe peut être réaffecté, tandis que l'objet `C` référencé est en lecture seule. |
| `const shared<const C>` | Non | Non | L'emplacement d'enveloppe et l'objet `C` référencé sont tous deux en lecture seule. |

Les types enveloppes ne transfèrent pas implicitement l'accès aux champs ; accédez aux champs via `.value.field` ou `.get().field` (les méthodes sont transférées comme documenté).

## `const` fonctions membres

Une fonction membre peut utiliser `const` après sa liste de paramètres pour indiquer qu'elle ne peut pas modifier l'état mutable de l'objet actuel :

```VeroScript
class Counter
{
public:
	int value = 0;

	int get() const
	{
		return value;
	}
};
```

Les fonctions membres Const sont appropriées pour les requêtes. La possibilité d'appeler une fonction membre dépend de la constance de l'objet et du qualificatif `const` de la fonction.

### L’exception `mutable`

```VeroScript
struct Label
{
	string source;
	mutable string cached;

	string text() const
	{
		if (cached == "")
		{
			cached = source;
		}
		return cached;
	}
};
```

Cette exception ne s’applique qu’au champ marqué. Elle ne rend pas un objet const généralement modifiable et ne garantit pas la sécurité des accès concurrents. Un champ `mutable` ne peut pas être également `const`, `static` ou un champ de référence.

<!-- docs-navigation -->

---

[Documentation utilisateur](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/fr-FR/index.md)

Langue: [en-US](../../en-US/language-basics/constants.md) · [de-DE](../../de-DE/language-basics/constants.md) · [es-ES](../../es-ES/language-basics/constants.md) · [fr-FR](constants.md) · [it-IT](../../it-IT/language-basics/constants.md) · [ja-JP](../../ja-JP/language-basics/constants.md) · [ko-KR](../../ko-KR/language-basics/constants.md) · [pt-BR](../../pt-BR/language-basics/constants.md) · [ru-RU](../../ru-RU/language-basics/constants.md) · [zh-CN](../../zh-CN/language-basics/constants.md) · [zh-TW](../../zh-TW/language-basics/constants.md)
