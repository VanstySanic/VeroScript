# Compile-time type traits — `std::traits`

Module file: `traits.vs`

`std::traits` (and root-qualified `::std::traits`) provides 21 compile-time type queries and type transformations. Import `traits.vs` directly or import `core.vs` to access the same declarations. Visibility follows ordinary module rules: a dependency's private import of `traits.vs` is not re-exported to callers, and namespace qualification alone does not replace an import.

`std::traits` is completely independent of `std::i18n`: both namespaces can be imported and used together without affecting each other's state or lookup.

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

## Queries and transformations (21 entries)

All boolean queries are zero-argument compile-time calls (`std::traits::query<...>()`) that evaluate to a `bool` constant without executing constructors, conversions, or callbacks. Type transformations use the `*_t<T>` suffix. There are no `_v` variable templates, `::value` wrapper classes, or user specializations.

| Entry | Semantics |
| --- | --- |
| `is_same<A, B>()` | Compares normalized types after expanding aliases, preserving references, two-level `const` qualifiers, enum identity, and closed generic arguments. |
| `is_reference<T>()` | `true` only when `T` itself is a reference type. |
| `is_integral<T>()` | `true` for Core signed and unsigned integer types (including `char`); excludes `bool`, enums, and user structs. |
| `is_floating_point<T>()` | `true` for `float` and `double`. |
| `is_arithmetic<T>()` | Union of `is_integral<T>()` and `is_floating_point<T>()`. |
| `is_class<T>()` | `true` for script classes and host types registered as classes (including bare class handles); excludes interfaces. |
| `is_struct<T>()` | `true` for script structs and host types registered as structs. |
| `is_enum<T>()` | `true` for script and host enums. |
| `is_interface<T>()` | `true` for script and host interfaces. |
| `is_shared<T>()` | `true` for standard `std::shared<U>` / `std::handle<U>` wrappers (`shared` and `handle` are the same wrapper type). Does not match bare class handles, `weak<U>`, or user types with the same name. No `is_handle` alias exists. |
| `is_weak<T>()` | `true` for standard `std::weak<U>` wrappers. |
| `is_const<T>()` | For non-reference types, matches slot `const`; always `false` for reference types. |
| `is_slot_const<T>()` | `true` when the direct storage slot is `const` (looks through one reference layer; does not look inside wrapper payloads). |
| `is_object_const<T>()` | `true` when a class or interface handle targets a `const` object (looks through one reference layer; does not look inside wrapper payloads; `false` for non-class, non-interface types). |
| `remove_reference_t<T>` | Strips one reference layer (`T&` → `T`). |
| `remove_const_t<T>` | Strips outer storage-slot `const` on non-reference types (`const C const` → `const C`). Leaves references and inner object/payload `const` unchanged. |
| `add_const_t<T>` | Adds outer storage-slot `const` on non-reference types (`C` → `C const`). Leaves references unchanged. |
| `remove_cvref_t<T>` | Strips one reference layer and then strips outer storage-slot `const` (`const C const&` → `const C`). |
| `is_convertible<From, To>()` | Checks ordinary implicit argument conversion from `From` to `To`. `is_convertible<void, void>()` is `true`; single-sided `void` is `false`. |
| `is_constructible<T, Args...>()` | Checks direct parenthesized initialization `T(args...)` (`Args...` may be empty to test `T()`). `void` is not constructible. |
| `is_copy_constructible<T>()` | Checks by-value copy from a `const` same-type source slot (handle copy for classes; `false` for `void`). |

Numeric, declaration-kind, and wrapper queries ignore top-level `const`, do not strip references, and do not unwrap wrapper payloads.

## `const` qualification matrix

For a class `C`, bare handles separate object `const` (left of `C`) from slot `const` (right of `C`):

| Queried type | `is_const` | `is_slot_const` | `is_object_const` |
| --- | --- | --- | --- |
| `C` | `false` | `false` | `false` |
| `const C` | `false` | `false` | `true` |
| `C const` | `true` | `true` | `false` |
| `const C const` | `true` | `true` | `true` |
| `C&` | `false` | `false` | `false` |
| `const C&` | `false` | `false` | `true` |
| `C const&` | `false` | `true` | `false` |
| `const C const&` | `false` | `true` | `true` |

For wrapper types such as `const shared<C>`, outer `const` makes only the wrapper slot `const`; `shared<const C>` requires querying the payload type directly to observe the inner object `const`. For ordinary value types (scalars and structs), prefix `const T` and postfix `T const` are equivalent.

## Restricted reference operands and usage rules

- **Reference operands**: Only after name resolution confirms a `std::traits` entry may its type-argument position accept reference types such as `int&` or `decltype((x))`. General templates, containers (`array<T>`), fields, and ordinary aliases remain subject to normal reference restrictions.
- **Nested traits**: A reference-preserving transformation result (such as `remove_const_t<const int&>`) may be passed directly to an outer `std::traits` query (for example `std::traits::is_reference<std::traits::remove_const_t<const int&>>()` is `true`), but cannot be used where references are forbidden (such as `array<std::traits::remove_const_t<const int&>>`).
- **Compile-time evaluation**: Queries work in `if constexpr`, `concept`, `requires`, `constexpr` constants, explicit-template lambdas, and fold expressions. Querying `double` or `int&` inspects only the type and does not read runtime values or relax `constexpr` value rules.
- **Capability checks**: `is_convertible`, `is_constructible`, and `is_copy_constructible` evaluate accessibility as an unprivileged caller; deleted, private, ambiguous, or constraint-failing candidates return `false` without executing any constructor or conversion. An `explicit` single-argument constructor satisfies `is_constructible` while returning `false` for `is_convertible`.

<!-- docs-navigation -->

---

[User documentation](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/en-US/index.md)

Language: [en-US](traits.md) · [de-DE](../../de-DE/standard-library/traits.md) · [es-ES](../../es-ES/standard-library/traits.md) · [fr-FR](../../fr-FR/standard-library/traits.md) · [it-IT](../../it-IT/standard-library/traits.md) · [ja-JP](../../ja-JP/standard-library/traits.md) · [ko-KR](../../ko-KR/standard-library/traits.md) · [pt-BR](../../pt-BR/standard-library/traits.md) · [ru-RU](../../ru-RU/standard-library/traits.md) · [zh-CN](../../zh-CN/standard-library/traits.md) · [zh-TW](../../zh-TW/standard-library/traits.md)
