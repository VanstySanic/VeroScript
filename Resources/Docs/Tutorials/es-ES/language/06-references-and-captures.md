# 06: Referencias, retornos por referencia y capturas de lambdas

Este tutorial usa varios pequeños programas ejecutables para explicar la diferencia entre un alias hacia un valor existente y una clausura que comparte estado exterior. Las referencias son útiles para modificar un objeto o elemento existente en su sitio; las capturas de lambdas determinan cómo una clausura almacena un enlace envolvente.

## Paso 1: crear un alias de referencia local

```VeroScript
int main()
{
	int score = 40;
	int& alias = score;
	alias += 2;

	print("score={}, alias={}", score, alias);
	return 0;
}
```

`alias` no es un segundo entero. Es un alias de referencia para `score`, de modo que escribir a través de `alias` modifica `score`. Una referencia no puede volver a enlazarse a otro entero tras inicializarse; usa una variable ordinaria cuando necesites un valor independiente.

## Paso 2: pasar una referencia a una función

```VeroScript
void add_one(int& value)
{
	value += 1;
}

int main()
{
	int value = 40;
	add_one(&value);
	print(value);
	return 0;
}
```

`int&` declara un parámetro de referencia escribible. La llamada usa `&value` para hacer explícita la operación de enlace por referencia. Para acceso de solo lectura, usa `const int&`; evita una copia y a la vez impide que la función mute el objeto a través de esa referencia.

## Paso 3: devolver una referencia escribible

Una referencia también puede ser el valor de retorno de una función, pero el objeto devuelto debe seguir existiendo después de finalizar la llamada:

```VeroScript
int counter = 1;

int& counter_ref()
{
	return counter;
}

int main()
{
	counter_ref() += 4;
	int& alias = counter_ref();
	alias += 1;
	print(counter);
	return 0;
}
```

Esto devuelve la variable global `counter`, por lo que quien llama puede seguir modificándola a través del resultado. No devuelvas una referencia a una variable local ordinaria: esa variable local ha salido de su ámbito cuando la función retorna. Los elementos de contenedores y miembros de objetos también pueden devolverse por referencia mientras su propietario siga siendo válido.

## Paso 4: modificar un contenedor mediante iteración por referencia

```VeroScript
int main()
{
	array<int> values = array<int>();
	values.push(1);
	values.push(2);

	for (int& value : values)
	{
		value += 10;
	}

	print(values[0]);
	print(values[1]);
	return 0;
}
```

`for (int& value : values)` convierte `value` en un alias para cada elemento del array, de modo que las asignaciones en el bucle se escriben de vuelta en el array. Sin `&`, la variable del bucle recibe una copia por valor y sus cambios no se reflejan en el contenedor. Pasar un elemento por índice usa la misma forma explícita, por ejemplo `add_one(&values[0])`.

## Paso 5: permitir que una lambda capture estado exterior

```VeroScript
function() -> int make_counter()
{
	int running = 40;
	return [&]() -> int
	{
		running++;
		return running;
	};
}

int main()
{
	function() -> int next = make_counter();
	print(next());
	print(next());
	return 0;
}
```

`[&]` captura por referencia las variables locales envolventes utilizadas. VeroScript promueve un enlace local capturado a almacenamiento compartido seguro, por lo que después de que `make_counter` retorne, `next` puede seguir accediendo y modificando `running` de forma segura.

Si solo una variable necesita mutación compartida, escribe `[&running]`. Para una política mixta, usa `[=, &running]` de modo que las demás variables se capturen por valor mientras que solo `running` se capture por referencia.

## Paso 6: capturar el receptor de una función miembro

La captura del receptor sigue la propia semántica del tipo:

```VeroScript
class Counter
{
public:
	int value;

	function() -> int getter()
	{
		return function() -> int => value;
	}
};

struct Snapshot
{
	int value;

	function() -> int getter()
	{
		return function() -> int => value;
	}
};

int main()
{
	Counter counter = Counter();
	counter.value = 1;
	function() -> int live = counter.getter();
	counter.value = 2;

	Snapshot snapshot = Snapshot();
	snapshot.value = 3;
	function() -> int copied = snapshot.getter();
	snapshot.value = 4;

	print(live());
	print(copied());
	return 0;
}
```

La clausura de clase retiene el objeto e imprime `2`; la clausura de `struct` conserva una instantánea por valor e imprime `3`. Una lambda sin capturas `[]` no puede acceder a `this`.

## Cómo elegir entre ellas

- Usa un valor ordinario o una captura por valor cuando necesites una copia independiente.
- Usa un parámetro de referencia escribible cuando una función deba modificar un valor propiedad de quien llama.
- Usa una variable de rango por referencia cuando un bucle deba actualizar elementos de un contenedor en su sitio.
- Usa una captura por referencia cuando una clausura devuelta deba seguir compartiendo estado exterior mutable.
- Considera `const T&` para acceso de solo lectura sin copiar un objeto grande, asegurándote de que el objeto referenciado siga vivo el tiempo suficiente.

## Ejercicios

1. Escribe `swap_values(int& left, int& right)` y llámala con `swap_values(&a, &b)`.
2. Usa un bucle por rango con referencia sobre `array<int>` para multiplicar cada elemento por `2`.
3. Añade un `step` capturado por valor a `make_counter` e implementa la política `[=, &running]`.
4. Intenta devolver una referencia a una variable local ordinaria, lee el diagnóstico de `--check` y cámbialo para devolver una variable global o un miembro todavía válido.
5. Modifica `Counter` para mutar su campo después de crear la clausura y compáralo con el resultado del `struct`.

Consulta [Referencias y semántica de referencias](../../../../../VeroScript/Resources/Docs/User/es-ES/language-basics/references.md) y [Lambdas y valores de función](../../../../../VeroScript/Resources/Docs/User/es-ES/language-basics/lambdas.md) para ver las reglas completas. Ejemplos ejecutables: [`examples/ref_foreach.vs`](../../../../../VeroScript/Resources/Scripts/examples/ref_foreach.vs), [`examples/reference_returns.vs`](../../../../../VeroScript/Resources/Scripts/examples/reference_returns.vs) y [`examples/lambda.vs`](../../../../../VeroScript/Resources/Scripts/examples/lambda.vs).

Siguiente: [Módulos, importaciones y el preprocesador](07-modules-and-preprocessor.md).

<!-- docs-navigation -->

---

[Tutoriales](../index.md)

Idioma: [en-US](../../en-US/language/06-references-and-captures.md) · [de-DE](../../de-DE/language/06-references-and-captures.md) · [es-ES](06-references-and-captures.md) · [fr-FR](../../fr-FR/language/06-references-and-captures.md) · [it-IT](../../it-IT/language/06-references-and-captures.md) · [ja-JP](../../ja-JP/language/06-references-and-captures.md) · [ko-KR](../../ko-KR/language/06-references-and-captures.md) · [pt-BR](../../pt-BR/language/06-references-and-captures.md) · [ru-RU](../../ru-RU/language/06-references-and-captures.md) · [zh-CN](../../zh-CN/language/06-references-and-captures.md) · [zh-TW](../../zh-TW/language/06-references-and-captures.md)
