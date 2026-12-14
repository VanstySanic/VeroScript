# Flujo de control

Las sentencias de flujo de control determinan el orden en que se ejecutan las sentencias. VeroScript admite condiciones, bucles, `switch`, saltos y retornos de función.

## `if`

`if` selecciona un bloque en función de una condición. `else if` y `else` son opcionales:

```VeroScript
if (score >= 60)
{
	print("pass");
}
else if (score >= 0)
{
	print("fail");
}
else
{
	print("invalid score");
}
```

La condición debe ser una expresión que pueda evaluarse según las reglas booleanas del lenguaje. Se recomiendan llaves incluso para una sola sentencia porque hacen explícito el límite de la rama.

### Inicialización en condiciones (`if` / `switch` / `if constexpr`)

`if`, `switch` e `if constexpr` admiten una sentencia de inicialización opcional antes de la condición, separada por `;`:

```VeroScript
int compute(int x)
{
	if (int doubled = x * 2; doubled > 5)
	{
		return doubled;
	}
	else
	{
		return doubled + 1;
	}
}

int main()
{
	assert(compute(3) == 6);
	switch (int code = 2; code)
	{
	case 2:
		{
			assert(code == 2);
			break;
		}
	default:
		{
			assert(false);
			break;
		}
	}
	if constexpr (constexpr int n = 3; n > 0)
	{
		assert(n == 3);
	}
	return 0;
}
```

El ámbito del inicializador abarca la condición y todas las ramas (`else if`/`else` o el cuerpo del `switch`) y finaliza inmediatamente después de la sentencia. Se permiten declaraciones (incluidos `auto`, referencias, grupos del mismo tipo y enlaces estructurados) y asignaciones; `if constexpr (init; cond)` requiere un inicializador `constexpr` en tiempo de compilación y una condición constante. Se rechazan los inicializadores vacíos, las condiciones vacías y los puntos y coma adicionales.

## `while`

`while` comprueba su condición antes de cada iteración:

```VeroScript
int count = 3;
while (count > 0)
{
	print(count);
	count -= 1;
}
```

Si la condición es falsa inicialmente, el cuerpo del bucle no se ejecuta.

## `do ... while`

`do` ejecuta su cuerpo una vez antes de comprobar la condición. El punto y coma final es obligatorio:

```VeroScript
int count = 0;
do
{
	count += 1;
}
while (count < 3);
```

La condición debe ser `bool`. Un `continue` en el cuerpo pasa a la comprobación de la condición, mientras que un `break` sale del bucle.

## `for`

Una sentencia `for` tradicional contiene un inicializador, una condición y una expresión de iteración:

```VeroScript
for (int i = 0; i < 10; ++i)
{
	print(i);
}
```

Una variable declarada en el inicializador tiene ámbito limitado a la sentencia `for`. La condición y la expresión de iteración pueden omitirse, pero el bucle debe seguir teniendo una condición de terminación clara.

Las cláusulas de inicialización e iteración pueden contener cada una lista de expresiones separadas por comas, evaluadas de izquierda a derecha. Esta es una característica propia de las cláusulas de `for`; VeroScript no proporciona un operador coma general. El inicializador también puede usar un grupo de declaración del mismo tipo como `int index = 0, end = 3`; sus nombres se vuelven visibles de izquierda a derecha y tienen ámbito limitado a la sentencia `for`.

## Bucles basados en rango

Los bucles basados en rango usan `:` para iterar sobre un arreglo o contenedor:

```VeroScript
array<int> values = array<int>{1, 2, 3};
for (int value : values)
{
	print(value);
}
```

Usa una variable de bucle por referencia para modificar elementos en su sitio:

```VeroScript
for (int& value : values)
{
	value += 1;
}
```

Los contenedores de mapa también admiten formas de bucle clave/valor; consulta la referencia de contenedores para conocer las formas exactas.

## `break` y `continue`

`break` sale del bucle o `switch` más cercano que lo envuelve. `continue` omite el resto de la iteración actual y apunta al bucle envolvente más cercano; un `switch` no es un destino válido de `continue`:

```VeroScript
for (int value : values)
{
	if (value < 0)
	{
		continue;
	}
	if (value == 100)
	{
		break;
	}
	print(value);
}
```

## `switch`

`switch` selecciona un `case` en función de una expresión. La implementación actual acepta enteros, enumeraciones, cadenas y cadenas anchas como valores de `switch`:

```VeroScript
switch (state)
{
case 0:
	{
		print("off");
		break;
	}
case 1:
	{
		print("on");
		break;
	}
default:
	{
		print("unknown");
		break;
	}
}
```

VeroScript no permite la continuación implícita (fallthrough) sin marcar. Usa `fallthrough` explícitamente cuando la ejecución deba continuar en el siguiente `case`:

```VeroScript
switch (value)
{
case 1:
	{
		print("one");
	}
	fallthrough;
case 2:
	{
		print("one or two");
		break;
	}
default:
	{
		break;
	}
}
```

`fallthrough;` debe ser la última sentencia directa de su `case`. Cuando agrupes el contenido de una rama con llaves, colócalo después de ese bloque, fuera de bloques anidados, condiciones o bucles.

<a id="exceptions"></a>

## Excepciones

VeroScript separa las excepciones de script de los fallos del motor y del entorno de ejecución. `throw expression;` lanza cualquier valor de script distinto de `void`. Una sentencia `try` debe estar dentro de una función y contener al menos una cláusula `catch` o `finally`:

```VeroScript
int main()
{
	try
	{
		throw "failed";
	}
	catch (const string& message)
	{
		print(message);
	}
	finally
	{
		print("cleanup");
	}
	return 0;
}
```

Las cláusulas `catch` se comprueban en el orden del código fuente. Un manejador tipado puede escribirse como `catch (Type name)`, `catch (const Type& name)` o `catch (Type& name)`. El nombre del enlace puede omitirse, como en `catch (Type)`. `catch (...)` acepta cualquier excepción de script, no tiene enlace y debe ser la última cláusula `catch`. Un manejador tipado coincide con el tipo del valor lanzado; los manejadores de clase e interfaz también aceptan un objeto derivado o implementador asignable. No se realizan conversiones numéricas para hacer coincidir un `catch`.

Un enlace por valor es una copia. Un enlace por referencia observa el valor original, por lo que modificar una referencia escribible afecta al valor que puede propagarse. Un `throw;` sin expresión solo es válido dentro de un manejador `catch` y vuelve a lanzar el objeto de excepción original, no una copia por valor modificada. Un valor lanzado se propaga a través de las llamadas hasta encontrar un manejador coincidente.

`finally` puede seguir a los manejadores o aparecer sin un `catch`. Se ejecuta cuando el control abandona el bloque protegido `try` o `catch`, lo que incluye la finalización normal, `return`, saltos de bucle, propagación de excepciones de script y propagación de fallos del entorno de ejecución. Las transferencias no locales fuera de `finally`, como `return`, `goto` o un `break`/`continue` dirigido a un bucle exterior, son rechazadas por el compilador.

Los bucles y bloques `try`/`catch` anidados dentro de `finally` están permitidos. Una excepción capturada allí deja intacto el retorno o la excepción exterior pendiente. Una excepción de script no capturada que salga de `finally` reemplaza esa transferencia pendiente y se propaga a un manejador envolvente. Estas reglas también se aplican cuando la limpieza invoca un destructor que vuelve a llamar a código de script.

Los fallos del motor o del entorno de ejecución no son valores de script y no pueden ser absorbidos por `catch (...)`. Un `assert` fallido es uno de estos errores de tiempo de ejecución; `finally` sigue ejecutándose mientras el fallo se propaga.

## `goto` y etiquetas

Una etiqueta consta de un nombre seguido de dos puntos. `goto` salta a esa etiqueta:

```VeroScript
int main()
{
	goto done;

	print("not reached");

	done:
	print("done");
}
```

Reserva `goto` para el flujo de control local que realmente se beneficie de él; los saltos excesivos hacen que una función sea más difícil de analizar.

## `return`

`return` finaliza la función actual. Una función que no es `void` debe devolver un valor compatible con su tipo declarado en todas las rutas alcanzables de salida normal; el compilador analiza uniformemente ramas, bucles, `switch` (`break` y `fallthrough;` explícito), etiquetas `goto` y `try`/`catch`/`finally` en tiempo de compilación. `int main()` devuelve implícitamente `0` si su salida normal es alcanzable sin un `return` explícito. Una función `void` puede retornar sin expresión:

```VeroScript
int square(int value)
{
	return value * value;
}

void log_done()
{
	print("done");
	return;
}
```

<!-- docs-navigation -->

---

[Documentación de usuario](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../../en-US/language-basics/control-flow.md) · [de-DE](../../de-DE/language-basics/control-flow.md) · [es-ES](control-flow.md) · [fr-FR](../../fr-FR/language-basics/control-flow.md) · [it-IT](../../it-IT/language-basics/control-flow.md) · [ja-JP](../../ja-JP/language-basics/control-flow.md) · [ko-KR](../../ko-KR/language-basics/control-flow.md) · [pt-BR](../../pt-BR/language-basics/control-flow.md) · [ru-RU](../../ru-RU/language-basics/control-flow.md) · [zh-CN](../../zh-CN/language-basics/control-flow.md) · [zh-TW](../../zh-TW/language-basics/control-flow.md)
