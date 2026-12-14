# Fonctions

Une fonction est une déclaration appelable nommée avec une liste de paramètres et un type de retour. Les fonctions peuvent être définies au niveau du module ou en tant que membres d'une structure, d'une classe ou d'une interface.

## Déclarations de fonctions

Une déclaration de fonction contient un type de retour, un nom, une liste de paramètres et un corps :

```VeroScript
int add(int left, int right)
{
	return left + right;
}
```

`void` indique que la fonction ne renvoie pas de valeur :

```VeroScript
void print_message(string message)
{
	print(message);
}
```

## Le point d'entrée `main`

Un point d'entrée d'application peut renvoyer `int` ou `void` et peut prendre au plus un paramètre `string[]`. Une valeur de retour `int` devient le code de sortie du processus ; `void` est traité comme `0`. Le paramètre d'entrée ne peut pas être un paramètre de référence, variadique ou par défaut :

```VeroScript
int main(string[] args)
{
	if (len(args) == 0)
	{
		return 2;
	}
	print(args[0]);
	return 0;
}
```

Seul le module d'entrée peut fournir `main` ; un module de bibliothèque ne peut pas définir un point d'entrée d'application.

Lorsque `int main` renvoie normalement ou atteint son accolade fermante sans retour explicite, le code résultat est la valeur renvoyée ou `0`. `exit(n)` est prioritaire sur la valeur de retour `main` et `exit(0)` enregistre toujours que le script a explicitement demandé une sortie. Pour les API du moteur, un `ExitCode` différent de zéro ne signifie pas en soi que le moteur est en panne ; un hôte doit inspecter `bSuccess`, `ExitCode` et `bExitRequested` ensemble.

Les paramètres et les variables locales dans le corps de la fonction suivent les règles normales de fonction et de portée de bloc.

## Paramètres et valeurs de retour

Les arguments sont mis en correspondance avec les paramètres dans l'ordre de déclaration. Leurs types doivent satisfaire aux règles de conversion du langage :

```VeroScript
double average(double total, int count)
{
	return total / count;
}
```

Le type d'une expression `return` doit être compatible avec le type de retour de la fonction. Une fonction `void` peut utiliser `return` sans expression pour mettre fin à l'exécution plus tôt.

## Arguments par défaut

Un paramètre peut fournir une valeur par défaut. Si l'appelant omet cet argument, l'expression par défaut déclarée est utilisée :

```VeroScript
int clamp(int value, int minimum = 0, int maximum = 100)
{
	if (value < minimum)
	{
		return minimum;
	}
	if (value > maximum)
	{
		return maximum;
	}
	return value;
}

int main()
{
	print(clamp(120));
	print(clamp(-1, -10, 10));
}
```

Les paramètres par défaut doivent former une séquence finale dans la liste des paramètres. Ne placez pas un paramètre obligatoire après un paramètre facultatif.

## Surcharge de fonctions

Plusieurs fonctions portant le même nom peuvent être déclarées dans une seule portée lorsque leurs listes de paramètres les distinguent :

```VeroScript
int abs_value(int value)
{
	return value < 0 ? -value : value;
}

double abs_value(double value)
{
	return value < 0.0 ? -value : value;
}
```

Lorsqu'une fonction est appelée, le compilateur sélectionne une surcharge en utilisant le nom, le nombre d'arguments, les types d'arguments et les conversions disponibles. Si plusieurs candidats correspondent également, la compilation échoue avec une ambiguïté de surcharge.

## Paramètres de référence

Les paramètres de référence permettent à une fonction de modifier un objet appartenant à son appelant en utilisant `&` en suffixe (`T&`, `const T&`). Les appelants passent normalement les arguments directement ; le compilateur lie la référence automatiquement, et `&value` peut être écrit explicitement pour lever l'ambiguïté entre surcharges :

```VeroScript
void increment(int& value)
{
	value += 1;
}

int main()
{
	int value = 1;
	increment(value);
}
```

VeroScript n'a pas de type de pointeur de script à usage général et les références ne prennent pas en charge l'arithmétique des pointeurs. Voir [Références](references.md) pour le `const` à deux niveaux, la désambiguïsation explicite `&x` et le classement de surcharge.

## Déduction du type de retour et types de retour en fin de signature

Les fonctions libres, méthodes statiques, méthodes non virtuelles et fonctions génériques peuvent déduire leur type de retour avec `auto`, `auto&`, `const auto&` ou `decltype(auto)`, ou déclarer un type de retour explicite en fin de signature avec `auto name(...) -> ReturnType` :

```VeroScript
auto scale(int x) -> double
{
	return x * 1.5;
}

auto double_it(int x)
{
	return x * 2;
}

int GlobalCounter = 1;
decltype(auto) counter_ref()
{
	return (GlobalCounter);
}

int main()
{
	assert(double_it(3) == 6);
	assert(scale(2) == 3.0);
	counter_ref() = 9;
	assert(GlobalCounter == 9);
	return 0;
}
```

- `auto` ordinaire retire les références et le `const` de premier niveau ; `decltype(auto)` préserve le type exact (y compris le caractère de référence) de l'expression de retour tout en continuant d'appliquer les contrôles de durée de vie des retours par référence.
- Toutes les instructions `return` atteignables doivent s'accorder exactement sur le même type ; les corps vides ou contenant uniquement des `return` nus déduisent `void`.
- Les listes entre accolades nues (`return {3, 4};`), `null`/`nullptr` nus, `-> auto`, `auto main(...)`, les méthodes virtuelles/d'interface et les déclarations natives ne peuvent pas utiliser la déduction du type de retour.

## Paramètres génériques abrégés

Les fonctions libres ordinaires et les méthodes non virtuelles peuvent utiliser des paramètres `auto`, `auto&` ou `const auto&` comme raccourci pour des paramètres de modèle :

```VeroScript
auto add_any(auto a, auto b)
{
	return a + b;
}

void bump_any(auto& value)
{
	value += 1;
}

int main()
{
	int n = 2;
	bump_any(n);
	assert(add_any(n, 4) == 7);
	assert(add_any(1, 2.5) == 3.5);
	return 0;
}
```

Chaque paramètre `auto` introduit un paramètre de modèle indépendant. `auto...`, les espaces réservés imbriqués tels que `array<auto>`, ainsi que les paramètres `auto` abrégés sur les méthodes virtuelles, `main` ou les constructeurs ne sont pas pris en charge.

## Paramètres variadiques typés et paquets de paramètres

Une fonction peut utiliser `T... name` pour déclarer une séquence homogène d'arguments partageant un même type d'élément :

```VeroScript
void print_all(string... values)
{
	for (string value : values)
	{
		print(value);
	}
}
```

À l'intérieur de la fonction, un paramètre variadique typé homogène (`T... name`) se comporte comme un `array<T>` (de sorte que `values...` et `sizeof...(values)` y sont rejetés). Il doit être le dernier paramètre, ne peut pas avoir de valeur par défaut et ne peut pas être une référence (`T&...` est réservé aux paquets de paramètres de modèle). Pour les paquets de paramètres hétérogènes développés élément par élément (`template<typename... Ts> void f(Ts... args)`) et les expressions de pliage, voir [Génériques](generics.md).

## Valeurs de fonction et lambdas

Les fonctions peuvent être transmises sous forme de valeurs et les lambdas peuvent créer des fonctions anonymes. Un type de fonction décrit sa liste de paramètres et son type de retour :

```VeroScript
int apply(function(int) -> int operation, int value)
{
	return operation(value);
}

int main()
{
	function(int) -> int increment = function(int value) -> int => value + 1;
	print(apply(increment, 41));
}
```

`fn` est une orthographe abrégée pour `function`. Les règles de capture pour les valeurs de fonction et les lambdas, ainsi que les fonctions génériques et les fonctions membres, sont couvertes dans des références dédiées.

<!-- docs-navigation -->

---

[Documentation utilisateur](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/fr-FR/index.md)

Langue: [en-US](../../en-US/language-basics/functions.md) · [de-DE](../../de-DE/language-basics/functions.md) · [es-ES](../../es-ES/language-basics/functions.md) · [fr-FR](functions.md) · [it-IT](../../it-IT/language-basics/functions.md) · [ja-JP](../../ja-JP/language-basics/functions.md) · [ko-KR](../../ko-KR/language-basics/functions.md) · [pt-BR](../../pt-BR/language-basics/functions.md) · [ru-RU](../../ru-RU/language-basics/functions.md) · [zh-CN](../../zh-CN/language-basics/functions.md) · [zh-TW](../../zh-TW/language-basics/functions.md)
