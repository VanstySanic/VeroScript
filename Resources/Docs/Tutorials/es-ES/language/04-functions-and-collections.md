# 04: Funciones y colecciones

Cuando `main` empieza a crecer, extraer código con una responsabilidad clara suele ser más útil que añadir más comentarios. Este tutorial escribe una función de suma y almacena un número variable de valores en `array<int>`.

## Paso 1: escribir una función de suma

```VeroScript
int sum(array<int> values)
{
	int result = 0;
	for (int value : values)
	{
		result = result + value;
	}
	return result;
}

int main()
{
	array<int> values = array<int>();
	values.push(10);
	values.push(20);
	values.push(30);

	print("sum={}", sum(values));
	return 0;
}
```

Una declaración de función indica el tipo de retorno, el nombre y los parámetros. `sum` recibe un `array<int>` y devuelve un `int`.

## Paso 2: dejar que la colección crezca

`array<int>()` crea un array dinámico vacío y `push` añade un elemento al final. También puedes usar inicialización con llaves:

```VeroScript
int main()
{
	array<int> values = array<int>{10, 20, 30};

	values.push(40);
	for (int& value : values)
	{
		value = value + 1;
	}

	print("size={}", len(values));
	print("first={}", values[0]);
	return 0;
}
```

El bucle por rango ordinario `for (int value : values)` recibe una copia del elemento. Añadir `&` crea un alias al elemento, de modo que los cambios se escriben de vuelta en el contenedor.

## Paso 3: usar un parámetro predeterminado

```VeroScript
void print_values(array<int> values, string label = "values")
{
	print(label);
	for (int value : values)
	{
		print(value);
	}
}

int main()
{
	array<int> values = array<int>{1, 2, 3};
	print_values(values);
	print_values(values, "numbers");
	return 0;
}
```

Los parámetros predeterminados permiten a quien llama omitir configuraciones habituales. El valor predeterminado debe ser compatible con el tipo del parámetro.

## Elegir un contenedor

Empieza con `array<T>` para datos ordenados y redimensionables. Considera `map<K, V>` para búsquedas por clave y `set<T>` para unicidad. No añadas un contenedor más complejo antes de que el patrón de acceso lo requiera.

## Ejercicios

1. Escribe una función `average` que devuelva `0.0` para un array vacío.
2. Escribe una función que cambie cada valor negativo a `0` usando un bucle por rango con alias.
3. Almacena puntuaciones en `map<string, int>` e imprime la puntuación de un nombre.

Consulta [`examples/dynamic_array.vs`](../../../../../VeroScript/Resources/Scripts/examples/dynamic_array.vs) y [`examples/ref_foreach.vs`](../../../../../VeroScript/Resources/Scripts/examples/ref_foreach.vs). La página [Tipos de datos](../../../../../VeroScript/Resources/Docs/User/es-ES/language-basics/data-types.md) resume los contenedores disponibles.

Siguiente: [Structs, clases e interfaces](05-structs-classes-and-interfaces.md).

<!-- docs-navigation -->

---

[Tutoriales](../index.md)

Idioma: [en-US](../../en-US/language/04-functions-and-collections.md) · [de-DE](../../de-DE/language/04-functions-and-collections.md) · [es-ES](04-functions-and-collections.md) · [fr-FR](../../fr-FR/language/04-functions-and-collections.md) · [it-IT](../../it-IT/language/04-functions-and-collections.md) · [ja-JP](../../ja-JP/language/04-functions-and-collections.md) · [ko-KR](../../ko-KR/language/04-functions-and-collections.md) · [pt-BR](../../pt-BR/language/04-functions-and-collections.md) · [ru-RU](../../ru-RU/language/04-functions-and-collections.md) · [zh-CN](../../zh-CN/language/04-functions-and-collections.md) · [zh-TW](../../zh-TW/language/04-functions-and-collections.md)
