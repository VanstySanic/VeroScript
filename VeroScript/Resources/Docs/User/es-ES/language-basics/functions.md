# Funciones

Una función es una declaración invocable con nombre que tiene una lista de parámetros y un tipo de retorno. Las funciones pueden definirse en ámbito de módulo o como miembros de una estructura, clase o interfaz.

## Declaraciones de función

Una declaración de función contiene un tipo de retorno, un nombre, una lista de parámetros y un cuerpo:

```VeroScript
int add(int left, int right)
{
	return left + right;
}
```

`void` indica que la función no devuelve ningún valor:

```VeroScript
void print_message(string message)
{
	print(message);
}
```

## El punto de entrada `main`

Un punto de entrada de aplicación puede devolver `int` o `void` y puede aceptar como máximo un parámetro `string[]`. Un valor de retorno `int` se convierte en el código de salida del proceso; `void` se trata como `0`. El parámetro de entrada no puede ser una referencia, variádico ni tener valor predeterminado:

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

Solo el módulo de entrada puede proporcionar `main`; un módulo de biblioteca no puede definir un punto de entrada de aplicación.

Cuando `int main` retorna normalmente o alcanza su llave de cierre sin un `return` explícito, el código de resultado es el valor devuelto o `0`. `exit(n)` tiene prioridad sobre el valor de retorno de `main`, y `exit(0)` sigue registrando que el script solicitó explícitamente salir. En las API del motor, un `ExitCode` distinto de cero no significa por sí mismo que el motor haya fallado; un anfitrión debe inspeccionar `bSuccess`, `ExitCode` y `bExitRequested` en conjunto.

Los parámetros y las variables locales en el cuerpo de la función siguen las reglas normales de ámbito de función y de bloque.

## Parámetros y valores de retorno

Los argumentos se emparejan con los parámetros en orden de declaración. Sus tipos deben cumplir las reglas de conversión del lenguaje:

```VeroScript
double average(double total, int count)
{
	return total / count;
}
```

El tipo de una expresión `return` debe ser compatible con el tipo de retorno de la función. Una función `void` puede usar `return` sin expresión para finalizar su ejecución anticipadamente.

## Argumentos predeterminados

Un parámetro puede proporcionar un valor predeterminado. Si el llamador omite ese argumento, se utiliza la expresión predeterminada declarada:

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

Los parámetros predeterminados deben formar una secuencia final en la lista de parámetros. No coloques un parámetro obligatorio después de uno opcional.

## Sobrecarga de funciones

Se pueden declarar varias funciones con el mismo nombre en un mismo ámbito cuando sus listas de parámetros las distinguen:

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

Cuando se llama a una función, el compilador selecciona una sobrecarga usando el nombre, el número de argumentos, los tipos de argumentos y las conversiones disponibles. Si varios candidatos coinciden igual de bien, la compilación falla por ambigüedad de sobrecarga.

## Parámetros por referencia

Los parámetros por referencia permiten que una función modifique un objeto propiedad de su llamador usando `&` al final (`T&`, `const T&`). Los llamadores normalmente pasan los argumentos directamente; el compilador vincula la referencia automáticamente, y puede escribirse `&value` explícitamente para desambiguar sobrecargas:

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

VeroScript no tiene un tipo de puntero de script de propósito general y las referencias no admiten aritmética de punteros. Consulta [Referencias](references.md) para ver el `const` de dos niveles, la desambiguación explícita con `&x` y la clasificación de sobrecargas.

## Deducción del tipo de retorno y tipos de retorno finales

Las funciones libres, los métodos estáticos, los métodos no virtuales y las funciones genéricas pueden deducir su tipo de retorno mediante `auto`, `auto&`, `const auto&` o `decltype(auto)`, o declarar un tipo de retorno final explícito con `auto name(...) -> ReturnType`:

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

- El `auto` ordinario elimina referencias y `const` de nivel superior; `decltype(auto)` conserva el tipo exacto (incluida la condición de referencia) de la expresión de retorno, manteniendo las comprobaciones de tiempo de vida de los retornos por referencia.
- Todas las sentencias `return` alcanzables deben coincidir en exactamente el mismo tipo; los cuerpos vacíos o con `return` sin expresión deducen `void`.
- Las listas entre llaves sin tipo (`return {3, 4};`), `null`/`nullptr` sin tipo destino, `-> auto`, `auto main(...)`, los métodos virtuales/de interfaz y las declaraciones nativas no pueden usar deducción del tipo de retorno.

## Parámetros genéricos abreviados

Las funciones libres ordinarias y los métodos no virtuales pueden usar parámetros `auto`, `auto&` o `const auto&` como abreviatura de parámetros de plantilla:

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

Cada parámetro `auto` introduce un parámetro de plantilla independiente. No se admiten `auto...`, marcadores de posición anidados como `array<auto>`, ni parámetros abreviados `auto` en métodos virtuales, `main` o constructores.

## Parámetros variádicos tipados frente a paquetes de parámetros

Una función puede usar `T... name` para declarar una secuencia homogénea de argumentos con un mismo tipo de elemento:

```VeroScript
void print_all(string... values)
{
	for (string value : values)
	{
		print(value);
	}
}
```

Dentro de la función, un parámetro variádico tipado homogéneo (`T... name`) se comporta como un `array<T>` (por lo que `values...` y `sizeof...(values)` se rechazan sobre él). Debe ser el último parámetro, no puede tener un valor predeterminado y no puede ser una referencia (`T&...` es solo para paquetes de parámetros de plantilla). Para paquetes de parámetros heterogéneos elemento a elemento (`template<typename... Ts> void f(Ts... args)`) y expresiones de plegado, consulta [Genéricos](generics.md).

## Valores de función y lambdas

Las funciones pueden pasarse como valores y las lambdas pueden crear funciones anónimas. Un tipo de función describe su lista de parámetros y su tipo de retorno:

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

`fn` es una escritura abreviada de `function`. Las reglas de captura para valores de función y lambdas, así como las funciones genéricas y funciones miembro, se tratan en referencias dedicadas.

<!-- docs-navigation -->

---

[Documentación de usuario](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../../en-US/language-basics/functions.md) · [de-DE](../../de-DE/language-basics/functions.md) · [es-ES](functions.md) · [fr-FR](../../fr-FR/language-basics/functions.md) · [it-IT](../../it-IT/language-basics/functions.md) · [ja-JP](../../ja-JP/language-basics/functions.md) · [ko-KR](../../ko-KR/language-basics/functions.md) · [pt-BR](../../pt-BR/language-basics/functions.md) · [ru-RU](../../ru-RU/language-basics/functions.md) · [zh-CN](../../zh-CN/language-basics/functions.md) · [zh-TW](../../zh-TW/language-basics/functions.md)
