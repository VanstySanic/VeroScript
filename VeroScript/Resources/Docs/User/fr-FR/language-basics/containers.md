# Conteneurs

Les types de conteneurs VeroScript utilisent des arguments génériques pour décrire leurs types d'élément ou de clé/valeur. À l'exception des tableaux natifs de taille fixe, les conteneurs sont généralement représentés par des descripteurs partagés ; l'attribution d'un conteneur à une autre variable peut faire en sorte que les deux variables fassent référence au même objet conteneur.

## Règles communes

Les types de conteneurs utilisent des crochets angulaires pour les arguments de type, prennent en charge aussi bien l'initialisation par liste de copie (`= {...}`) que l'initialisation directe entre accolades (`array<int> values{1, 2, 3};`, évaluée strictement de gauche à droite), et `len` renvoie leur nombre d'éléments ou d'entrées :

```VeroScript
array<int> values{1, 2, 3};
map<string, int> counts = map<string, int>();
auto item = pair(1, "x");

print(len(values));
print(len(counts));
print(item.first);
```

Le type intégré `pair<A, B>` prend en charge la construction à deux valeurs ainsi que la déduction d'arguments de modèle de classe (CTAD : `pair(1, "x")` / `pair{1, "x"}`), et se déstructure proprement avec les liaisons structurées locales (`auto [k, v] = item;`). Les éléments insérés doivent correspondre au type d'élément déclaré ; les types d'indice ou de clé de carte incorrects (comme l'indexation de `map<int, int>` avec `string` ou `int64`) sont rejetés à la compilation. Les types de valeur tels que les structures sont copiés lors de l'insertion ; les classes et autres types de handles conservent leur sémantique de handle.

La plupart des conteneurs prennent en charge l'itération de plage. Une variable de boucle de valeur reçoit une copie d'élément ; une variable de boucle `T&` peut modifier l'élément dans le conteneur. Les cartes prennent également en charge les itérations de valeur, de clé et d’entrées clé/valeur.

## `map` et `ordered_map`

`map<K, V>` associe les clés aux valeurs et utilise l'indexation pour accéder à une valeur :

```VeroScript
map<string, int> scores = map<string, int>();
scores["alice"] = 95;
scores["bob"] = 88;

print(scores["alice"]);
print(scores.has("bob"));
```

Les opérations courantes comprennent :

| Opération | Descriptif |
| --- | --- |
| `m[key]` | Lire ou écrire la valeur d'une clé |
| `key in m` | Tester si une clé existe (opérateur d'appartenance ; fonctionne aussi sur les ensembles) |
| `m.has(key)` | Tester si une clé existe |
| `m.remove(key)` | Supprimer une clé et indiquer si elle a été supprimée |
| `m.keys()` | Renvoyez les clés sous `array<K>` |
| `m.values()` | Renvoie les valeurs sous la forme `array<V>` |
| `m.entries()` | Renvoie les entrées clé/valeur sous forme de tableau |
| `m.clear()` | Effacer la carte |
| `len(m)` | Renvoie le nombre de clés |

`map` n’est pas ordonné ; l’ordre des clés renvoyées par `keys()` n'est pas spécifiée. `ordered_map` conserve l’ordre de première insertion des clés distinctes. La mise à jour d'une clé existante ne la déplace pas.

Une classe de script peut servir de clé dans une table ou d’élément dans un ensemble, y compris dans les variantes ordonnées et multiples. Le conteneur conserve une référence forte à ces objets et les compare par identité. Deux instances distinctes restent distinctes même si leurs champs ont les mêmes valeurs. Une référence de script nulle ne possède pas d’identité de clé.

## Éligibilité des clés, concepts standard et clés de `struct` de script

Les sept conteneurs associatifs (`map`, `ordered_map`, `multimap`, `ordered_multimap`, `set`, `multiset`, `ordered_multiset`) partagent une vérification unifiée d'éligibilité des clés. Les alias de types déclarés avec `using` ou `typedef` (par exemple `using Index = int;`) se résolvent de manière transparente aussi bien dans les déclarations directes (`map<Index, int>`, `set<Index>`) que dans les instanciations génériques.

### Catégories de clés prises en charge

| Catégorie de clé | Règle d'égalité et de stockage |
| --- | --- |
| Scalaires intégrés et chaînes | `char`, `int`, `unsigned int`, `int64`, `uint64`, `string`, `wstring` (et leurs alias) sont comparés par valeur. |
| Énumérations | Les énumérations portées et les énumérations hôtes éligibles préservent l'identité du type d'énumération et sont comparées par valeur. |
| Classes de script, classes hôtes, `shared<T>` / `handle<T>` | Détenus fortement et comparés par **identité d'instance ou de wrapper**, en ignorant les champs et tout `operator==` ou `hash()` défini par l'utilisateur. Les handles nuls ou invalides sont rejetés. |
| Structures hôtes | Stockées par copie lorsque l'hôte enregistre les callbacks de clonage, d'égalité et de hachage pour le type. |
| Structures de script | Stockées sous forme d'**instantanés par valeur indépendants** et comparées par valeur lorsque la structure satisfait le contrat de clé par valeur v1 ci-dessous. |
| Types rejetés | `bool`, `float`, `double`, `variant`, les interfaces, `weak<T>` et les conteneurs dynamiques ne peuvent pas être des clés. |

### `std::Equatable<T>`, `std::Hashable<K>`, `std::hash` et `std::key_equal`

L'espace de noms `std` fournit deux concepts indépendants à un paramètre et deux fonctions de protocole de clé :

- `std::Equatable<T>` : satisfait lorsque `requires(const T a, const T b) { { a == b } -> bool; }` est vérifié.
- `std::Hashable<K>` : satisfait lorsque `K` dispose d'un protocole complet de clé de conteneur. Une classe avec un `operator==` supprimé satisfait toujours `std::Hashable<K>` (par identité) tout en échouant à `std::Equatable<K>` ; une structure dotée uniquement de `operator==` satisfait `std::Equatable<T>` mais pas `std::Hashable<T>`.
- `std::hash(k) -> uint64` et `std::key_equal(a, b) -> bool` : invoquent le protocole exact de clé utilisé par les conteneurs associatifs (avec emprunt automatique en lecture seule ; les formes explicites `std::hash<K>(k)` / `std::key_equal<K>(a, b)` sont également prises en charge).

### Clés par valeur de `struct` de script (contrat v1)

Pour utiliser une `struct K` de script comme clé de carte ou élément d'ensemble :

1. **Méthodes requises** : `K` doit déclarer un `bool operator==(const K& other) const` public, non supprimé et non modèle (pouvant être `= default`) ainsi qu'un `uint64 hash() const`. L'égalité membre par membre implicite ne suffit pas à elle seule.
2. **Champs de valeur copiables** : `K` doit être copiable membre par membre (constructeur de copie implicite ou `= default` ; les constructeurs normaux personnalisés sont autorisés et un constructeur par défaut n'est pas requis). Les champs d'instance et de base peuvent être des entiers, `char`, `bool`, `string`, des énumérations ou des structures de script imbriquées copiables. Les champs de référence, champs `mutable`, champs flottants (`float`/`double`), handles de classe, wrappers, conteneurs et constructeurs de copie ou destructeurs définis par l'utilisateur sont rejetés pour les clés de structure en v1.
3. **Obligation de cohérence du hachage** : `operator==` doit être réflexif, symétrique et transitif, et `std::key_equal(a, b)` doit impliquer `std::hash(a) == std::hash(b)`. Les deux méthodes doivent être stables et exemptes d'effets de bord observables. Les valeurs de hachage ne sont pas garanties stables entre processus, architectures ou versions.
4. **Instantané, mutation et réentrance** : l'insertion d'une clé de structure stocke un instantané indépendant ; muter la variable de l'appelant ou une copie renvoyée par `keys()` / `entries()` ne modifie pas les clés stockées. L'itération directe sur les entrées de carte (`pair<K, V>&`) interdit de muter `.first`. La réentrance dans le même conteneur pendant l'exécution du `hash()` ou de `operator==` de sa clé est rejetée, et les exceptions laissent l'état du conteneur inchangé.

```VeroScript
struct Key
{
	int id = 0;

	Key(int n)
	{
		id = n;
	}

	bool operator==(const Key& other) const = default;

	uint64 hash() const
	{
		return cast<uint64>(id & 1); // collision de hachage volontaire pour 1 et 3
	}
};

template<std::Hashable K>
bool containsKey(std::map<K, int> m, K k)
{
	return k in m;
}

int main()
{
	Key a = Key(1);
	Key b = Key(1);
	Key c = Key(3);
	print(std::hash(a) == std::hash(c)); // true (collision)
	print(std::key_equal(a, c));         // false

	std::map<Key, int> m = std::map<Key, int>();
	m[a] = 10;
	m[c] = 30;
	m[b] = 11;
	a.id = 9;
	print(len(m));              // 2
	print(m[b]);                // 11
	print(m[c]);                // 30
	print(containsKey(m, a));   // false
	return 0;
}
```

## `multimap` et `ordered_multimap`

`multimap<K, V>` permet à une clé d'avoir plusieurs valeurs. Utilisez `add` pour ajouter une valeur ; l'indexation renvoie le `array<V>` associé à la clé :

```VeroScript
multimap<string, int> grouped = multimap<string, int>();
grouped.add("alpha", 1).add("alpha", 2);

print(grouped["alpha"][0]);
print(len(grouped["alpha"]));
```

`remove(key)` supprime toutes les valeurs stockées sous cette clé. `ordered_multimap` conserve en outre l’ordre de première insertion des clés distinctes.

## `set` et `multiset`

`set<T>` stocke des éléments uniques. L'ajout d'un élément existant ne crée pas de deuxième élément :

```VeroScript
set<string> names = set<string>();
names.add("alice");
names.add("alice");
print(names.has("alice"));
```

`remove(value)` supprime un élément et `clear()` vide l'ensemble. `multiset<T>` autorise les valeurs répétées et fournit `count(value)` :

```VeroScript
multiset<int> numbers = {2, 1, 2, 3, 2};
print(numbers.count(2));
numbers.remove(2);
```

Pour un `multiset`, `remove(value)` supprime une occurrence. `ordered_multiset` conserve le premier ordre d’insertion des valeurs distinctes.

## Files d'attente, piles, files d'attente prioritaires et deques

| Type | Sémantique | Opérations communes |
| --- | --- | --- |
| `queue<T>` | Premier entré, premier sorti | `push`, `pop`, `front` |
| `stack<T>` | Dernier entré, premier sorti | `push`, `pop`, `top` |
| `priority_queue<T>` | Supprime par priorité ; l'implémentation actuelle renvoie le maximum en premier | `push`, `pop`, `top` |
| `deque<T>` | Insertion et retrait aux deux extrémités, plus indexation entière | `push_front`, `push_back`, `pop_front`, `pop_back` |

Par exemple, `queue<T>` ajoute à l'arrière et supprime depuis l'avant, tandis que `stack<T>` ajoute et supprime en haut. Utilisez `len` pour obtenir le nombre actuel d’éléments.

## Itération de la carte

Une carte peut être itérée par valeur ou par entrée clé/valeur :

```VeroScript
map<string, int> scores = map<string, int>();
scores["alice"] = 95;

for (int value : scores)
{
	print(value);
}

for (pair<string, int>& entry : scores)
{
	entry.second += 1;
}
```

Vous pouvez également parcourir `scores.keys()` et accéder à chaque valeur avec `scores[key]`. L'ordre d'une carte non ordonnée ne doit pas être utilisé comme logique de programme.

### Snapshots et vues d’entrées

`m.entries()` renvoie un `array<pair<K, V>>` de snapshots par valeur. Un `pair<K, V>&` obtenu en parcourant directement `m` est une vue modifiable de l’entrée de la carte. Ne traitez pas une référence vers un élément de `m.entries()` comme une référence vers la carte ; modifiez-la par une itération directe des entrées ou avec `m[key]`.

## `channel`

`channel<T>` est un handle partagé utilisé pour communiquer entre des tâches simultanées. La bibliothèque standard `concurrent.vs` fournit les fonctions `channel_send`, `channel_recv` et `channel_close` :

```VeroScript
import "concurrent.vs";

channel<int> values = channel<int>();
std::concurrent::channel_send(values, 42);
int result = std::concurrent::channel_recv(values);
std::concurrent::channel_close(values);
```

Les canaux sont normalement utilisés avec `spawn`, `join` et les fonctions de tâche. Le comportement de blocage, les types transférables et la durée de vie des tâches appartiennent à la référence d’exécution simultanée plutôt qu’à la référence générale du conteneur.

Les longueurs et nombres d’éléments, dont `multiset.count(value)`, renvoient un `int64` non négatif. Les indices de deque utilisent `int64`, tandis que les clés de map gardent leur type déclaré. Consultez les [fonctions intégrées](../standard-library/builtins.md) pour les conversions et limites de longueur, et la [concurrence](../standard-library/concurrent.md) pour les nombres et capacités des canaux.

<!-- docs-navigation -->

---

[Documentation utilisateur](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/fr-FR/index.md)

Langue: [en-US](../../en-US/language-basics/containers.md) · [de-DE](../../de-DE/language-basics/containers.md) · [es-ES](../../es-ES/language-basics/containers.md) · [fr-FR](containers.md) · [it-IT](../../it-IT/language-basics/containers.md) · [ja-JP](../../ja-JP/language-basics/containers.md) · [ko-KR](../../ko-KR/language-basics/containers.md) · [pt-BR](../../pt-BR/language-basics/containers.md) · [ru-RU](../../ru-RU/language-basics/containers.md) · [zh-CN](../../zh-CN/language-basics/containers.md) · [zh-TW](../../zh-TW/language-basics/containers.md)
