# Références et sémantique des références

Une référence donne un alias à un emplacement de stockage ou à un emplacement de handle existant. Il ne crée pas d'objet indépendant et ne possède pas l'objet dont il donne l'alias. Les références VeroScript sont utilisées pour les paramètres, les alias locaux, les itérations de plage, l'accès aux éléments, les retours de référence et les captures de référence lambda. Ce ne sont pas des pointeurs de script à usage général et ne prennent pas en charge l'arithmétique des pointeurs.

## Paramètres de référence

Déclarez les paramètres de référence avec un `&` final. Les appelants passent normalement les arguments directement sans préfixe ; le compilateur lie la référence automatiquement lorsque le paramètre sélectionné est une référence :

```VeroScript
void increment(int& value)
{
	value += 1;
}

int main()
{
	int value = 1;
	increment(value);
	print(value);
	return 0;
}
```

### Désambiguïsation explicite `&x`

Vous pouvez écrire `&expression` sur un site d'appel pour indiquer explicitement que l'argument doit se lier à un paramètre par référence :

- `&x` rejette les paramètres par valeur et les temporaires sans stockage sous-jacent (et ne s'applique qu'aux arguments d'appel, pas aux expressions d'opérateurs).
- Lorsqu'une surcharge par valeur `f(T)` et une surcharge par référence `f(T&)` existent toutes deux pour exactement le même type, `f(x)` préfère `f(T)` par valeur (sans modifier `x`), tandis que `f(&x)` sélectionne la surcharge par référence `f(T&)` sans ambiguïté.
- `f(x)` et `f(&x)` se lient au même emplacement sous-jacent et sélectionnent la même instanciation de modèle lorsqu'ils se résolvent vers la même déclaration.

Comme les appels ordinaires tels que `increment(value)` lient `int&` automatiquement, les appelants doivent garder à l'esprit qu'une fonction prenant `T&` peut modifier la variable de l'appelant. Lorsqu'un ensemble de surcharges contient à la fois `f(int&)` et `f(double)`, passer une variable `int` via `f(a)` préfère la correspondance exacte `f(int&)` à une conversion numérique vers `double` ; écrivez `f(cast<double>(a))` pour forcer la surcharge par valeur sans modifier `a`.

## Références en lecture seule et `const` à deux niveaux

Pour les types valeur tels que les scalaires et les structures, `const T&` (et `T const&`) est une référence en lecture seule. Elle peut se lier à une variable `const`, à une variable mutable ou à une valeur temporaire/convertie (en créant un emplacement temporaire à portée d'appel) :

```VeroScript
int read_value(const int& value)
{
	return value;
}

int main()
{
	const int value = 42;
	print(read_value(value));
	print(read_value(10 + 5));
	return 0;
}
```

Pour les handles de classe (`class C`), `const` s'applique indépendamment à l'objet cible et à l'emplacement du handle :

| Type de paramètre | Peut muter les champs de l'objet ? | Peut réaffecter l'emplacement de handle de l'appelant ? |
| --- | --- | --- |
| `C&` | Oui | Oui |
| `C const&` | Oui | Non |
| `const C&` | Non | Oui |
| `const C const&` | Non | Non |

Lorsqu'un handle mutable `C` est passé à `const C const&`, le compilateur convertit le handle une fois vers un emplacement temporaire en lecture seule à portée d'appel plutôt que d'emprunter directement l'emplacement de handle mutable de l'appelant (de manière cohérente avec l'initialisation locale `const C const&`). Les mutations de l'objet d'origine via un autre handle mutable restent visibles, tandis que la réaffectation de la variable `C` d'origine de l'appelant ne redirige pas le paramètre pendant l'appel. Passer une variable `const C` emprunte directement l'emplacement d'origine.

Une référence mutable ne peut pas se lier à un objet const ou à un retour de référence const. Préférez `const T&` (ou `const C const&`) lorsqu’une fonction n’a besoin que d’inspecter un objet.

### Migration depuis la syntaxe `ref` 0.6.1

Le mot-clé `ref` et le marqueur d'appel `ref x` ont été supprimés en 0.7.1. Mettez à jour les déclarations et les appels comme suit :

| Syntaxe 0.6.1 | Remplacement 0.7.1 | Remarques |
| --- | --- | --- |
| `ref T` (type valeur ou classe) | `T&` | Référence d'emplacement mutable. |
| `const ref T` (scalaire / structure) | `const T&` | Référence de valeur en lecture seule. |
| `const ref C` (handle de classe) | `C const&` | **Attention :** en 0.6.1, `const ref C` fixait l'emplacement du handle tout en gardant l'objet `C` mutable. N'utilisez `const C const&` que si vous souhaitez rendre à la fois l'objet et l'emplacement en lecture seule. |
| `f(ref x)` | `f(x)` ou `f(&x)` | La liaison automatique `f(x)` est le comportement par défaut ; utilisez `f(&x)` lorsqu'une désambiguïsation explicite est souhaitée. |
| `catch (ref E e)` | `catch (E& e)` | Liaison d'exception par référence. |

## Alias de référence locale

Une variable locale peut être déclarée comme alias d'un objet existant :

```VeroScript
int main()
{
	int value = 1;
	int& alias = value;
	const int& view = value;

	alias = 2;
	print(view);
	return 0;
}
```

`alias` et `view` font tous deux référence au stockage de `value`. Une variable de référence ne devient pas un objet indépendant et ne copie pas sa cible.

## Références dans l'itération de plage

Une variable de plage normale reçoit une valeur d'élément. Pour les types valeur tels que les structures, la modification de la variable de boucle ne réécrit pas dans le conteneur d'origine :

```VeroScript
for (Point point : points)
{
	point.x = 0;
}
```

Utilisez `T&` pour faire de la variable de boucle un alias de l'élément d'origine :

```VeroScript
for (Point& point : points)
{
	point.x = 0;
}
```

Les tableaux, les tableaux natifs de taille fixe, les deques et les valeurs de carte prennent en charge l'itération de la plage de référence. Utilisez `const T&` pour une collection en lecture seule.

Lorsque l’itération de la carte nécessite à la fois une clé et une valeur, utilisez `pair<K, V>&` ; lorsque seule la valeur est nécessaire, parcourez `V&` :

```VeroScript
for (pair<string, int>& entry : counts)
{
	entry.second += 1;
}
```

## Références d'éléments

Un élément de tableau ou de carte peut être passé directement comme argument de référence :

```VeroScript
void bump(int& value)
{
	value += 1;
}

bump(values[0]);
bump(counts["total"]);
```

Une référence d'élément ne copie pas l'élément, donc les modifications apportées via celui-ci restent dans le conteneur d'origine après l'appel. Les champs imbriqués et les chemins d'éléments peuvent également produire des références tant que chaque objet du chemin reste valide.

## Retours de référence

Une fonction peut renvoyer une référence mutable ou en lecture seule. Une expression renvoyant une référence reste une lvalue assignable et peut être incrémentée ou liée à une autre référence :

```VeroScript
int Counter = 1;
array<int> Values = array<int>();

int& counter_ref()
{
	return Counter;
}

int& first_value()
{
	return Values[0];
}

const int& read_counter()
{
	return Counter;
}

int main()
{
	Values.push(40);
	counter_ref() += 4;
	first_value() += 2;
	print(read_counter());
	return 0;
}
```

Un retour de référence doit pointer vers un stockage qui reste valide. Il peut renvoyer un élément global, un conteneur, un champ d'objet ou une référence existante ; il ne peut pas renvoyer une variable locale de fonction ordinaire dont le stockage de pile se termine par la fonction. Une référence mutable ne peut pas se lier à un retour de référence const.

Une variable de handle de classe peut également être renvoyée via un retour de référence : la référence pointe vers l'emplacement du handle plutôt que de copier un nouvel objet. Ceci est différent du comportement d'identité partagée de la classe elle-même et doit être documenté explicitement dans une API.

## Références et types de fonctions

La direction de référence fait partie d’un type de fonction. Les valeurs de fonction et les lambdas peuvent utiliser `int&` ou `const int&` ; les appels lient les arguments de référence automatiquement (ou acceptent `&value` explicite pour lever l'ambiguïté) :

```VeroScript
void add_one(int& value)
{
	value += 1;
}

int main()
{
	function(int&) -> void mutate = add_one;
	int value = 3;
	mutate(value);
	print(value);
	return 0;
}
```

## Classement de surcharge avec références

Lorsque plusieurs surcharges sont viables, le compilateur compare les arguments par paires selon la dominance de Pareto : un candidat gagne s'il n'est pas moins bon sur aucun paramètre et strictement meilleur sur au moins un paramètre.

- **Paramètre unique de même type** : lorsque `f(T)` et `f(T&)` (ou `f(const T&)`) présentent des correspondances de type également exactes sur un seul argument `x`, `f(x)` préfère `f(T)` par valeur (et un temporaire préfère également `f(T)` à `f(const T&)`) ; passez `f(&x)` pour sélectionner `f(T&)` et modifier `x`. Lorsque seules `f(T&)` et `f(const T&)` existent, une lvalue mutable préfère `f(T&)` et une lvalue en lecture seule préfère `f(const T&)`. Une correspondance exacte `T&` l'emporte toujours sur une conversion numérique implicite (par exemple `f(int&)` l'emporte sur `f(double)` pour une variable `int`).
- **Ambiguïté réelle multiparamètre** : lorsque différents paramètres favorisent différents candidats (par exemple `f(int, int&)` contre `f(int&, int)` appelé avec `f(a, b)`), aucun candidat ne domine et l'appel est réellement ambigu. Utilisez `f(a, &b)` ou `f(&a, b)` pour sélectionner la surcharge souhaitée.
- **Expressions d'opérateurs** : le `&x` explicite est uniquement un marqueur d'argument d'appel et n'est jamais utilisé dans les expressions d'opérateurs (`a + b`, `a[i]`).

```VeroScript
int pick(int value) { return 1; }
int pick(int& value) { value = 8; return 2; }

int main()
{
	int x = 3;
	assert(pick(x) == 1 && x == 3);
	assert(pick(&x) == 2 && x == 8);
	return 0;
}
```

## Restrictions et durée de vie

- Les références modifiables ne peuvent pas avoir de valeur par défaut. Les références en lecture seule acceptent les valeurs littérales par défaut prises en charge, via des temporaires conservés par l’appelant. Les références ne peuvent pas être variadiques.
- Les références ne possèdent pas d'objets, ne prennent pas en charge l'arithmétique des pointeurs et ne prolongent pas automatiquement la durée de vie des objets ordinaires.
- `T&`, `T const&`, `const T&` et `const T const&` affectent les types de fonctions, les surcharges et les vérifications de liaison.
- Un temporaire lié à une référence en lecture seule vit pendant toute la durée de l'appel englobant ; retourner ou capturer une référence vers un temporaire est rejeté.
- Une référence ordinaire doit être utilisée tant que son stockage cible reste valide.
- Les captures de référence Lambda utilisent des cellules de référence partagées gérées, de sorte qu'une fermeture peut survivre en toute sécurité à la fonction qui l'a créée ; voir [Lambdas et valeurs de fonction](lambdas.md).

Des exemples de référence exécutables sont répertoriés dans l'[index des exemples](../examples.md).

Une référence à un élément emprunte le conteneur et l’entrée d’origine. Réaffecter la variable du conteneur ne change pas sa cible. Une affectation sur place, un ajout en fin ou l’insertion d’une autre clé préservent la cible ; une entrée expirée ou remplacée produit un diagnostic de référence invalide. Les retours par référence gérés et les captures Lambda conservent leurs règles de durée de vie.

<!-- docs-navigation -->

---

[Documentation utilisateur](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/fr-FR/index.md)

Langue: [en-US](../../en-US/language-basics/references.md) · [de-DE](../../de-DE/language-basics/references.md) · [es-ES](../../es-ES/language-basics/references.md) · [fr-FR](references.md) · [it-IT](../../it-IT/language-basics/references.md) · [ja-JP](../../ja-JP/language-basics/references.md) · [ko-KR](../../ko-KR/language-basics/references.md) · [pt-BR](../../pt-BR/language-basics/references.md) · [ru-RU](../../ru-RU/language-basics/references.md) · [zh-CN](../../zh-CN/language-basics/references.md) · [zh-TW](../../zh-TW/language-basics/references.md)
