# Constants

A constant is a variable or member that cannot be modified through its declared name. VeroScript uses `const` for constants.

`const` provides read-only access; it does not require compile-time initialization. Use [constexpr](../language-reference/constexpr.md) when a supported scalar value must be known during compilation.

## Constant variables

`const` can be used for local and module-level variables. A constant must be initialized at its declaration:

```VeroScript
const int max_count = 100;

int main()
{
	const string product_name = "VeroScript";
	print(product_name);
}
```

After initialization, a constant cannot be assigned through that name:

```VeroScript
const int limit = 10;
// limit = 20; // Compile error.
```

The constant still has the type written in its declaration. `const` does not convert the value or change its scope.

## Constant members

A struct or class can declare a constant field:

```VeroScript
class Settings
{
public:
	const int version = 1;
};
```

A non-static field (with or without a declaration default initializer) can be initialized or overridden in the constructor initializer list:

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

The list can name only direct instance fields. Direct base entries in the constructor initializer list run first; field entries in that list then run in field declaration order, before the constructor body. When a constructor initializer list explicitly initializes a field that also has a declaration default (using `x(expr)`, `x{expr}`, `x()`, or `x{}`), the declaration default is skipped (evaluated 0 times); omitted fields still use their declaration defaults. A field cannot appear in the same initializer list twice. Assignment in the constructor body remains ordinary assignment and therefore cannot modify a `const` field.

## Two-level `const` and wrapper permissions

For value types (scalars and structs), prefix `const T` and postfix `T const` are equivalent. For class handles (`class C`) and shared wrappers (`shared<T>` / `handle<T>`), outer `const` and inner `const` control distinct permissions:

| Declaration | Can rebind slot/wrapper? | Can mutate target object/payload? | Notes |
| --- | --- | --- | --- |
| `C` | Yes | Yes | Mutable handle slot and mutable object. |
| `const C` | Yes | No | Handle slot can be rebound; target object is read-only. |
| `C const` | No | Yes | Handle slot is fixed; target object remains mutable. |
| `const C const` | No | No | Both handle slot and target object are read-only. |
| `const shared<int>` | No | No | Wrapper slot is read-only; the integer payload cannot be mutated through this path. |
| `const shared<C>` (or `const handle<C>`) | No | Yes | Wrapper slot cannot be rebound to another payload, while the mutable `C` object inside remains writable. |
| `shared<const C>` (or `handle<const C>`) | Yes | No | Wrapper slot can be rebound, while the referenced `C` object is read-only. |
| `const shared<const C>` | No | No | Both wrapper slot and referenced `C` object are read-only. |

Wrapper types do not implicitly forward field access; access fields via `.value.field` or `.get().field` (methods forward as documented).

## `const` member functions

A member function can use `const` after its parameter list to indicate that it cannot modify the current object's mutable state:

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

Const member functions are appropriate for queries. Whether a member function can be called depends on the object's constness and the function's `const` qualifier.

### The `mutable` exception

A non-static instance field may be marked `mutable` when it represents implementation state that a `const` query is allowed to refresh, most commonly a cache:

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

This exception applies only to the marked field. It does not make a const object generally writable or make concurrent access safe. A mutable field cannot also be `const`, `static`, or a reference field.

<!-- docs-navigation -->

---

[User documentation](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/en-US/index.md)

Language: [en-US](constants.md) · [de-DE](../../de-DE/language-basics/constants.md) · [es-ES](../../es-ES/language-basics/constants.md) · [fr-FR](../../fr-FR/language-basics/constants.md) · [it-IT](../../it-IT/language-basics/constants.md) · [ja-JP](../../ja-JP/language-basics/constants.md) · [ko-KR](../../ko-KR/language-basics/constants.md) · [pt-BR](../../pt-BR/language-basics/constants.md) · [ru-RU](../../ru-RU/language-basics/constants.md) · [zh-CN](../../zh-CN/language-basics/constants.md) · [zh-TW](../../zh-TW/language-basics/constants.md)
