# Functions

A function is a named callable declaration with a parameter list and a return type. Functions can be defined at module scope or as members of a struct, class, or interface.

## Function declarations

A function declaration contains a return type, a name, a parameter list, and a body:

```VeroScript
int add(int left, int right)
{
	return left + right;
}
```

`void` indicates that the function does not return a value:

```VeroScript
void print_message(string message)
{
	print(message);
}
```

## The `main` entry point

An application entry point may return `int` or `void` and may take at most one `string[]` parameter. An `int` return value becomes the process exit code; `void` is treated as `0`. The entry parameter cannot be a reference, variadic, or defaulted parameter:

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

Only the entry module may provide `main`; a library module cannot define an application entry point.

When `int main` returns normally, or reaches its closing brace without an explicit return, the result code is the returned value or `0`. `exit(n)` takes precedence over the `main` return value, and `exit(0)` still records that the script explicitly requested an exit. For engine APIs, a non-zero `ExitCode` does not by itself mean that the engine failed; a host should inspect `bSuccess`, `ExitCode`, and `bExitRequested` together.

Parameters and local variables in the function body follow the normal function and block-scope rules.

## Parameters and return values

Arguments are matched to parameters in declaration order. Their types must satisfy the language's conversion rules:

```VeroScript
double average(double total, int count)
{
	return total / count;
}
```

The type of a `return` expression must be compatible with the function's return type. A `void` function can use `return` without an expression to end execution early.

## Default arguments

A parameter can provide a default value. If the caller omits that argument, the declared default expression is used:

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

Default parameters should form a trailing sequence in the parameter list. Do not place a required parameter after an optional one.

## Function overloading

Multiple functions with the same name can be declared in one scope when their parameter lists distinguish them:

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

When a function is called, the compiler selects an overload using the name, argument count, argument types, and available conversions. If multiple candidates match equally well, compilation fails with an overload ambiguity.

## Reference parameters

Reference parameters allow a function to modify an object owned by its caller using trailing `&` (`T&`, `const T&`). Callers normally pass arguments directly; the compiler binds the reference automatically, and `&value` may be written explicitly to disambiguate overloads:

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

VeroScript has no general-purpose script pointer type, and references do not support pointer arithmetic. See [References](references.md) for two-level `const`, explicit `&x` disambiguation, and overload ranking.

## Return type deduction and trailing return types

Free functions, static methods, non-virtual methods, and generic functions can deduce their return type with `auto`, `auto&`, `const auto&`, or `decltype(auto)`, or declare an explicit trailing return type with `auto name(...) -> ReturnType`:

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

- Ordinary `auto` strips references and top-level `const`; `decltype(auto)` preserves the exact type (including reference-ness) of the return expression while still enforcing reference-return lifetime checks.
- All reachable `return` statements must agree on the exact same type; empty or bare-`return` bodies deduce `void`.
- Bare braced lists (`return {3, 4};`), bare `null`/`nullptr`, `-> auto`, `auto main(...)`, virtual/interface methods, and native declarations cannot use return-type deduction.

## Abbreviated generic parameters

Ordinary free functions and non-virtual methods may use `auto`, `auto&`, or `const auto&` parameters as shorthand for template parameters:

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

Each `auto` parameter introduces an independent template parameter. `auto...`, nested placeholders such as `array<auto>`, and abbreviated `auto` parameters on virtual methods, `main`, or constructors are not supported.

## Typed variadic parameters vs. parameter packs

A function can use `T... name` to declare a homogeneous sequence of arguments with one element type:

```VeroScript
void print_all(string... values)
{
	for (string value : values)
	{
		print(value);
	}
}
```

Inside the function, a homogeneous typed variadic parameter (`T... name`) behaves as an `array<T>` (so `values...` and `sizeof...(values)` are rejected on it). It must be the last parameter, cannot have a default value, and cannot be a reference (`T&...` is only for template parameter packs). For heterogeneous element-by-element parameter packs (`template<typename... Ts> void f(Ts... args)`) and fold expressions, see [Generics](generics.md).

## Function values and lambdas

Functions can be passed as values, and lambdas can create anonymous functions. A function type describes its parameter list and return type:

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

`fn` is a shorthand spelling for `function`. Capture rules for function values and lambdas, as well as generic functions and member functions, are covered in dedicated references.

<!-- docs-navigation -->

---

[User documentation](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/en-US/index.md)

Language: [en-US](functions.md) · [de-DE](../../de-DE/language-basics/functions.md) · [es-ES](../../es-ES/language-basics/functions.md) · [fr-FR](../../fr-FR/language-basics/functions.md) · [it-IT](../../it-IT/language-basics/functions.md) · [ja-JP](../../ja-JP/language-basics/functions.md) · [ko-KR](../../ko-KR/language-basics/functions.md) · [pt-BR](../../pt-BR/language-basics/functions.md) · [ru-RU](../../ru-RU/language-basics/functions.md) · [zh-CN](../../zh-CN/language-basics/functions.md) · [zh-TW](../../zh-TW/language-basics/functions.md)
