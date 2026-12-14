# Opérateurs

Les opérateurs calculent, comparent, combinent ou modifient les valeurs d'expression. VeroScript prend en charge les opérateurs arithmétiques, de comparaison, logiques, au niveau du bit, d'affectation, d'indexation, d'accès aux membres et conditionnels.

## Catégories d'opérateurs

| Catégorie | Opérateurs |
| --- | --- |
| Arithmétique | `+`, `-`, `*`, `/`, `%` |
| Comparaison | `==`, `!=`, `<`, `>`, `<=`, `>=`, `in` |
| Logique | `!`, `&&`, `||` |
| Au niveau du bit | `&`, `|`, `^`, `<<`, `>>` |
| Affectation | `=`, `+=`, `-=`, `*=`, `/=`, `%=`, `&=`, `|=`, `^=`, `<<=`, `>>=` |
| Incrémenter/décrémenter | `++`, `--` |
| Conditionnel | `condition ? when_true : when_false` |
| Accès | `.`, `::`, `[]`, `()` |

## Priorité et associativité

Les niveaux suivants vont de la priorité la plus faible à la plus forte :

| Niveau | Opérateurs | Associativité |
| --- | --- | --- |
| Affectation | `=`, `+=`, `-=`, `*=`, `/=`, `%=`, `&=`, `|=`, `^=`, `<<=`, `>>=` | droite |
| Conditionnel | `?:` | droite |
| OU logique | `||` | gauche |
| ET logique | `&&` | gauche |
| OU binaire | `|` | gauche |
| XOR binaire | `^` | gauche |
| ET binaire | `&` | gauche |
| Comparaison | `==`, `!=`, `<`, `>`, `<=`, `>=`, `in` | gauche |
| Décalage | `<<`, `>>` | gauche |
| Addition | `+`, `-` | gauche |
| Multiplication | `*`, `/`, `%` | gauche |
| Préfixe | `!`, `~`, `+`/`-` unaires, `++`/`--` préfixes, `new`, `delete`, conversions et `&` (marqueur explicite d'argument par référence) | droite |
| Postfixe/accès | appels `()`, indexation `[]`, `.`, `::`, `++`/`--` postfixes | gauche |

`&&` et `||` évaluent d'abord leur opérande gauche et court-circuitent. `?:` évalue d'abord sa condition puis exactement une branche. Hors de ces garanties, si les effets de bord comptent, ne dépendez pas de l'ordre relatif des opérandes ou arguments : utilisez des instructions séparées. Une surcharge ne change jamais la priorité ni l'associativité. Il n'existe pas d'opérateur virgule général ; les listes d'expressions séparées par des virgules sont limitées aux clauses d'initialisation et d'itération d'un `for` classique.

Utilisez des parenthèses pour rendre explicite l'ordre de calcul :

```VeroScript
int result = (a + b) * c;
bool valid = (value >= minimum) && (value <= maximum);
```

## Opérateurs arithmétiques

`+`, `-`, `*`, `/` et `%` effectuent des opérations numériques. `+` peut également concaténer des valeurs du même type de texte :

```VeroScript
int total = 10 + 2;
int remainder = total % 3;
string message = "value: " + to_string(total);
```

`string` et `wstring` ne peuvent pas être concaténés directement entre eux.

## Comparaison et opérateurs logiques

Les opérateurs de comparaison produisent des résultats booléens. L'opérateur d'appartenance `in` vérifie si une valeur est présente dans un ensemble (`set`, `multiset`, `ordered_multiset`) ou si une clé existe dans une carte (`map`, `multimap`, `ordered_map`, `ordered_multimap`). Les tableaux ordinaires (`array<T>` et tableaux de taille fixe) sont rejetés par `in`. Les opérateurs logiques combinent des expressions booléennes :

```VeroScript
bool in_range = value >= 0 && value <= 100;
bool invalid = value < 0 || value > 100;
bool enabled = !disabled;
bool has_key = "timeout" in settings;
```

Comme les opérateurs d'égalité (`==`, `!=`) et relationnels (`<`, `>`, `<=`, `>=`) partagent le même niveau de priorité associatif à gauche, parenthésez explicitement les comparaisons mixtes : `1 < 2 == true` s'évalue comme `(1 < 2) == true` (`true`, et les éditeurs émettent un indice de regroupement), tandis que `true == 1 < 2` est analysé comme `(true == 1) < 2` et constitue une erreur de type à la compilation ; écrivez plutôt `true == (1 < 2)`.

## Opérateurs d'affectation

`=` effectue une affectation ordinaire. L'affectation composée combine une opération avec une affectation :

```VeroScript
value = 10;
value += 2;
value *= 3;
```

Les deux côtés d'une affectation doivent satisfaire aux règles de conversion du langage. L'affectation ne modifie pas le type statique de la variable de gauche. Les affectations composées (`+=`, `-=`, etc.) ainsi que `++`/`--` préfixes/postfixes convertissent et réécrivent la valeur mise à jour dans le type déclaré de l'emplacement cible (par exemple, les emplacements `int8` ou `uint16` conservent leur largeur scalaire et leur signe déclarés plutôt que d'élargir l'emplacement).

## Opérateurs d'accès

L'opérateur d'indexation `[]` accède à un élément de tableau ou de conteneur. `.` et `::` sont strictement séparés selon l'entité à gauche :

- Utilisez `.` pour les expressions de valeur et d'instance : champs d'instance, méthodes d'instance et membres statiques accessibles via une instance (`obj.static_member`).
- Utilisez `::` pour les entités de portée et de type : espaces de noms (`std::print`, `Math::add`), membres statiques sur un type (`Counter::total`), types imbriqués, valeurs d'énumération (`Color::Red`), `Super::member` et appels explicites de méthodes d'ancêtres (`obj.Base::value()`).

```VeroScript
int first = values[0];
point.x = 10;
Color color = Color::Red;
```

Utiliser `.` sur un espace de noms, un type, une énumération ou `Super` (comme `std.print`, `Color.Red`, `Counter.total` ou `Super.value()`), ou utiliser `::` sur une expression d'instance ordinaire (comme `point::x`), constitue une erreur de compilation. Un `::` initial commence la recherche dans la portée globale (par exemple `::std::print` ou `::Math::add`) et ignore l’espace de noms courant, les alias locaux et le repli de `using namespace`.

## Surcharge des opérateurs

Les types définis par l'utilisateur peuvent déclarer des méthodes d'opérateur afin que le type participe aux opérations sélectionnées. Une surcharge doit satisfaire aux règles de paramètre et de type de retour du compilateur ; ne surchargez pas un opérateur avec une signification surprenante pour le type.

Un opérateur membre utilise l’objet actuel comme opérande gauche implicite. Une fonction opérateur non membre peut déclarer explicitement ses opérandes :

```VeroScript
class Vec
{
public:
	int x;

	Vec(int value)
	{
		x = value;
	}

	Vec operator+(Vec other)
	{
		return Vec(x + other.x);
	}

	void operator+=(Vec other)
	{
		x = x + other.x;
	}

	bool operator==(Vec other)
	{
		return x == other.x;
	}

	int operator[](int index)
	{
		return x + index;
	}
};

Vec operator+(int value, Vec vector)
{
	return Vec(value + vector.x);
}

Vec sum = Vec(3) + Vec(4);
Vec shifted = 1 + Vec(2);
int item = sum[0];
```

Les surcharges d'opérateurs peuvent couvrir les opérations binaires et unaires, l'affectation composée, l'indexation et la syntaxe des appels de fonction. Un type peut également déclarer un opérateur de conversion tel que `bool operator bool()` afin qu'un objet puisse être converti explicitement en valeur booléenne :

```VeroScript
class Token
{
public:
	int value = 42;
	bool operator bool()
	{
		return value != 0;
	}
};

int main()
{
	Token token = Token();
	bool available = token;
	print(available);
	return 0;
}
```


Les opérateurs booléens intégrés `&&` et `||` restent toujours court-circuités ; les surcharges définies par l'utilisateur ne les remplacent pas. Un candidat d'opérateur défini par l'utilisateur n'est pris en compte que si au moins un opérande est un type utilisateur ou hôte pouvant être surchargé ; un opérateur qui nécessiterait de convertir deux opérandes primitifs n'est donc pas sélectionné.

Certains formulaires de comparaison peuvent obtenir un comportement en miroir à partir d'un opérateur de base déclaré, par exemple en utilisant `operator<` pour prendre en charge le sens inverse. Préférez déclarer des opérateurs qui expriment directement la sémantique du type et gardez les opérateurs surchargés cohérents avec leur signification familière.

## Références dans les surcharges

Les opérandes d'opérateurs et les appels ordinaires lient tous deux les paramètres de référence automatiquement : `a + b` et `a[i]` n'utilisent pas le marqueur d'argument d'appel `&x` (qui s'applique uniquement aux appels de fonctions, méthodes et constructeurs, jamais aux expressions d'opérateurs). `T&` exige un stockage modifiable du même type canonique, après résolution des alias ; les constantes, temporaires et conversions numériques sont refusés. `const T&` accepte un stockage en lecture seule et les temporaires issus de conversions.

Lorsque des surcharges candidates ont exactement le même type d'opérande sur une seule position de paramètre ou d'opérande, un candidat par valeur est préféré à un candidat par référence (et entre `T&` et `const T&` seuls, une lvalue modifiable préfère `T&` tandis qu'une lvalue en lecture seule préfère `const T&`). Lorsque plusieurs opérandes favorisent chacun un candidat différent (par exemple, un candidat est meilleur sur l'opérande gauche et un autre est meilleur sur l'opérande droit), aucun candidat ne domine et le compilateur rejette l'expression comme réellement ambiguë.

Un résultat `T&` peut être une cible d'affectation ou la source d'un alias local ; un résultat `const T&` est en lecture seule. La qualification const du récepteur et les droits d'accès s'appliquent. Les contrôles de durée de vie restent actifs ; `return this` référence le handle de l'objet courant.

La forme membre préfixée de ++/-- ne prend aucun paramètre explicite ; la forme postfixée prend un marqueur `int` par valeur. Les formes libres prennent l'opérande, puis le marqueur pour la forme postfixée. La surcharge détermine le résultat : un retour `void` ne constitue pas une valeur objet et un résultat non void n'est pas automatiquement réaffecté à la cible.

`operator()` accepte des arguments par défaut et les paramètres variadiques typés du langage. Les autres opérateurs les refusent. `operator=` est membre et prend un paramètre ; la forme libre est refusée. L'initialisation dans une déclaration conserve son comportement existant.

Seuls `operator()` et `operator[]` peuvent être déclarés `static`. Les opérateurs hérités utilisent les arguments génériques de leur type déclarant. Les champs statiques et les variables globales d’espace de noms peuvent se lier aux paramètres par référence ; un champ de structure temporaire ne peut pas se lier à une référence modifiable.

Les formes libres `operator[]`/`operator()`, les comparaisons miroir et les affectations composées synthétisées restent des extensions VeroScript. Les handles de classe et les valeurs struct conservent leur sémantique ; les pointeurs, références rvalue et déplacements C++ ne sont pas intégralement pris en charge.

Ces exemples ciblent les moteurs VM, mixed et JIT. Les exportateurs AOT de code source ont des limites distinctes : les nouvelles combinaisons de références, affectations surchargées, marqueurs postfixés et arguments par défaut/variadiques de l’opérateur d’appel sont explicitement refusés.

```VeroScript
class Cell
{
public:
	int value = 0;
	int& operator[](int index)
	{
		return value;
	}
	const int& operator[](int index) const { return value; }
	void operator()(int& target, const int& delta = 1) const { target += delta; }
	Cell& operator=(const int& next)
	{
		value = next;
		return this;
	}
	Cell& operator++()
	{
		value++;
		return this;
	}
	Cell operator++(int tag)
	{
		Cell old = Cell();
		old.value = value;
		value++;
		return old;
	}
};

void main()
{
	Cell cell = Cell();
	cell[0] = 3;
	cell[0] += 2;
	int number = 4;
	cell(number);             // number == 5
	cell(number, 2);          // number == 7
	print((cell++).value);    // 5
	print((++cell).value);    // 7
	(cell = 9)[0] = 10;
	const Cell view = cell;
	print(view[0]);           // 10
}
```

<!-- docs-navigation -->

---

[Documentation utilisateur](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/fr-FR/index.md)

Langue: [en-US](../../en-US/language-basics/operators.md) · [de-DE](../../de-DE/language-basics/operators.md) · [es-ES](../../es-ES/language-basics/operators.md) · [fr-FR](operators.md) · [it-IT](../../it-IT/language-basics/operators.md) · [ja-JP](../../ja-JP/language-basics/operators.md) · [ko-KR](../../ko-KR/language-basics/operators.md) · [pt-BR](../../pt-BR/language-basics/operators.md) · [ru-RU](../../ru-RU/language-basics/operators.md) · [zh-CN](../../zh-CN/language-basics/operators.md) · [zh-TW](../../zh-TW/language-basics/operators.md)
