# Variables

Une variable est une déclaration nommée avec un type qui stocke une valeur au moment de l'exécution. Les variables peuvent être déclarées au niveau du module, à l'intérieur de fonctions ou de blocs, et en tant que membres de structure ou de classe.

## Déclarations

Une déclaration de variable indique un type, un nom et une valeur initiale :

```VeroScript
int count = 0;
int limit = 10;
string name = "VeroScript";
```

Les variables au niveau du module, les variables `const`, les variables `auto` et les références doivent recevoir un initialiseur explicite à la déclaration. Une variable locale mutable explicitement typée peut omettre son initialiseur (par exemple `int count;`) à condition d’être affectée sur chaque chemin de contrôle avant sa première lecture ; les conteneurs locaux sont construits par défaut lorsqu’ils sont déclarés sans initialiseur. Les champs de structure ou de classe peuvent omettre l’initialiseur ; les règles de valeur par défaut des champs s’appliquent alors.

## Initialisation

VeroScript prend en charge les appels de constructeur et l'initialisation des accolades :

```VeroScript
array<int> values = array<int>{1, 2, 3};
map<string, int> counts = map<string, int>();
```

Les types définis par l'utilisateur peuvent être initialisés en appelant un constructeur :

```VeroScript
struct Point
{
	int x;
	int y;
};

int main()
{
	Point point = Point();
	point.x = 10;
	point.y = 20;
}
```

## Affectation

Après déclaration, une variable peut être modifiée avec une expression d'affectation :

```VeroScript
int value = 1;
value = 2;
value += 3;
```

Les deux côtés d'une affectation doivent satisfaire aux règles de conversion du langage. L'affectation ne modifie pas le type statique de la variable.

## Variables locales et globales

Une variable déclarée dans une fonction ou un bloc est locale. Une variable déclarée dans la portée du module est globale et accessible par les fonctions du même module :

```VeroScript
int global_count = 0;

void increment()
{
	global_count += 1;
}
```

L'accès à un module global à travers les modules est soumis à des règles d'importation et d'exportation. La portée décrit où un nom est valide ; la visibilité est également affectée par les limites des modules et les spécificateurs d'accès.

## Variable `auto`

`auto` déduit le type à partir de l'initialiseur :

```VeroScript
auto answer = 42;
auto text = "hello";
```

Une variable `auto` doit être initialisée. Une fois déduite, elle reste une variable typée statiquement et ne peut pas se voir attribuer un type différent ultérieurement.

## Affectation avant lecture, `const` à deux niveaux et `null`

- **Affectation avant première lecture** : les variables locales mutables explicitement typées peuvent être déclarées sans initialiseur puis affectées avant leur première lecture. L’analyse complète du graphe de flot de contrôle (CFG) rejette toute lecture sur un chemin non affecté — y compris les branches, les boucles pouvant s’exécuter zéro fois, les arcs d’exception des opérateurs surchargés, l’ordre des blocs `catch` typés, les blocs `try`/`finally` imbriqués et les chaînes de `goto` arrière. La première affectation complète d’une `struct` locale différée est traitée comme une construction, tandis que les suivantes appellent l’opérateur d’affectation. Voir [examples/definite_assignment.vs](../../../../Scripts/examples/definite_assignment.vs).
- **`const` à deux niveaux (handles nus vs types enveloppes)** :
  - Pour les **handles nus de classe ou d’interface** (`class C`, `interface I`) : `const C` rend l’objet cible immuable (l’emplacement peut être réaffecté), `C const` rend l’emplacement non réaffectable (la cible reste mutable) et `const C const` rend les deux immuables.
  - Pour les **types valeurs enveloppes** (`shared<T>`, `handle<T>`, `weak<T>`, `optional<T>`) : le `const` externe qualifie l’emplacement de l’enveloppe elle-même, tandis que le `const` interne qualifie la charge utile. Par exemple, `const shared<C>` interdit de réaffecter l’enveloppe (la cible `C` reste mutable), `shared<const C>` interdit de modifier la cible via cette enveloppe (l’emplacement reste réaffectable) et `const shared<const C>` bloque les deux.
  - `readonly<T>` a été supprimé au profit du `const` à deux niveaux ; le nom reste réservé uniquement pour émettre un diagnostic de migration.

```VeroScript
// Handle nu de classe :
const Node view = Node();         // cible en lecture seule ; emplacement réaffectable
Node const fixed = Node();        // emplacement fixe ; cible mutable
const Node const locked = Node(); // emplacement fixe et cible en lecture seule

// Type valeur enveloppe :
const shared<Node> fixed_wrapper = shared<Node>(Node());          // enveloppe fixe ; cible mutable
shared<const Node> readonly_payload = shared<const Node>(Node()); // cible en lecture seule ; emplacement réaffectable
```

- **Mot réservé `null`** : `null` est un littéral nul réservé équivalent à `nullptr` et ne peut plus servir d’identifiant.

<!-- docs-navigation -->

---

[Documentation utilisateur](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/fr-FR/index.md)

Langue: [en-US](../../en-US/language-basics/variables.md) · [de-DE](../../de-DE/language-basics/variables.md) · [es-ES](../../es-ES/language-basics/variables.md) · [fr-FR](variables.md) · [it-IT](../../it-IT/language-basics/variables.md) · [ja-JP](../../ja-JP/language-basics/variables.md) · [ko-KR](../../ko-KR/language-basics/variables.md) · [pt-BR](../../pt-BR/language-basics/variables.md) · [ru-RU](../../ru-RU/language-basics/variables.md) · [zh-CN](../../zh-CN/language-basics/variables.md) · [zh-TW](../../zh-TW/language-basics/variables.md)
