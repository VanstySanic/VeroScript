# Generics

Generics let a type or function use type and value parameters in its declaration and substitute concrete arguments at use sites. VeroScript supports generic structs, classes, interfaces, and functions, together with `where` interface bounds, trailing `requires (...)` compile-time constraints, and reusable `concept` declarations.

## Generic types

Declare type parameters in angle brackets after the type name:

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

Trailing type parameters can have default types, and a default can refer to an earlier type parameter. Explicit type arguments form a prefix; later arguments can be deduced from context or call arguments. Generic classes, structs, and built-in `pair` also support **class template argument deduction (CTAD)** from constructor or aggregate arguments (for example `Duo("score", 10)` deduces `Duo<string, int>`, and `pair(1, "x")` / `pair{1, "x"}` deduces `pair<int, string>`).

## Generic functions

Declare function type parameters after the function name:

```VeroScript
T identity<T>(T value)
{
	return value;
}

string text = identity<string>("VeroScript");
int number = identity(42);
```

When the arguments provide enough information, the type arguments can be omitted. Supply them explicitly when a particular type must be selected.

`template<T>` is another readable spelling for a generic declaration. It follows the same generic rules as a type or function name followed by `<T>`:

```VeroScript
template<T>
T identity_again(T value)
{
	return value;
}
```

## Type constraints

Use `where` to require an interface contract from a type parameter:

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

A type parameter can have multiple interface constraints:

```VeroScript
T describe<T>(T value) where T : IReadable, IName
{
	return value;
}
```

Constraints are checked at compile time. A concrete type used to call a generic function or instantiate a generic type must satisfy every declared constraint.

An interface type alias or alias chain can be used as a constraint: after `using Readable = IReadable;`, write `where T : Readable`. Aliases to concrete generic interfaces such as `IBox<int>` are also supported. The alias is resolved in the declaration's module, and the concrete argument must still implement the resulting interface.

## Compile-time constraints (`requires`), `concept`, and `if constexpr`

VeroScript separates interface bounds, compile-time boolean constraints, reusable structural concepts, and body-level compile-time branching:

| Construct | Role | Example |
| --- | --- | --- |
| `template<...>` or post-name `<...>` | Declare type and value template parameters | `template<T, int N>` or `readBlock<T, int N>` |
| `template<Concept T>` | Shorthand single-parameter concept constraint | `template<Addable T>` or `combine<Addable T>` |
| `where` | Require interface conformance | `where T : IReader` |
| `requires (...)` | Filter a candidate by a compile-time `bool` expression | `requires (N > 0 && N <= 64)` |
| `concept` | Name a reusable compile-time constraint or expression check | `concept Readable<T> = requires(T x) { x.read(); };` |
| `if constexpr (...)` | Select a compile-time branch inside an already chosen body | `if constexpr (std::Hashable<T>) { ... }` |

### Trailing `requires (...)` clauses

Generic free functions, method templates, generic classes, structs, and interfaces accept an optional trailing `requires` clause after `where` (and after any method qualifiers or inheritance list):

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

- The condition must evaluate to a compile-time `bool` (integers are not implicitly converted). Standard short-circuiting (`&&`, `||`, `!`) applies, so `requires (N != 0 && 64 / N > 0)` evaluates safely to `false` when `N == 0`.
- When the entire condition is a single concept reference, outer parentheses may be omitted (`requires Readable<T>`).
- Constraints are checked in order: `where` first, then parameter-list concept shorthands left to right, then trailing `requires`. A `false` constraint eliminates the candidate without instantiating its body, allowing other viable overloads to be selected.
- **v1 scope boundaries**: standalone prefix `requires` clauses, alias-template constraints, constraints on non-template declarations, and declaring two otherwise identical-signature overloads distinguished solely by different `requires` clauses are not currently supported.

### `concept` declarations and `requires(T x) { ... }` checks

Use `concept` to name reusable constraints over type or value parameters. A `requires(params) { ... }` expression checks whether expressions are valid and optionally checks their exact result type with `{ expr } -> ExpectedType;`:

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

- Both `template<T> concept Name = ...;` and `concept Name<T> = ...;` are supported.
- `concept` and `requires` are contextual keywords: ordinary functions, variables, or types named `concept` or `requires` remain valid outside constraint positions.
- Concept probes check expression validity and access without executing constructors, methods, or host callbacks.
- For built-in container key concepts (`std::Equatable<T>` and `std::Hashable<K>`), see [Containers](containers.md). For compile-time type queries and transformations (`std::traits`), see [Compile-time type traits](../standard-library/traits.md).

## Variadic parameter packs and fold expressions

Template declarations support trailing **parameter packs** for types (`typename... Ts`, `class... Ts`, `Concept... Ts`, or post-name `<Ts...>`), compile-time values (`int... Ns`), and function parameters (`Ts... args`, `Ts&... refs`):

- **Pack size and expansion**: `sizeof...(Ts)` and `sizeof...(args)` evaluate to the compile-time element count. Patterns followed by `...` expand element by element (for example `forward(args...)`, `array<int>{args...}`, or `Point{xs, ys}...`).
- **Four fold expression forms** (always parenthesized):
  - Unary left fold: `(... op pack)` — e.g. `(... - xs)` for `10, 3, 2` gives `((10 - 3) - 2) == 5`.
  - Unary right fold: `(pack op ...)` — e.g. `(xs - ...)` for `10, 3, 2` gives `(10 - (3 - 2)) == 9`.
  - Binary left fold: `(init op ... op pack)` — e.g. `(20 - ... - xs)` gives `(((20 - 10) - 3) - 2) == 5`.
  - Binary right fold: `(pack op ... op init)` — e.g. `(xs - ... - 20)` gives `(10 - (3 - (2 - 20))) == -11`.
- **Empty packs**: Unary `&&` folds to `true`, unary `||` folds to `false`, binary folds evaluate `init` once, and empty unary arithmetic folds are rejected.
- **Distinction from typed variadics**: A homogeneous typed variadic `int... xs` collects arguments into an `array<int>` (and does not support `xs...` or `sizeof...(xs)`), whereas a template parameter pack `Ts... xs` expands each heterogeneous argument independently.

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

## Generic members and interfaces

A generic type can inherit an interface or a generic base type, and an interface can itself have type parameters:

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

Members of a generic declaration still follow the normal rules for access control, virtual methods, overloads, and static members. Generic static members have independent storage for each concrete type; see [Static members](static-members.md).

## Boundaries for type parameters

A type parameter can be used only with operations that the compiler can establish from its declaration. Add a `where` constraint before calling an interface method or accessing a constrained member; do not rely on undeclared implicit members.

Qualified static access such as `T::member` is checked after substituting the concrete type: that type must supply the matching accessible static field or method. Access, overload and const/reference rules still apply. See [Static members](static-members.md) for self types, aliases and field-default examples.

Nested types, local declarations, access rules and segmented generic arguments are described in [Type scopes](scope.md).

## Method templates and value parameters

`T`, `typename T`, and `class T` declare type parameters. Instance methods, static methods, and nonvirtual interface helpers with bodies can own template parameters. Inner parameters cannot shadow enclosing parameters. Method templates cannot be virtual, override, or final.

```VeroScript
template<typename T>
class Box
{
public:
	template<class U = T>
	U echo(U value)
	{
		return value;
	}
};

template<typename T, int Count = 4>
struct Buffer
{
	T values[Count];
	int capacity() const { return Count; }
};
```

Value parameters accept bool, fixed-width integers, and script or registered host enums. Their type may depend on an earlier type parameter: `template<typename T, T Value>`. Values are immutable compile-time constants. Pure scalar expressions, checked casts, enum members, and evaluable const initializers are supported; qualified [constexpr functions](../language-reference/constexpr.md) can be evaluated; other functions and host callbacks are not executed. Overflow, division by zero, out-of-range values, and mismatched enum identities are errors. Fixed array extents are checked after substitution.

After the first default, all remaining own parameters need defaults. Defaults bind in the declaration context and may refer to enclosing or earlier parameters. Calls apply explicit prefix arguments, infer from argument type structure, then fill defaults. Runtime argument values do not deduce value parameters.

`box.echo<string>("x")` explicitly selects templates; `box.echo("x")` allows inference. `f<>()` considers only templates. Conversion quality is compared first; ordinary candidates win equal conversions. Further ordering uses provable structural specialization, otherwise the call is ambiguous. Type lookup prefers exact own total arity before default completion; multiple default-completable declarations are ambiguous.

`identity<int>`, `box.echo<string>`, and static method references form callables; an explicit `fn(...) -> ...` target signature can assist inference. Dynamic string names never instantiate open method templates. Out-of-class definitions use a template header for each generic owner and for the method, mapping parameters by position without repeating defaults.

See [method_templates.vs](../../../../Scripts/examples/method_templates.vs), [value_template_parameters.vs](../../../../Scripts/examples/value_template_parameters.vs), and [template_methods_main.vs](../../../../Scripts/examples/template_methods_main.vs). These features use Core VM/Mixed/JIT or Core AOT; independent source exporters diagnose unsupported templates before output. Compiled libraries retain open declarations for new consumer arguments without original sources. Reflecting open declarations does not instantiate executable bodies.

<!-- docs-navigation -->

---

[User documentation](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/en-US/index.md)

Language: [en-US](generics.md) · [de-DE](../../de-DE/language-basics/generics.md) · [es-ES](../../es-ES/language-basics/generics.md) · [fr-FR](../../fr-FR/language-basics/generics.md) · [it-IT](../../it-IT/language-basics/generics.md) · [ja-JP](../../ja-JP/language-basics/generics.md) · [ko-KR](../../ko-KR/language-basics/generics.md) · [pt-BR](../../pt-BR/language-basics/generics.md) · [ru-RU](../../ru-RU/language-basics/generics.md) · [zh-CN](../../zh-CN/language-basics/generics.md) · [zh-TW](../../zh-TW/language-basics/generics.md)
