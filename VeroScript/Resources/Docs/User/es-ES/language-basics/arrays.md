# Arreglos

VeroScript dispone de dos formas de arreglo: el arreglo dinámico `array<T>` y el arreglo nativo de tamaño fijo `T[N]`. Ambos admiten indexación e iteración por rango, pero son tipos distintos con semánticas de ejecución diferentes.

## Arreglos dinámicos

`array<T>` es un contenedor dinámico parametrizado por un tipo de elemento `T`:

```VeroScript
array<int> values = array<int>();
values.push(10);
values.push(20);

print(values[0]);
print(len(values));
```

También se admite la inicialización con llaves (tanto en forma de lista de copia como directa con llaves, evaluada estrictamente de izquierda a derecha); las formas entre paréntesis con varios elementos como `array<int> a(3, 4);` se rechazan:

```VeroScript
array<int> values{1, 2, 3};
```

Las operaciones habituales incluyen:

| Operación | Descripción |
| --- | --- |
| `values[index]` | Lee o modifica un elemento en un índice |
| `values.push(value)` | Añade un elemento al final y devuelve el arreglo |
| `values.remove(value)` | Elimina el primer elemento igual y devuelve si se eliminó |
| `values.remove_at(index)` | Elimina el elemento en un índice |
| `values.clear()` | Vacía el arreglo y devuelve el arreglo |
| `values.reserve(count)` | Reserva capacidad y devuelve el arreglo |
| `values.capacity()` | Devuelve la capacidad actual |
| `len(values)` | Devuelve el número de elementos |

Cada elemento insertado en un `array<T>` debe coincidir con `T`. Las estructuras y los arreglos nativos se copian según la semántica de valor al insertarse; las clases y otros tipos de identificador conservan su semántica de identificador.

Los arreglos dinámicos se almacenan mediante un identificador de contenedor compartido. Asignar una variable `array<T>` a otra hace que ambas variables hagan referencia al mismo arreglo dinámico. Construye un arreglo independiente y copia sus elementos cuando necesites una copia independiente.

## Arreglos nativos de tamaño fijo

Un arreglo nativo coloca su longitud después del tipo de elemento y admite tanto `= {...}` como inicialización directa con llaves (`int numbers[3]{10, 20, 30};`), así como enlaces estructurados de un solo nivel (`auto [a, b, c] = numbers;`):

```VeroScript
int numbers[3]{10, 20, 30};
```

La longitud forma parte del tipo. `int[3]`, `int[4]` y `array<int>` son tipos diferentes. Los arreglos nativos pueden ser campos de estructura y pueden ser multidimensionales:

```VeroScript
struct GridRow
{
	int cells[3] = {1, 2, 3};
};

int matrix[2][3] = {
	{1, 2, 3},
	{4, 5, 6}
};
```

Un arreglo nativo multidimensional consta de arreglos nativos anidados. `len(matrix)` devuelve la longitud de la primera dimensión y `len(matrix[0])` devuelve la longitud de la segunda dimensión.

Un tipo de arreglo nativo puede tener como máximo 64 dimensiones. Cada dimensión puede contener como máximo 65,536 elementos y el producto total de todas las dimensiones puede contener como máximo 1,048,576 elementos. El código fuente que supere cualquier límite se rechaza durante la compilación.

## Indexación

Los índices de arreglo comienzan en `0`:

```VeroScript
array<string> names = array<string>{"Ada", "Linus"};
string first = names[0];
names[1] = "Grace";
```

El resultado de una expresión de indexación tiene el tipo del elemento. Los índices que no son enteros (como `string`, `bool` o `double`) se rechazan en tiempo de compilación; un índice entero fuera del rango válido del arreglo actual produce un error en tiempo de ejecución.

## Iteración por rango

Usa `for` con dos puntos para iterar sobre un arreglo. Una variable de bucle normal recibe el valor del elemento:

```VeroScript
array<int> values = array<int>{1, 2, 3};
for (int value : values)
{
	print(value);
}
```

Usa una variable de bucle por referencia para modificar los elementos originales:

```VeroScript
for (int& value : values)
{
	value += 1;
}
```

Para un arreglo de estructuras, modificar una variable de bucle por valor no escribe de vuelta en el arreglo. Usa `T&` para modificar el elemento original. Tanto los arreglos dinámicos como los nativos admiten la iteración por referencia.

## Elección de la forma de arreglo

Usa `T[N]` cuando la longitud sea fija y forme parte del diseño de los datos. Usa `array<T>` cuando la longitud cambie en tiempo de ejecución o cuando necesites operaciones como `push` y `remove_at`. Usa `array<T>` cuando un contenedor mutable deba compartirse entre funciones, y un arreglo nativo cuando se requiera un valor de diseño fijo.

`len(values)` y `values.capacity()` devuelven un `int64` no negativo. Los índices lineales, `remove_at(index)` y `reserve(count)` aceptan `int64`; los índices deben cumplir `0 <= index < len(values)` y los recuentos de reserva deben ser no negativos y ajustarse a la plataforma anfitriona. Los límites de asignación siguen aplicándose. Las reglas de conversión comprobada se describen en [Funciones integradas](../standard-library/builtins.md).

<!-- docs-navigation -->

---

[Documentación de usuario](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../../en-US/language-basics/arrays.md) · [de-DE](../../de-DE/language-basics/arrays.md) · [es-ES](arrays.md) · [fr-FR](../../fr-FR/language-basics/arrays.md) · [it-IT](../../it-IT/language-basics/arrays.md) · [ja-JP](../../ja-JP/language-basics/arrays.md) · [ko-KR](../../ko-KR/language-basics/arrays.md) · [pt-BR](../../pt-BR/language-basics/arrays.md) · [ru-RU](../../ru-RU/language-basics/arrays.md) · [zh-CN](../../zh-CN/language-basics/arrays.md) · [zh-TW](../../zh-TW/language-basics/arrays.md)
