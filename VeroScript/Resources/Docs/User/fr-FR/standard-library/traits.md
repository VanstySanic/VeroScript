# Traits de type à la compilation — `std::traits`

Fichier du module : `traits.vs`

`std::traits` (et la forme qualifiée depuis la racine `::std::traits`) fournit 21 requêtes et transformations de types à la compilation. Importez `traits.vs` directement ou importez `core.vs` pour accéder aux mêmes déclarations. La visibilité suit les règles habituelles des modules : l'import privé de `traits.vs` dans une dépendance n'est pas réexporté vers les appelants, et la qualification d'espace de noms seule ne remplace pas un import.

`std::traits` est totalement indépendant de `std::i18n` : les deux espaces de noms peuvent être importés et utilisés ensemble sans affecter mutuellement leur état ni leur résolution de noms.

```VeroScript
import "traits.vs";

template<typename T>
int category(T x)
{
	if constexpr (std::traits::is_integral<T>())
	{
		return 1;
	}
	else
	{
		return 0;
	}
}

int main()
{
	int n = 3;
	using V = std::traits::remove_reference_t<decltype((n))>;
	assert(std::traits::is_same<V, int>());
	assert(category(n) == 1 && category(2.5) == 0);
	return 0;
}
```

## Requêtes et transformations (21 entrées)

Toutes les requêtes booléennes sont des appels sans argument évalués à la compilation (`std::traits::query<...>()`) qui renvoient une constante `bool` sans exécuter de constructeurs, de conversions ni de callbacks. Les transformations de type utilisent le suffixe `*_t<T>`. Il n'existe ni modèles de variables `_v`, ni classes enveloppes `::value`, ni spécialisations utilisateur.

| Entrée | Sémantique |
| --- | --- |
| `is_same<A, B>()` | Compare les types normalisés après expansion des alias, en préservant les références, les qualificatifs `const` à deux niveaux, l'identité d'énumération et les arguments génériques fermés. |
| `is_reference<T>()` | `true` uniquement lorsque `T` lui-même est un type référence. |
| `is_integral<T>()` | `true` pour les types entiers signés et non signés du Core (y compris `char`) ; exclut `bool`, les énumérations et les structures utilisateur. |
| `is_floating_point<T>()` | `true` pour `float` et `double`. |
| `is_arithmetic<T>()` | Union de `is_integral<T>()` et `is_floating_point<T>()`. |
| `is_class<T>()` | `true` pour les classes de script et les types hôtes enregistrés comme classes (y compris les handles nus de classe) ; exclut les interfaces. |
| `is_struct<T>()` | `true` pour les structures de script et les types hôtes enregistrés comme structures. |
| `is_enum<T>()` | `true` pour les énumérations de script et d'hôte. |
| `is_interface<T>()` | `true` pour les interfaces de script et d'hôte. |
| `is_shared<T>()` | `true` pour les enveloppes standard `std::shared<U>` / `std::handle<U>` (`shared` et `handle` désignent le même type enveloppe). Ne correspond pas aux handles nus de classe, à `weak<U>` ni aux types utilisateur homonymes. Aucun alias `is_handle` n'existe. |
| `is_weak<T>()` | `true` pour les enveloppes standard `std::weak<U>`. |
| `is_const<T>()` | Pour les types non-références, correspond au `const` d'emplacement ; toujours `false` pour les types références. |
| `is_slot_const<T>()` | `true` lorsque l'emplacement de stockage direct est `const` (traverse une couche de référence ; n'inspecte pas l'intérieur des charges utiles d'enveloppe). |
| `is_object_const<T>()` | `true` lorsqu'un handle de classe ou d'interface cible un objet `const` (traverse une couche de référence ; n'inspecte pas l'intérieur des charges utiles d'enveloppe ; `false` pour les types qui ne sont ni classe ni interface). |
| `remove_reference_t<T>` | Retire une couche de référence (`T&` → `T`). |
| `remove_const_t<T>` | Retire le `const` externe de l'emplacement de stockage sur les types non-références (`const C const` → `const C`). Laisse inchangés les références et le `const` interne d'objet ou de charge utile. |
| `add_const_t<T>` | Ajoute le `const` externe de l'emplacement de stockage sur les types non-références (`C` → `C const`). Laisse les références inchangées. |
| `remove_cvref_t<T>` | Retire une couche de référence puis retire le `const` externe de l'emplacement de stockage (`const C const&` → `const C`). |
| `is_convertible<From, To>()` | Vérifie la conversion implicite ordinaire d'argument de `From` vers `To`. `is_convertible<void, void>()` vaut `true` ; `void` d'un seul côté vaut `false`. |
| `is_constructible<T, Args...>()` | Vérifie l'initialisation directe entre parenthèses `T(args...)` (`Args...` peut être vide pour tester `T()`). `void` n'est pas constructible. |
| `is_copy_constructible<T>()` | Vérifie la copie par valeur depuis un emplacement source `const` de même type (copie de handle pour les classes ; `false` pour `void`). |

Les requêtes numériques, de catégorie de déclaration et d'enveloppe ignorent le `const` de premier niveau, ne retirent pas les références et ne déballent pas les charges utiles d'enveloppe.

## Matrice de qualification `const`

Pour une classe `C`, les handles nus séparent le `const` d'objet (à gauche de `C`) du `const` d'emplacement (à droite de `C`) :

| Type interrogé | `is_const` | `is_slot_const` | `is_object_const` |
| --- | --- | --- | --- |
| `C` | `false` | `false` | `false` |
| `const C` | `false` | `false` | `true` |
| `C const` | `true` | `true` | `false` |
| `const C const` | `true` | `true` | `true` |
| `C&` | `false` | `false` | `false` |
| `const C&` | `false` | `false` | `true` |
| `C const&` | `false` | `true` | `false` |
| `const C const&` | `false` | `true` | `true` |

Pour les types enveloppes tels que `const shared<C>`, le `const` externe ne rend `const` que l'emplacement de l'enveloppe ; `shared<const C>` nécessite d'interroger directement le type de charge utile pour observer le `const` d'objet interne. Pour les types valeur ordinaires (scalaires et structures), le préfixe `const T` et le suffixe `T const` sont équivalents.

## Opérandes références restreints et règles d'utilisation

- **Opérandes références** : ce n'est qu'une fois que la résolution de noms confirme une entrée `std::traits` que sa position d'argument de type peut accepter des types références tels que `int&` ou `decltype((x))`. Les modèles généraux, conteneurs (`array<T>`), champs et alias ordinaires restent soumis aux restrictions habituelles sur les références.
- **Traits imbriqués** : un résultat de transformation préservant une référence (tel que `remove_const_t<const int&>`) peut être transmis directement à une requête `std::traits` externe (par exemple `std::traits::is_reference<std::traits::remove_const_t<const int&>>()` vaut `true`), mais ne peut pas être utilisé là où les références sont interdites (comme `array<std::traits::remove_const_t<const int&>>`).
- **Évaluation à la compilation** : les requêtes fonctionnent dans `if constexpr`, `concept`, `requires`, les constantes `constexpr`, les lambdas à modèle explicite et les expressions de pliage. Interroger `double` ou `int&` n'inspecte que le type et ne lit pas les valeurs d'exécution ni n'assouplit les règles de valeur `constexpr`.
- **Vérifications de capacité** : `is_convertible`, `is_constructible` et `is_copy_constructible` évaluent l'accessibilité en tant qu'appelant non privilégié ; les candidats supprimés, privés, ambigus ou ne satisfaisant pas une contrainte renvoient `false` sans exécuter aucun constructeur ni aucune conversion. Un constructeur `explicit` à un seul argument satisfait `is_constructible` tout en renvoyant `false` pour `is_convertible`.

<!-- docs-navigation -->

---

[Documentation utilisateur](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/fr-FR/index.md) · [en-US](../../en-US/standard-library/traits.md) · [de-DE](../../de-DE/standard-library/traits.md) · [es-ES](../../es-ES/standard-library/traits.md) · [fr-FR](traits.md) · [it-IT](../../it-IT/standard-library/traits.md) · [ja-JP](../../ja-JP/standard-library/traits.md) · [ko-KR](../../ko-KR/standard-library/traits.md) · [pt-BR](../../pt-BR/standard-library/traits.md) · [ru-RU](../../ru-RU/standard-library/traits.md) · [zh-CN](../../zh-CN/standard-library/traits.md) · [zh-TW](../../zh-TW/standard-library/traits.md)
