# Variables

A variable is a named declaration with a type that stores a value at runtime. Variables can be declared at module scope, inside functions or blocks, and as struct or class members.

## Declarations

A variable declaration specifies a type, a name and an initializer:

```VeroScript
int count = 0;
int limit = 10;
string name = "VeroScript";
```

Module-level variables, `const` variables, `auto` variables, and references require an explicit initializer at declaration. Explicitly typed mutable local variables may omit an initializer (for example, `int count;`) as long as every control-flow path assigns a value before the first read; container locals default-construct when declared without an initializer. Struct and class fields may omit an initializer and then use their type's field-default rules.

## Initialization

VeroScript supports constructor calls and brace initialization:

```VeroScript
array<int> values = array<int>{1, 2, 3};
map<string, int> counts = map<string, int>();
```

User-defined types can be initialized by calling a constructor:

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

## Assignment

After declaration, a variable can be modified with an assignment expression:

```VeroScript
int value = 1;
value = 2;
value += 3;
```

The two sides of an assignment must satisfy the language's conversion rules. Assignment does not change the variable's static type.

## Local and global variables

A variable declared in a function or block is local. A variable declared at module scope is global and can be accessed by functions in the same module:

```VeroScript
int global_count = 0;

void increment()
{
	global_count += 1;
}
```

Access to a global across modules is subject to import and export rules. Scope describes where a name is valid; visibility is also affected by module boundaries and access specifiers.

## `auto` variables

`auto` infers the type from the initializer:

```VeroScript
auto answer = 42;
auto text = "hello";
```

An `auto` variable must be initialized. Once inferred, it remains a statically typed variable and cannot be assigned a different type later.

## Definite assignment, two-level `const`, and `null`

- **Definite assignment**: Explicitly typed mutable local variables may be declared without an initializer and assigned before first read. Full control-flow graph (CFG) analysis rejects reads along any path where the variable is not definitely assigned — including branches, loops that may execute zero times, overloaded-operator throw edges, typed `catch` handler order, nested `try`/`finally` blocks, and backward `goto` chains. First complete assignment to a deferred struct local is treated as construction, while subsequent assignments invoke assignment operators. See [examples/definite_assignment.vs](../../../../Scripts/examples/definite_assignment.vs).
- **Two-level `const` (bare handles vs wrapper types)**:
  - For **bare class or interface handles** (`class C`, `interface I`): `const C` makes the target object immutable while allowing the handle slot to be rebound; `C const` makes the handle slot non-rebindable while the target object remains mutable; `const C const` makes both immutable.
  - For **wrapper value types** (`shared<T>`, `handle<T>`, `weak<T>`, `optional<T>`): outer `const` qualifies the wrapper slot itself, while inner `const` qualifies the payload. For example, `const shared<C>` prevents rebinding the wrapper slot (the payload `C` remains mutable), `shared<const C>` prevents mutating the target through that wrapper (the wrapper slot can still be rebound), and `const shared<const C>` prevents both.
  - `readonly<T>` has been removed in favor of two-level `const`; the name remains reserved solely to report a migration diagnostic.

```VeroScript
// Bare class handle:
const Node view = Node();   // target read-only; slot can be rebound
Node const fixed = Node();  // slot fixed; target mutable
const Node const locked = Node(); // both fixed and read-only

// Wrapper value type:
const shared<Node> fixed_wrapper = shared<Node>(Node()); // wrapper slot fixed; target mutable
shared<const Node> readonly_payload = shared<const Node>(Node()); // target read-only; slot rebindable
```

- **Reserved `null`**: `null` is a reserved null-handle literal equivalent to `nullptr` and can no longer be used as an identifier.

<!-- docs-navigation -->

---

[User documentation](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/en-US/index.md)

Language: [en-US](variables.md) · [de-DE](../../de-DE/language-basics/variables.md) · [es-ES](../../es-ES/language-basics/variables.md) · [fr-FR](../../fr-FR/language-basics/variables.md) · [it-IT](../../it-IT/language-basics/variables.md) · [ja-JP](../../ja-JP/language-basics/variables.md) · [ko-KR](../../ko-KR/language-basics/variables.md) · [pt-BR](../../pt-BR/language-basics/variables.md) · [ru-RU](../../ru-RU/language-basics/variables.md) · [zh-CN](../../zh-CN/language-basics/variables.md) · [zh-TW](../../zh-TW/language-basics/variables.md)
