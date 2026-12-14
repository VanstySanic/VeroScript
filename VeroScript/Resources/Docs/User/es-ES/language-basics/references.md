# Referencias y semántica de referencias

Una referencia es un alias de una ubicación de almacenamiento o ranura de identificador existente. No crea un objeto independiente ni posee el objeto al que apunta. Las referencias de VeroScript se utilizan para parámetros, alias locales, iteración por rango, acceso a elementos, retornos por referencia y capturas por referencia en lambdas. No son punteros de script de propósito general y no admiten aritmética de punteros.

## Parámetros por referencia

Declara parámetros por referencia con un `&` final. Los llamadores normalmente pasan los argumentos directamente sin prefijo; el compilador vincula la referencia automáticamente cuando el parámetro seleccionado es una referencia:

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

### Desambiguación explícita con `&x`

Puedes escribir `&expression` en el punto de llamada para indicar explícitamente que el argumento debe vincularse a un parámetro por referencia:

- `&x` rechaza parámetros por valor y temporales sin almacenamiento subyacente (y solo se aplica a argumentos de llamada, no a expresiones de operadores).
- Cuando existen tanto una sobrecarga por valor `f(T)` como una sobrecarga por referencia `f(T&)` para el mismo tipo exacto, `f(x)` prefiere `f(T)` por valor (sin modificar `x`), mientras que `f(&x)` selecciona sin ambigüedad la sobrecarga por referencia `f(T&)`.
- `f(x)` y `f(&x)` se vinculan a la misma ranura subyacente y seleccionan la misma instanciación de plantilla cuando resuelven a la misma declaración.

Dado que las llamadas ordinarias como `increment(value)` vinculan `int&` automáticamente, los llamadores deben tener en cuenta que una función que recibe `T&` puede escribir de vuelta en la variable del llamador. Cuando un conjunto de sobrecargas tiene tanto `f(int&)` como `f(double)`, pasar una variable `int` en `f(a)` prefiere la coincidencia exacta `int&` frente a una conversión numérica a `double`; escribe `f(cast<double>(a))` para forzar la sobrecarga por valor sin modificar `a`.

## Referencias de solo lectura y `const` de dos niveles

Para tipos de valor como escalares y estructuras, `const T&` (y `T const&`) es una referencia de solo lectura. Puede vincularse a una variable `const`, a una variable mutable o a un valor temporal o convertido (creando una ranura temporal con ámbito de llamada):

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

Para identificadores de clase (`class C`), `const` se aplica de forma independiente al objeto destino y a la ranura del identificador:

| Tipo de parámetro | ¿Puede mutar campos del objeto? | ¿Puede reenlazar la ranura del identificador del llamador? |
| --- | --- | --- |
| `C&` | Sí | Sí |
| `C const&` | Sí | No |
| `const C&` | No | Sí |
| `const C const&` | No | No |

Cuando un identificador mutable `C` se pasa a `const C const&`, el compilador convierte el identificador una vez en una ranura temporal de solo lectura con ámbito de llamada en lugar de tomar prestada directamente la ranura de identificador mutable del llamador (en coherencia con la inicialización local `const C const&`). Las mutaciones al objeto original a través de otro identificador mutable siguen siendo visibles, mientras que reenlazar la variable `C` original del llamador no redirige el parámetro durante la llamada. Pasar una variable `const C` toma prestada directamente la ranura original.

Una referencia mutable no puede vincularse a un objeto `const` ni a un retorno por referencia `const`. Prefiere `const T&` (o `const C const&`) cuando una función solo necesite inspeccionar un objeto.

### Migración desde la sintaxis `ref` de 0.6.1

La palabra clave `ref` y el marcador de llamada `ref x` se eliminaron en 0.7.1. Actualiza las declaraciones y llamadas del modo siguiente:

| Sintaxis 0.6.1 | Reemplazo en 0.7.1 | Notas |
| --- | --- | --- |
| `ref T` (tipo de valor o clase) | `T&` | Referencia de ranura mutable. |
| `const ref T` (escalar / estructura) | `const T&` | Referencia de valor de solo lectura. |
| `const ref C` (identificador de clase) | `C const&` | **Cuidado:** en 0.6.1 `const ref C` fijaba la ranura del identificador manteniendo mutable el objeto `C`. Usa `const C const&` solo si deseas que tanto el objeto como la ranura sean de solo lectura. |
| `f(ref x)` | `f(x)` o `f(&x)` | La vinculación automática `f(x)` es la predeterminada; usa `f(&x)` cuando se desee desambiguación explícita. |
| `catch (ref E e)` | `catch (E& e)` | Enlace de excepción por referencia. |

## Alias de referencia locales

Una variable local puede declararse como alias de un objeto existente:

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

Tanto `alias` como `view` hacen referencia al almacenamiento de `value`. Una variable de referencia no se convierte en un objeto independiente ni copia su destino.

## Referencias en iteración por rango

Una variable de rango normal recibe un valor de elemento. Para tipos de valor como las estructuras, modificar la variable de bucle no escribe de vuelta en el contenedor original:

```VeroScript
for (Point point : points)
{
	point.x = 0;
}
```

Usa `T&` para hacer que la variable de bucle sea un alias del elemento original:

```VeroScript
for (Point& point : points)
{
	point.x = 0;
}
```

Los arreglos, arreglos nativos de tamaño fijo, colas dobles (`deque`) y valores de mapa admiten iteración por rango con referencias. Usa `const T&` para una colección de solo lectura.

Cuando la iteración de un mapa necesite tanto clave como valor, usa `pair<K, V>&`; cuando solo se necesite el valor, itera sobre `V&`:

```VeroScript
for (pair<string, int>& entry : counts)
{
	entry.second += 1;
}
```

## Referencias a elementos

Un elemento de arreglo o mapa puede pasarse directamente como argumento por referencia:

```VeroScript
void bump(int& value)
{
	value += 1;
}

bump(values[0]);
bump(counts["total"]);
```

Una referencia a elemento no copia el elemento, de modo que los cambios realizados a través de ella permanecen en el contenedor original tras la llamada. Los campos anidados y las rutas de elementos también pueden producir referencias siempre que cada objeto de la ruta siga siendo válido.

## Retornos por referencia

Una función puede devolver una referencia mutable o de solo lectura. Una expresión que devuelve una referencia sigue siendo un lvalue asignable y puede incrementarse o vincularse a otra referencia:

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

Un retorno por referencia debe apuntar a almacenamiento que permanezca válido. Puede devolver una variable global, un elemento de contenedor, un campo de objeto o una referencia existente; no puede devolver una variable local ordinaria de función cuyo almacenamiento de pila termina con la función. Una referencia mutable no puede vincularse a un retorno por referencia `const`.

Una variable de identificador de clase también puede reenlazar su destino a través de un retorno por referencia: la referencia apunta a la ranura del identificador en lugar de copiar un nuevo objeto. Esto difiere del comportamiento de identidad compartida de la propia clase y debe documentarse explícitamente en una API.

## Referencias y tipos de función

La dirección de referencia forma parte de un tipo de función. Los valores de función y lambdas pueden usar `int&` o `const int&`; las llamadas vinculan argumentos por referencia automáticamente (o aceptan `&value` explícito para desambiguación):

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

## Clasificación de sobrecargas con referencias

Cuando varias sobrecargas son viables, el compilador compara los argumentos por pares usando dominancia de Pareto: un candidato gana si no es peor en ningún parámetro y es estrictamente mejor en al menos un parámetro.

- **Un único parámetro del mismo tipo**: Cuando `f(T)` y `f(T&)` (o `f(const T&)`) tienen coincidencias igualmente exactas en un único argumento `x`, `f(x)` prefiere `f(T)` por valor (y un temporal prefiere igualmente `f(T)` frente a `f(const T&)`); pasa `f(&x)` para seleccionar `f(T&)` y escribir de vuelta en `x`. Cuando solo existen `f(T&)` y `f(const T&)`, un lvalue mutable prefiere `f(T&)` y un lvalue de solo lectura prefiere `f(const T&)`. Una coincidencia exacta de `T&` sigue venciendo a una conversión numérica implícita (por ejemplo, `f(int&)` vence a `f(double)` para una variable `int`).
- **Ambigüedad real con varios parámetros**: Cuando distintos parámetros favorecen a distintos candidatos (por ejemplo `f(int, int&)` frente a `f(int&, int)` llamados como `f(a, b)`), ningún candidato domina y la llamada es genuinamente ambigua. Usa `f(a, &b)` o `f(&a, b)` para seleccionar la sobrecarga deseada.
- **Expresiones de operadores**: `&x` explícito es únicamente un marcador de argumento de llamada y nunca se usa en expresiones de operadores (`a + b`, `a[i]`).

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

## Restricciones y tiempo de vida

- Los parámetros por referencia mutables no pueden tener valores predeterminados. Los parámetros por referencia de solo lectura pueden usar valores predeterminados literales admitidos, que se vinculan a temporales propiedad del llamador. Los parámetros por referencia no pueden ser variádicos.
- Las referencias no poseen objetos, no admiten aritmética de punteros ni extienden automáticamente el tiempo de vida de objetos ordinarios.
- `T&`, `T const&`, `const T&` y `const T const&` afectan a los tipos de función, sobrecargas y comprobaciones de vinculación.
- Un temporal vinculado a una referencia de solo lectura vive durante toda la llamada envolvente; devolver o capturar una referencia a un temporal se rechaza.
- Una referencia ordinaria debe usarse mientras su almacenamiento destino siga siendo válido.
- Las capturas por referencia de lambda usan celdas de referencia compartidas gestionadas, por lo que una clausura puede sobrevivir de forma segura a la función que la creó; consulta [Lambdas y valores de función](lambdas.md).

En el [Índice de ejemplos](../examples.md) se enumeran ejemplos ejecutables de referencias.

Una referencia a un elemento de contenedor toma prestados el contenedor y la entrada originales. Reenlazar la variable del contenedor no la redirige. La asignación en el sitio, la adición al final y la inserción no relacionada en un mapa preservan el destino; una entrada caducada o una posición ocupada por otro elemento produce un diagnóstico de referencia inválida. Los retornos por referencia gestionados y las capturas de lambda conservan sus reglas de tiempo de vida existentes.

<!-- docs-navigation -->

---

[Documentación de usuario](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../../en-US/language-basics/references.md) · [de-DE](../../de-DE/language-basics/references.md) · [es-ES](references.md) · [fr-FR](../../fr-FR/language-basics/references.md) · [it-IT](../../it-IT/language-basics/references.md) · [ja-JP](../../ja-JP/language-basics/references.md) · [ko-KR](../../ko-KR/language-basics/references.md) · [pt-BR](../../pt-BR/language-basics/references.md) · [ru-RU](../../ru-RU/language-basics/references.md) · [zh-CN](../../zh-CN/language-basics/references.md) · [zh-TW](../../zh-TW/language-basics/references.md)
