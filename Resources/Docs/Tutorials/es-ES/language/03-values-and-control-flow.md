# 03: Valores, condiciones y bucles

Este tutorial combina variables, tipos estáticos, ramificación y repetición en una pequeña calculadora de puntuaciones. El objetivo es aprender a dividir un problema en estado, decisiones y acciones repetidas.

## Paso 1: preparar el estado

```VeroScript
int main()
{
	int total = 0;
	int count = 5;

	for (int i = 1; i <= count; i = i + 1)
	{
		total = total + i;
	}

	print("total={}", total);
	return 0;
}
```

Tanto `total` como `count` son `int`. `i` solo existe dentro del bucle `for`; un ámbito local evita que el estado temporal se filtre a código no relacionado.

## Paso 2: añadir una decisión

```VeroScript
int main()
{
	int total = 0;
	int count = 5;

	for (int i = 1; i <= count; i = i + 1)
	{
		total = total + i;
	}

	if (total >= 15)
	{
		print("pass: {}", total);
	}
	else
	{
		print("retry: {}", total);
	}
	return 0;
}
```

La condición de `if` debe producir un resultado booleano. Las comparaciones producen `bool`; usa comparaciones explícitas en lugar de confiar en que un entero se trate como condición.

## Paso 3: mover los datos a un array

```VeroScript
int main()
{
	int scores[4] = {72, 88, 91, 65};
	int total = 0;

	for (int i = 0; i < len(scores); i = i + 1)
	{
		total = total + scores[i];
	}

	double average = to_double(total) / len(scores);
	print("average={}", average);
	return 0;
}
```

`scores` es un array nativo de tamaño fijo. Sus índices comienzan en `0` y `len(scores)` devuelve su longitud. Usa `array<int>` cuando el número de elementos deba cambiar en tiempo de ejecución.

## Paso 4: usar literales fraccionarios

La parte entera puede omitirse en un literal de punto flotante cuando `.` va seguido inmediatamente por un dígito decimal. El sufijo sigue determinando el tipo de almacenamiento: `.5f` es `float`, mientras que `.5` y `.5e2` son valores `double`.

```VeroScript
int main()
{
	float ratio = .5f;
	double half = .5;
	double fifty = .5e2;

	print("ratio={}, half={}, fifty={}", ratio, half, fifty);
	return 0;
}
```

`0.5f` y `.5f` tienen el mismo valor y tipo. Mantén el dígito decimal después del punto; un `.` aislado sigue utilizándose para acceso a miembros.

## Paso 5: manejar una excepción de script

Usa `throw` para un fallo que el script pueda describir y del que pueda recuperarse. El valor de excepción puede atravesar una llamada a función y ser capturado por un `catch` coincidente. `finally` sirve para la limpieza que debe ejecutarse tanto si la operación tiene éxito como si sale por una excepción:

```VeroScript
void validate_score(int score)
{
	if (score < 0)
	{
		throw "score must not be negative";
	}
}

int main()
{
	try
	{
		validate_score(-1);
	}
	catch (const string& message)
	{
		print("handled: {}", message);
	}
	finally
	{
		print("cleanup");
	}
	return 0;
}
```

Esto imprime el mensaje capturado y después `cleanup`. Usa un manejador tipado cuando importe el tipo de excepción; usa `catch (...)` solo como respaldo final. Un `throw;` sin expresión dentro de un manejador relanza el valor original.

Para un ejemplo completo de excepciones, consulta [`examples/exceptions.vs`](../../../../../VeroScript/Resources/Scripts/examples/exceptions.vs).

## Paso 6: comprobar un invariante con `assert`

`assert(condition[, message])` es una comprobación en tiempo de ejecución. La condición debe ser `bool` y el mensaje opcional debe ser `string`:

```VeroScript
int main()
{
	int total = 15;
	assert(total >= 0, "total must be non-negative");
	print("ready");
	return 0;
}
```

Una condición verdadera continúa sin salida. Una condición falsa informa un error en tiempo de ejecución y detiene la ejecución actual; no es una excepción de script, por lo que `catch (...)` no puede capturarla.

## Paso 7: declarar antes de asignar (asignación definitiva)

Una variable local mutable con tipo explícito puede declararse sin inicializador cuando todas las rutas de flujo de control le asignan un valor antes de la primera lectura:

```VeroScript
int select_grade(int total)
{
	int tier;
	if (total >= 15)
	{
		tier = 1;
	}
	else
	{
		tier = 2;
	}
	return tier; // valid: both branches assign tier
}
```

Si alguna rama deja `tier` sin asignar (por ejemplo, omitiendo la rama `else` y leyendo `tier`), la compilación falla con un error de asignación definitiva. Las variables locales `const`, `auto` y de referencia siguen requiriendo un inicializador en su declaración. Consulta [`examples/definite_assignment.vs`](../../../../../VeroScript/Resources/Scripts/examples/definite_assignment.vs) para ver ejemplos de ramas constantes y construcción en primera asignación de `struct`.

## Las ideas de flujo de control que has usado

- `if` elige una ruta según una condición.
- `for` repite trabajo con inicialización, condición e incremento explícitos.
- `try`/`catch` maneja valores de script lanzados por `throw`, y `finally` realiza la limpieza.
- `assert` comprueba un invariante booleano e informa un error de tiempo de ejecución cuando falla.
- `return` sale de una función con un resultado; el siguiente tutorial lo usa extensamente.

## Ejercicios

1. Calcula la puntuación más alta y la más baja.
2. Cuenta únicamente las puntuaciones mayores o iguales que `60`.
3. Sustituye el array fijo por `array<int>` y usa iteración basada en rango.
4. Sustituye un literal decimal como `0.5` por `.5`, y luego usa `.5f` donde se requiera un valor `float`.
5. Añade un `catch` tipado y un bloque `finally` a una función que rechace una puntuación negativa.
6. Añade un `assert` con mensaje para un invariante en tu cálculo de puntuaciones.

Para un ejemplo completo de arrays, consulta [`examples/arrays.vs`](../../../../../VeroScript/Resources/Scripts/examples/arrays.vs). Las páginas de referencia son [Variables](../../../../../VeroScript/Resources/Docs/User/es-ES/language-basics/variables.md), [Flujo de control](../../../../../VeroScript/Resources/Docs/User/es-ES/language-basics/control-flow.md) y [Arrays](../../../../../VeroScript/Resources/Docs/User/es-ES/language-basics/arrays.md).

Siguiente: [Funciones y colecciones](04-functions-and-collections.md).

<!-- docs-navigation -->

---

[Tutoriales](../index.md)

Idioma: [en-US](../../en-US/language/03-values-and-control-flow.md) · [de-DE](../../de-DE/language/03-values-and-control-flow.md) · [es-ES](03-values-and-control-flow.md) · [fr-FR](../../fr-FR/language/03-values-and-control-flow.md) · [it-IT](../../it-IT/language/03-values-and-control-flow.md) · [ja-JP](../../ja-JP/language/03-values-and-control-flow.md) · [ko-KR](../../ko-KR/language/03-values-and-control-flow.md) · [pt-BR](../../pt-BR/language/03-values-and-control-flow.md) · [ru-RU](../../ru-RU/language/03-values-and-control-flow.md) · [zh-CN](../../zh-CN/language/03-values-and-control-flow.md) · [zh-TW](../../zh-TW/language/03-values-and-control-flow.md)
