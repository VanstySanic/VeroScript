# 05: Structs, clases e interfaces

Este tutorial utiliza un pequeño ejemplo de objetos legibles para comparar tres tipos definidos por el usuario: `struct` para valores, `class` para identidad compartida e `interface` para comportamiento intercambiable.

## Paso 1: representar un valor con un struct

```VeroScript
struct Point
{
	int x = 0;
	int y = 0;

	int distance_score() const
	{
		return x * x + y * y;
	}
};

int main()
{
	Point point = Point();
	point.x = 3;
	point.y = 4;
	print(point.distance_score());
	return 0;
}
```

Un `struct` suele representar un grupo de valores. Asignar un `struct` a otra variable se entiende normalmente como copia por valor, lo que resulta adecuado para coordenadas, ajustes y pequeños registros.

## Paso 2: representar identidad compartida con una clase

```VeroScript
class Counter
{
public:
	int value = 0;

	Counter(int initial)
	{
		value = initial;
	}

	void add(int amount)
	{
		value = value + amount;
	}
};

int main()
{
	Counter first = Counter(10);
	Counter second = first;
	second.add(5);
	print(first.value);
	return 0;
}
```

Esto imprime `15` porque `first` y `second` se refieren al mismo objeto de clase. Una asignación de clase copia la identidad del objeto, no un objeto independiente. Construye otro objeto cuando necesites estado separado.

Los miembros de clase son privados por defecto, por lo que el ejemplo usa `public:` para el constructor y los miembros. En un programa más grande, mantén privados los campos cuando los llamadores deban usar operaciones controladas en su lugar.

### Constructores de conversión y `explicit`

Un constructor no `explicit` con un parámetro por valor puede participar en una conversión implícita. Márcalo como `explicit` cuando la construcción deba ocurrir únicamente mediante construcción directa o `cast<T>`:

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
```

`UserId invalid = 9;` se rechaza. Esto mantiene predecible la resolución de sobrecargas y evita construcciones accidentales de envoltorios.

`(T)expression` es azúcar sintáctico para `cast<T>(expression)` y sigue exactamente las mismas reglas de conversión:

```VeroScript
double b = 3.75;
int a = (int)b;
int same = cast<int>(b);
```

Prefiere `cast<T>` cuando un nombre simple de tipo de usuario pueda confundirse con una expresión de valor que lo oculta. `(void)expression;` es un descarte explícito de resultado válido solo como sentencia. Evalúa la expresión una vez, conserva los efectos secundarios y fallos en tiempo de ejecución y descarta el resultado; una sentencia ordinaria `expression;` tiene el mismo comportamiento en tiempo de ejecución. Esta forma también es válida en el inicializador de un `for`, pero `(void)expression` no puede usarse como valor anidado ni argumento de función.

```VeroScript
int calls = 0;
int touch(double value)
{
	calls += 1;
	return (int)value;
}

int main()
{
	(void)touch(2.75);
	print(calls);
	return 0;
}
```

### Campos de caché `mutable`

Usa el modificador contextual `mutable` únicamente en un campo no estático de `struct` o `class` cuando un método `const` deba actualizar estado de implementación como una caché. No hace que el objeto sea escribible en general, no hace el código seguro para hilos y no puede combinarse con `const`, `static` ni con un campo de referencia.

```VeroScript
struct Label
{
	string source;
	mutable string cached;

	string text() const
	{
		if (cached == "")
		{
			cached = source;
		}
		return cached;
	}
};
```

### Cargas útiles portables de solo lectura

Usa calificadores `const` en dos niveles en lugar de un envoltorio de solo lectura (`readonly<T>` se eliminó en 0.5.1): `const S` protege una ranura de tipo valor, mientras que para un identificador de clase `const C` hace que el objeto apuntado sea de solo lectura, `C const` fija la ranura y `const C const` fija ambos.

Usa `const_cast<T>(value)` solo para retirar el `const` de la ranura exterior cuando la expresión de origen tiene el mismo tipo canónico que `T`. Nunca elimina el `const` a nivel de objeto de `const C`, y `cast<T>` ordinario conserva `const` deliberadamente.

Conserva la declaración de `Label` anterior y usa este `main` para el paso siguiente; la primera salida es `source`.

```VeroScript
int main()
{
	Label label = Label();
	label.source = "source";
	const Label published = label;
	print(published.text());

	// Deliberate outer-slot escape on a const value slot:
	Label copy = const_cast<Label>(published);
	copy.cached = "recomputed";
	return 0;
}
```

### Elegir entre `cast` y `try_cast`

Usa `cast<T>` cuando se requiera una conversión y un fallo en una conversión de referencia comprobada deba ser un error. Usa `try_cast<T>` cuando la relación pueda no cumplirse y quien llama deba inspeccionar un `optional<T>` en su lugar:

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

int main()
{
	Base value = Derived();
	optional<Derived> found = try_cast<Derived>(value);
	optional<Other> missing = try_cast<Other>(value);

	if (found.has_value())
	{
		print("derived");
	}
	if (!missing.has_value())
	{
		print("not compatible");
	}
	return 0;
}
```

`try_cast<T>` maneja conversiones primitivas, de enum con ámbito y de referencia/interfaz; no invoca constructores `explicit`. Consulta [Conversiones de tipos](../../../../../VeroScript/Resources/Docs/User/es-ES/language-reference/type-conversions.md) para ver todas las reglas de conversión.

`cast<T>` también puede invocar un operador de conversión definido por el usuario coincidente. `try_cast<T>` no invoca constructores ni operadores de conversión definidos por el usuario.

## Paso 3: describir comportamiento con una interfaz

```VeroScript
interface IReadable
{
	virtual int read() const = 0;
};

class Sensor : public IReadable
{
public:
	int value = 42;

	int read() const override
	{
		return value;
	}
};

int read_twice(IReadable value)
{
	return value.read() + value.read();
}

int main()
{
	Sensor sensor = Sensor();
	print(read_twice(sensor));
	return 0;
}
```

Una interfaz no crea objetos; establece lo que debe proporcionar una implementación. `read_twice` depende del contrato `IReadable` en lugar de un tipo concreto de sensor.

## Paso 4: definir un tipo utilitario estático

Usa `static class` o `static struct` cuando un tipo sea solo un contenedor con nombre para operaciones o constantes. Cada miembro declarado se trata como estático, de modo que los llamadores usan el nombre del tipo y `::` sin crear un objeto:

```VeroScript
public static class Math
{
	public int Base = 40;
	public int Add(int value)
	{
		return Math::Base + value;
	}
}

static struct Limits
{
	int MaxRetries = 3;
}

void main()
{
	print(Math::Add(2));
	print(Limits::MaxRetries);
}
```

Los tipos utilitarios estáticos no pueden construirse, heredarse ni declararse como tipos genéricos. No pueden contener constructores, destructores, miembros `using`, bloque de inicialización predeterminado, campos `mutable` ni modificadores de instancia como `virtual` y `const`. Usa una `class` o `struct` ordinaria cuando el tipo necesite estado por objeto o herencia.

## Elección práctica

- Usa un `struct` cuando resulten útiles copias por valor independientes.
- Usa una `class` cuando varias partes de un programa deban compartir identidad mutable.
- Usa una `interface` cuando los llamadores deban depender del comportamiento en lugar de una implementación concreta.
- Usa un tipo utilitario estático cuando no se necesite identidad de objeto ni estado de instancia.

## Ejercicios

1. Añade un método `move` a `Point`.
2. Añade `reset` a `Counter` y mantén `value` privado.
3. Crea una segunda implementación de `IReadable` llamada `FixedSensor`.

Consulta [Structs](../../../../../VeroScript/Resources/Docs/User/es-ES/language-basics/structs.md), [Clases](../../../../../VeroScript/Resources/Docs/User/es-ES/language-basics/classes.md) e [Interfaces](../../../../../VeroScript/Resources/Docs/User/es-ES/language-basics/interfaces.md). Un ejemplo combinado es [`examples/object_basics.vs`](../../../../../VeroScript/Resources/Scripts/examples/object_basics.vs).

Siguiente: [Referencias, retornos por referencia y capturas de lambdas](06-references-and-captures.md).

<!-- docs-navigation -->

---

[Tutoriales](../index.md)

Idioma: [en-US](../../en-US/language/05-structs-classes-and-interfaces.md) · [de-DE](../../de-DE/language/05-structs-classes-and-interfaces.md) · [es-ES](05-structs-classes-and-interfaces.md) · [fr-FR](../../fr-FR/language/05-structs-classes-and-interfaces.md) · [it-IT](../../it-IT/language/05-structs-classes-and-interfaces.md) · [ja-JP](../../ja-JP/language/05-structs-classes-and-interfaces.md) · [ko-KR](../../ko-KR/language/05-structs-classes-and-interfaces.md) · [pt-BR](../../pt-BR/language/05-structs-classes-and-interfaces.md) · [ru-RU](../../ru-RU/language/05-structs-classes-and-interfaces.md) · [zh-CN](../../zh-CN/language/05-structs-classes-and-interfaces.md) · [zh-TW](../../zh-TW/language/05-structs-classes-and-interfaces.md)
