# References and reference semantics

A reference aliases an existing storage location or handle slot. It does not create an independent object and does not own the object it aliases. VeroScript references are used for parameters, local aliases, range iteration, element access, reference returns, and lambda reference captures. They are not general-purpose script pointers and do not support pointer arithmetic.

## Reference parameters

Declare reference parameters with a trailing `&`. Callers normally pass arguments directly without a prefix; the compiler binds the reference automatically when the selected parameter is a reference:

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

### Explicit `&x` disambiguation

You may write `&expression` at a call site to state explicitly that the argument must bind to a reference parameter:

- `&x` rejects by-value parameters and temporaries without backing storage (and applies only to call arguments, not operator expressions).
- When both a by-value overload `f(T)` and a reference overload `f(T&)` exist for the same exact type, `f(x)` prefers by-value `f(T)` (without modifying `x`), while `f(&x)` selects the reference overload `f(T&)` unambiguously.
- `f(x)` and `f(&x)` bind to the same underlying slot and select the same template instantiation when they resolve to the same declaration.

Because ordinary calls such as `increment(value)` bind `int&` automatically, callers should be aware that a function taking `T&` can write back to the caller's variable. When an overload set has both `f(int&)` and `f(double)`, passing an `int` variable `f(a)` prefers the exact `int&` match over a numeric conversion to `double`; write `f(cast<double>(a))` to force the by-value overload without modifying `a`.

## Read-only references and two-level `const`

For value types such as scalars and structs, `const T&` (and `T const&`) is a read-only reference. It can bind to a `const` variable, a mutable variable, or a temporary/converted value (creating a call-scoped temporary slot):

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

For class handles (`class C`), `const` applies independently to the target object and the handle slot:

| Parameter type | Can mutate object fields? | Can rebind caller's handle slot? |
| --- | --- | --- |
| `C&` | Yes | Yes |
| `C const&` | Yes | No |
| `const C&` | No | Yes |
| `const C const&` | No | No |

When a mutable handle `C` is passed to `const C const&`, the compiler converts the handle once into a call-scoped read-only temporary slot rather than directly borrowing the caller's mutable handle slot (consistent with local `const C const&` initialization). Mutations to the original object through another mutable handle are still visible, while rebinding the caller's original `C` variable does not retarget the parameter during the call. Passing a `const C` variable directly borrows the original slot.

A mutable reference cannot bind to a const object or a const reference return. Prefer `const T&` (or `const C const&`) when a function only needs to inspect an object.

### Migration from 0.6.1 `ref` syntax

The `ref` keyword and `ref x` call marker were removed in 0.7.1. Update declarations and calls as follows:

| 0.6.1 syntax | 0.7.1 replacement | Notes |
| --- | --- | --- |
| `ref T` (value type or class) | `T&` | Mutable slot reference. |
| `const ref T` (scalar / struct) | `const T&` | Read-only value reference. |
| `const ref C` (class handle) | `C const&` | **Careful:** in 0.6.1 `const ref C` fixed the handle slot while keeping the `C` object mutable. Use `const C const&` only if you want both object and slot read-only. |
| `f(ref x)` | `f(x)` or `f(&x)` | Auto-binding `f(x)` is the default; use `f(&x)` when explicit disambiguation is desired. |
| `catch (ref E e)` | `catch (E& e)` | Reference exception binding. |

## Local reference aliases

A local variable can be declared as an alias to an existing object:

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

Both `alias` and `view` refer to `value`'s storage. A reference variable does not become an independent object and does not copy its target.

## References in range iteration

A normal range variable receives an element value. For value types such as structs, modifying the loop variable does not write back to the original container:

```VeroScript
for (Point point : points)
{
	point.x = 0;
}
```

Use `T&` to make the loop variable an alias to the original element:

```VeroScript
for (Point& point : points)
{
	point.x = 0;
}
```

Arrays, fixed-size native arrays, deques, and map values support reference range iteration. Use `const T&` for a read-only collection.

When map iteration needs both key and value, use `pair<K, V>&`; when only the value is needed, iterate over `V&`:

```VeroScript
for (pair<string, int>& entry : counts)
{
	entry.second += 1;
}
```

## Element references

An array or map element can be passed directly as a reference argument:

```VeroScript
void bump(int& value)
{
	value += 1;
}

bump(values[0]);
bump(counts["total"]);
```

An element reference does not copy the element, so changes made through it remain in the original container after the call. Nested fields and element paths can also produce references as long as every object in the path remains valid.

## Reference returns

A function can return a mutable or read-only reference. A reference-returning expression remains an assignable lvalue and can be incremented or bound to another reference:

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

A reference return must point to storage that remains valid. It may return a global, a container element, an object field, or an existing reference; it cannot return an ordinary function-local variable whose stack storage ends with the function. A mutable reference cannot bind to a const reference return.

A class-handle variable can also be rebound through a reference return: the reference points to the handle slot rather than copying a new object. This is different from the shared-identity behavior of the class itself and should be documented explicitly in an API.

## References and function types

Reference direction is part of a function type. Function values and lambdas can use `int&` or `const int&`; calls bind reference arguments automatically (or accept explicit `&value` for disambiguation):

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

## Overload ranking with references

When multiple overloads are viable, the compiler compares arguments pairwise using Pareto dominance: a candidate wins if it is no worse on every parameter and strictly better on at least one parameter.

- **Same-type single parameter**: When `f(T)` and `f(T&)` (or `f(const T&)`) have equally exact type matches on a single argument `x`, `f(x)` prefers by-value `f(T)` (and a temporary likewise prefers `f(T)` over `f(const T&)`); pass `f(&x)` to select `f(T&)` and write back to `x`. When only `f(T&)` and `f(const T&)` exist, a mutable lvalue prefers `f(T&)` and a read-only lvalue prefers `f(const T&)`. An exact `T&` match still beats an implicit numeric conversion (for example `f(int&)` beats `f(double)` for an `int` variable).
- **Multi-parameter true ambiguity**: When different parameters favor different candidates (for example `f(int, int&)` vs `f(int&, int)` called as `f(a, b)`), neither candidate dominates and the call is genuinely ambiguous. Use `f(a, &b)` or `f(&a, b)` to select the intended overload.
- **Operator expressions**: Explicit `&x` is a call-argument marker only and is never used in operator expressions (`a + b`, `a[i]`).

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

## Restrictions and lifetime

- Mutable reference parameters cannot have defaults. Read-only reference parameters may use supported literal defaults, which bind caller-owned temporaries. Reference parameters cannot be variadic.
- References do not own objects, support pointer arithmetic, or automatically extend the lifetime of ordinary objects.
- `T&`, `T const&`, `const T&`, and `const T const&` affect function types, overloads, and binding checks.
- A temporary bound to a read-only reference lives for the full enclosing call; returning or capturing a reference to a temporary is rejected.
- An ordinary reference must be used while its target storage remains valid.
- Lambda reference captures use managed shared reference cells, so a closure can safely outlive the function that created it; see [Lambdas and function values](lambdas.md).

Runnable reference examples are listed in the [Examples index](../examples.md).

A container-element reference borrows the original container and entry. Rebinding the container variable does not retarget it. In-place assignment, tail append and unrelated map insertion preserve the target; an expired entry or a position occupied by another element produces an invalid-reference diagnostic. Managed reference returns and lambda captures retain their existing lifetime rules.

<!-- docs-navigation -->

---

[User documentation](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/en-US/index.md)

Language: [en-US](references.md) · [de-DE](../../de-DE/language-basics/references.md) · [es-ES](../../es-ES/language-basics/references.md) · [fr-FR](../../fr-FR/language-basics/references.md) · [it-IT](../../it-IT/language-basics/references.md) · [ja-JP](../../ja-JP/language-basics/references.md) · [ko-KR](../../ko-KR/language-basics/references.md) · [pt-BR](../../pt-BR/language-basics/references.md) · [ru-RU](../../ru-RU/language-basics/references.md) · [zh-CN](../../zh-CN/language-basics/references.md) · [zh-TW](../../zh-TW/language-basics/references.md)
