# Conversiones de tipos

La conversión de tipos determina si una expresión puede utilizarse como un valor de otro tipo. Que una conversión sea válida depende del tipo de origen, del tipo de destino y del contexto de la expresión.

## Tipos numéricos

Los tipos enteros y de punto flotante compatibles pueden participar en asignaciones, paso de argumentos y operaciones conforme a las reglas de conversión numérica del lenguaje. Los enteros de ancho fijo son útiles en límites explícitos de ancho de datos; al convertir a un tipo más estrecho o sin signo, compruebe que el rango de valores no se trunque ni cambie de forma inesperada.

```VeroScript
int count = 10;
double total = count;
int rounded = to_int(total);
```

Utilice una construcción explícita del tipo de destino o una forma de conversión explícita cuando la intención sea importante. No utilice la concatenación de cadenas ni la conversión implícita como sustituto de una conversión numérica.

## Contextos de conversión

VeroScript distingue las conversiones permitidas automáticamente de las que deben solicitarse de forma explícita:

| Contexto | Propósito | Reglas importantes |
| --- | --- | --- |
| Asignación, paso de argumentos y valores de retorno | Conversión implícita | Se consideran las conversiones numéricas compatibles y las conversiones compatibles de clase base o interfaz. También puede participar un constructor de un solo valor que no sea `explicit`. |
| `cast<T>(value)` | Conversión o construcción explícita | Admite conversiones explícitas numéricas, de enumeración con ámbito, de referencia, de interfaz, de constructor y de operador de conversión definido por el usuario. Una conversión comprobada de referencia que falle produce un error en tiempo de ejecución. |
| `try_cast<T>(value)` | Conversión falible | Devuelve `optional<T>`. Una conversión de referencia fallida en tiempo de ejecución produce un `optional` vacío. No invoca un constructor `explicit`. |
| `const_cast<T>(value)` | Eliminar la capacidad de acceso `const` | El origen debe ser `const` y tener el mismo tipo canónico que `T`. No es una conversión de valor ni realiza ninguna comprobación de tipo en tiempo de ejecución. |

El compilador no encadena conversiones definidas por el usuario. No convertirá silenciosamente `A` en `B` y luego `B` en `C` simplemente porque existan ambas conversiones individuales.

## Tipos de texto

`string` y `wstring` son tipos distintos y no pueden mezclarse directamente en asignaciones, comparaciones ni concatenaciones. Utilice las funciones explícitas de conversión de la biblioteca estándar:

```VeroScript
string text = "hello";
wstring wide = to_wstring(text);
string restored = to_string(wide);
```

Utilice `to_string` al convertir valores numéricos o booleanos a texto en lugar de depender de una concatenación implícita de tipos mixtos.

## Constructores de conversión y operadores de conversión

Un constructor que recibe un único parámetro por valor puede utilizarse como constructor de conversión cuando no está marcado como `explicit`:

```VeroScript
struct Meter
{
	int value;

	Meter(int input)
	{
		value = input;
	}
};

Meter assigned = 7;
```

Marque el constructor como `explicit` cuando deba ser invocable únicamente mediante construcción directa o un `cast<T>` explícito:

```VeroScript
struct UserId
{
	int value;

	explicit UserId(int input)
	{
		value = input;
	}
};

UserId direct(7);
UserId converted = cast<UserId>(8);
// UserId invalid = 9; // Compile error.
```

Un operador de conversión definido por el usuario, como `operator bool()`, también puede participar donde el lenguaje permita una conversión definida por el usuario. Utilice estos operadores con moderación para que las conversiones implícitas sigan siendo predecibles.

`cast<T>` puede solicitar explícitamente un operador de conversión definido por el usuario que coincida. `try_cast<T>` está restringido a sus casos documentados de tipos primitivos, enumeraciones con ámbito y referencias/interfaces; no invoca constructores ni operadores de conversión definidos por el usuario.

## `cast<T>`

`cast<T>(value)` solicita una conversión explícita. Admite conversiones numéricas compatibles, conversiones hacia y desde enteros subyacentes de enumeraciones con ámbito, conversiones comprobadas de referencias de clase e interfaz y la construcción explícita de un `struct` o `class` de destino.

```VeroScript
double precise = cast<double>(7);
int narrowed = cast<int>(2.9);

enum class Mode
{
	Idle = 3
};

Mode mode = cast<Mode>(3);
int raw_mode = cast<int>(mode);
```

Para referencias de clase e interfaz, `cast<T>` comprueba la relación en tiempo de ejecución cuando se requiere una conversión descendente o cruzada. Una conversión comprobada de referencia que falle produce un error en tiempo de ejecución. Una conversión de `struct` a interfaz utiliza la representación de interfaz del valor `struct`; la conversión de clase a interfaz conserva la identidad compartida de la clase. Una conversión correcta a un valor `struct` sigue la semántica por valor.

`cast<T>` no elimina la capacidad de acceso `const`. Si el origen es `const`, el resultado sigue siendo accesible como `const`. Utilice `const_cast<T>` únicamente para la salida deliberada de `const` descrita a continuación.

## Sintaxis de conversión entre paréntesis

`(T)expression` es una grafía alternativa de `cast<T>(expression)`. Utiliza las mismas reglas de conversión explícita, incluidos los casos numéricos, de enumeración con ámbito, de referencia/interfaz, de construcción explícita y de operadores de conversión definidos por el usuario coincidentes:

```VeroScript
double b = 3.75;
int a = (int)b;
int same = cast<int>(b);

int calls = 0;
int touch(double value)
{
	calls += 1;
	return (int)value;
}

int main()
{
	(void)touch(2.75);
	print("a={}, calls={}", a, calls);
	return 0;
}
```

El analizador sintáctico reconoce esta forma en posición de expresión unaria. Un nombre simple de tipo definido por el usuario puede resultar ambiguo con una expresión de valor, por lo que conviene preferir `cast<T>` cuando el tipo de destino previsto no sea evidente.

`(void)expression;` es un descarte explícito de resultado válido únicamente como instrucción. Evalúa la expresión exactamente una vez, conserva sus efectos secundarios y fallos en tiempo de ejecución, y descarta su resultado. El mismo prefijo se acepta en el inicializador de un `for`. No es una expresión de valor: `(void)expr` no puede utilizarse como argumento, valor de asignación, operando aritmético ni expresión anidada. Una instrucción ordinaria `expression;` tiene el mismo comportamiento en tiempo de ejecución; el prefijo `(void)` documenta la intención de descartar el resultado.

## `try_cast<T>`

`try_cast<T>(value)` es el equivalente falible para conversiones de tipos primitivos, enumeraciones con ámbito y referencias/interfaces. Su resultado es `optional<T>`:

```VeroScript
class Base
{
};

class Derived : public Base
{
};

class Other
{
};

Base base = Derived();
optional<Derived> found = try_cast<Derived>(base);
optional<Other> missing = try_cast<Other>(base);

if (found.has_value())
{
	print("derived");
}

if (!missing.has_value())
{
	print("not compatible");
}
```

`try_cast` devuelve un `optional` con valor cuando la conversión tiene éxito. Una conversión comprobada de referencia fallida devuelve un `optional` vacío. Una conversión de referencia nula sigue siendo una conversión válida a un destino anulable y, por lo tanto, puede producir un `optional` con valor que contenga `nullptr`. Las conversiones numéricas producen el valor convertido; por ejemplo, `try_cast<int>(2.9)` contiene `2`.

`try_cast<T>` no selecciona un constructor `explicit`. Utilice `cast<T>` cuando la operación prevista sea una construcción explícita.

## `const_cast<T>`

`const_cast<T>(value)` es una vía de escape de `const` de alcance estrictamente limitado. La expresión de origen debe ser `const` y su tipo canónico debe coincidir exactamente con `T` tras resolver los alias:

```VeroScript
class Counter
{
public:
	int value = 41;
};

int main()
{
	Counter const fixedSlot = Counter();
	const_cast<Counter>(fixedSlot).value = 42;
	print(fixedSlot.value);
	return 0;
}
```

Este ejemplo modifica un campo del objeto de clase compartido. `const_cast<int>(view)` produce un valor escalar, no una referencia asignable, por lo que `const_cast<int>(view) = 42` no es válido. La conversión no convierte una copia escalar en un alias de su almacenamiento original.

La operación elimina únicamente la capacidad de acceso `const` en tiempo de compilación. No convierte el valor, no cambia su tipo en tiempo de ejecución ni realiza una conversión comprobada. Solo elimina el calificador `const` de la ranura externa (nunca el `const` a nivel de objeto en `const C`) y resulta adecuada únicamente cuando el identificador o valor subyacente se copia de forma intencionada en una ranura mutable.

Las siguientes formas se rechazan:

```VeroScript
const int number = 1;
// const_cast<double>(number); // The target type must be exactly int.
// const_cast<int>(mutable_value); // The source must be const.
```

## Structs, clases, interfaces y contenedores

Las conversiones de `struct` siguen la semántica por valor y crean una copia del valor `struct`. Un campo de un `struct` que sea en sí mismo un identificador compartido conserva la semántica de identificador de ese campo. Las conversiones de clase conservan la identidad compartida del objeto:

```VeroScript
interface IReadable
{
	virtual int read() const = 0;
};

struct Point : IReadable
{
	int value;
	int read() const override
	{
		return value;
	}
};

Point point = Point();
IReadable readable = point;
```

Convertir un `struct` a una interfaz crea la representación por valor requerida por la interfaz; convertir una clase a una interfaz conserva la identidad compartida del objeto de clase. El tipo concreto debe implementar todos los métodos virtuales puros requeridos por la interfaz.

Los tipos de elementos, claves y valores de los contenedores deben cumplir las reglas de sus declaraciones. Una función o tipo genérico solo puede instanciarse cuando sus argumentos satisfacen las restricciones declaradas; una restricción `where` no relaja de otro modo las reglas de conversión.

## Conversiones en las que no debe confiar

`nullptr` se aplica únicamente a tipos de identificador anulables. Los tipos de texto no pueden intercambiarse mediante asignación ordinaria, y un valor `struct` no puede intercambiarse con un identificador de clase simplemente porque sus campos sean similares. Prefiera tipos de destino explícitos en los límites de enlace con el host y de interfaces.

## Límite de `const_cast<T>` en 0.5.1

En 0.5.1, `readonly<T>` se ha eliminado y `const_cast<T>` únicamente elimina el calificador `const` de la ranura externa (nunca el `const` interno del objeto apuntado en `const C`).

<!-- docs-navigation -->

---

[Documentación de usuario](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../../en-US/language-reference/type-conversions.md) · [de-DE](../../de-DE/language-reference/type-conversions.md) · [es-ES](type-conversions.md) · [fr-FR](../../fr-FR/language-reference/type-conversions.md) · [it-IT](../../it-IT/language-reference/type-conversions.md) · [ja-JP](../../ja-JP/language-reference/type-conversions.md) · [ko-KR](../../ko-KR/language-reference/type-conversions.md) · [pt-BR](../../pt-BR/language-reference/type-conversions.md) · [ru-RU](../../ru-RU/language-reference/type-conversions.md) · [zh-CN](../../zh-CN/language-reference/type-conversions.md) · [zh-TW](../../zh-TW/language-reference/type-conversions.md)
