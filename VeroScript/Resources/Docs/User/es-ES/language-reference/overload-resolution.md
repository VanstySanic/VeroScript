# Resolución de sobrecargas

Cuando varias funciones, métodos u operadores comparten un mismo nombre en un ámbito, el compilador selecciona un candidato invocable según el contexto de la llamada.

## Funciones candidatas

La resolución de sobrecargas recopila primero los candidatos por nombre y forma de llamada, y después comprueba:

- si el número de argumentos coincide;
- si los tipos de los argumentos cumplen las reglas de conversión de parámetros;
- si se cumplen las reglas de enlace por referencia (`T&`, `const T&` y marcadores explícitos opcionales `&x`);
- si los argumentos genéricos de tipo o valor pueden inferirse y se cumplen todas las restricciones `where`, la notación abreviada de conceptos y las cláusulas `requires` finales;
- si los argumentos predeterminados pueden completar las posiciones finales omitidas.

Normalmente, el tipo de retorno no basta para distinguir sobrecargas con el mismo nombre:

```VeroScript
int parse(int value)
{
	return value;
}

string parse(string value)
{
	return value;
}
```

Cuando se proporcionan argumentos, el compilador selecciona el candidato que mejor coincide utilizando sus tipos y las conversiones disponibles. Si ningún candidato coincide o varios coinciden por igual, la compilación informa de un diagnóstico.

Las conversiones implícitas se tienen en cuenta durante la coincidencia de candidatos, incluidas las conversiones numéricas compatibles y los constructores de conversión de un solo valor que no sean `explicit`. Un constructor `explicit` no es candidato para una asignación ordinaria ni para la conversión de argumentos; solicítelo mediante construcción directa o `cast<T>`. El compilador no encadena varias conversiones definidas por el usuario.

## Parámetros por referencia

Las llamadas ordinarias enlazan automáticamente los parámetros por referencia; un argumento explícito `&x` requiere un parámetro por referencia y rechaza parámetros por valor o temporales:

```VeroScript
void update(int& value)
{
	value = value + 1;
}

void update(const int& value)
{
	print(value);
}

int number = 1;
update(number); // selects int& (writable lvalue prefers T& over const T&)
```

Cuando hay varias sobrecargas viables, se comparan por pares mediante dominancia de Pareto: un candidato gana si no es peor en ningún parámetro y es estrictamente mejor en al menos uno:

- **Un único parámetro del mismo tipo prefiere por valor**: Cuando `f(T)` y `f(T&)` (o `f(const T&)`) tienen coincidencias igualmente exactas en un único parámetro, `f(x)` selecciona `f(T)` por valor (y un temporal prefiere igualmente `f(T)` frente a `f(const T&)`); escriba `f(&x)` para seleccionar `f(T&)`. Cuando solo `f(T&)` y `f(const T&)` son viables, un lvalue mutable prefiere `f(T&)` y un lvalue de solo lectura prefiere `f(const T&)`. Ambos vencen a las conversiones numéricas implícitas (por ejemplo, `f(int&)` vence a `f(double)` para una variable `int` `a`; escriba `f(cast<double>(a))` para seleccionar `f(double)`).
- **Ambigüedad real con varios parámetros**: Cuando distintos parámetros favorecen a distintos candidatos (por ejemplo `f(int, int&)` frente a `f(int&, int)` llamados como `f(a, b)`), ningún candidato domina en todos los parámetros y la llamada se rechaza como genuinamente ambigua; desambigüe con `f(a, &b)` o `f(&a, b)`.
- **`&x` en el punto de llamada no se aplica a operadores**: `&x` explícito es un marcador de argumento de llamada solo para funciones, métodos y constructores, nunca para expresiones de operadores (`a + b`, `a[i]`).

## Sobrecargas genéricas

Un candidato genérico solo es viable cuando sus argumentos de tipo pueden determinarse, sus restricciones se cumplen y sus parámetros pueden aceptar los argumentos:

```VeroScript
T identity<T>(T value)
{
	return value;
}

int number = identity(42);
string text = identity<string>("text");
```

Proporcione argumentos de tipo explícitos o ajuste los parámetros cuando la inferencia sea ambigua.

## Sobrecargas de operadores

Las sobrecargas de operadores siguen las mismas reglas de coincidencia de candidatos por Pareto (incluida la preferencia por valor de un solo operando frente a la ambigüedad real de varios operandos cuando los operandos favorecen a candidatos distintos), sin el marcador `&x` en el punto de llamada. Un operador miembro incluye el objeto actual implícito, mientras que un operador no miembro utiliza operandos explícitos; sus tipos de parámetro y retorno deben cumplir las reglas de implementación del operador. Consulte [Operadores](../language-basics/operators.md) para las declaraciones.

<!-- docs-navigation -->

---

[Documentación de usuario](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../../en-US/language-reference/overload-resolution.md) · [de-DE](../../de-DE/language-reference/overload-resolution.md) · [es-ES](overload-resolution.md) · [fr-FR](../../fr-FR/language-reference/overload-resolution.md) · [it-IT](../../it-IT/language-reference/overload-resolution.md) · [ja-JP](../../ja-JP/language-reference/overload-resolution.md) · [ko-KR](../../ko-KR/language-reference/overload-resolution.md) · [pt-BR](../../pt-BR/language-reference/overload-resolution.md) · [ru-RU](../../ru-RU/language-reference/overload-resolution.md) · [zh-CN](../../zh-CN/language-reference/overload-resolution.md) · [zh-TW](../../zh-TW/language-reference/overload-resolution.md)
