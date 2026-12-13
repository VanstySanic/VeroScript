# Résolution de surcharge

Lorsque plusieurs fonctions, méthodes ou opérateurs partagent un nom dans une même portée, le compilateur sélectionne un candidat appelable dans le contexte d'appel.

## Fonctions candidates

La résolution des surcharges collecte d’abord les candidats par nom et formulaire d’appel, puis vérifie :

- si le nombre d'arguments correspond ;
- si les types d'arguments satisfont aux règles de conversion de paramètres ;
- si les règles de liaison de référence (`T&`, `const T&` et les marqueurs explicites facultatifs `&x`) sont satisfaites ;
- si les arguments génériques de type/valeur peuvent être déduits et si toutes les contraintes `where`, les raccourcis de concepts et les clauses finales `requires` sont valables ;
- si les arguments par défaut peuvent remplir les positions finales omises.

Le type de retour n'est normalement pas suffisant pour distinguer les surcharges de même nom :

```VeroScript
int parse(int value)
{
	return value;
}

string parse(string value)
{
	return value;
}
```

Lorsque des arguments sont fournis, le compilateur sélectionne le meilleur candidat correspondant en utilisant ses types et ses conversions disponibles. Si aucun candidat ne correspond ou si plusieurs candidats correspondent de manière égale, la compilation génère un diagnostic.

Les conversions implicites sont prises en compte lors de la recherche des candidats, notamment les conversions numériques compatibles et les constructeurs de conversion à un seul paramètre qui ne sont pas marqués `explicit`. Un constructeur `explicit` n'est pas candidat pour une affectation ou une conversion d'argument ordinaire ; demandez-le avec une construction directe ou `cast<T>`. Le compilateur n'enchaîne pas plusieurs conversions définies par l'utilisateur.

## Paramètres de référence

Les appels ordinaires lient les paramètres de référence automatiquement ; un argument explicite `&x` exige un paramètre par référence et rejette les paramètres par valeur ou les temporaires :

```VeroScript
void update(int& value)
{
	value = value + 1;
}

void update(const int& value)
{
	print(value);
}

int number = 1;
update(number); // sélectionne int& (une lvalue modifiable préfère T& à const T&)
```

Plusieurs surcharges viables sont comparées par paires selon la dominance de Pareto : un candidat gagne s'il n'est pas moins bon sur aucun paramètre et strictement meilleur sur au moins un. Pour une correspondance de type exacte sur une lvalue mutable, `T&` l'emporte sur `const T&`, et tous deux l'emportent sur les conversions numériques implicites (par exemple, `f(int&)` l'emporte sur `f(double)` lorsqu'elle est appelée avec une variable `int` `a` ; écrivez `f(cast<double>(a))` pour sélectionner la surcharge `double` par valeur). Une surcharge par valeur `f(T)` et une surcharge par référence `f(T&)` du même type exact sont ambiguës sur `f(x)` et peuvent être désambiguïsées avec `f(&x)`.

## Surcharges génériques

Un candidat générique n'est viable que lorsque ses arguments de type peuvent être déterminés, que ses contraintes sont valables et que ses paramètres peuvent accepter les arguments :

```VeroScript
T identity<T>(T value)
{
	return value;
}

int number = identity(42);
string text = identity<string>("text");
```

Fournissez des arguments de type explicites ou ajustez les paramètres lorsque l'inférence est ambiguë.

## Surcharges des opérateurs

Les surcharges d'opérateurs suivent les mêmes règles de correspondance des candidats. Un opérateur membre inclut l'objet actuel implicite, tandis qu'un opérateur non membre utilise des opérandes explicites ; ses types de paramètres et de retour doivent satisfaire aux règles d’implémentation de l’opérateur. Voir [Opérateurs](../language-basics/operators.md) pour les déclarations.

<!-- docs-navigation -->

---

[Documentation utilisateur](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/fr-FR/index.md)

Langue: [en-US](../../en-US/language-reference/overload-resolution.md) · [de-DE](../../de-DE/language-reference/overload-resolution.md) · [es-ES](../../es-ES/language-reference/overload-resolution.md) · [fr-FR](overload-resolution.md) · [it-IT](../../it-IT/language-reference/overload-resolution.md) · [ja-JP](../../ja-JP/language-reference/overload-resolution.md) · [ko-KR](../../ko-KR/language-reference/overload-resolution.md) · [pt-BR](../../pt-BR/language-reference/overload-resolution.md) · [ru-RU](../../ru-RU/language-reference/overload-resolution.md) · [zh-CN](../../zh-CN/language-reference/overload-resolution.md) · [zh-TW](../../zh-TW/language-reference/overload-resolution.md)
