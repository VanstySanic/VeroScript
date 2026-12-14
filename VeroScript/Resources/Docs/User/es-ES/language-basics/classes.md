# Clases

`class` define un tipo de usuario con identidad compartida. Los valores de clase son identificadores (handles), pueden ser nulos y admiten campos, métodos, constructores, destructores, herencia y métodos virtuales. A diferencia de una estructura, asignar una variable de clase normalmente copia el identificador del objeto en lugar del objeto en sí.

## Declaración y control de acceso

Una clase puede contener campos y funciones miembro. Los miembros de clase son `private` de forma predeterminada, por lo que conviene usar una sección `public` explícita para la interfaz expuesta a los llamadores:

```VeroScript
class Counter
{
	int value = 0;

public:
	void add(int amount)
	{
		value += amount;
	}

	int get() const
	{
		return value;
	}
};
```

Los miembros también pueden ser `protected` o `private`. Un especificador de acceso controla qué miembros son visibles para la clase, las clases derivadas y el código externo. `friend` puede conceder acceso adicional a una función o clase específica.

## Construcción y objetos nulos

Una clase puede declarar uno o más constructores. Una expresión de construcción crea un nuevo objeto de clase:

```VeroScript
class Counter
{
public:
	int value = 0;

	Counter(int initial)
	{
		value = initial;
	}
};

Counter counter = Counter(10);
```

Una lista de inicializadores de constructor puede invocar constructores de bases directas e inicializar campos de instancia directos antes del cuerpo del constructor. Las entradas de campos de la lista se inicializan en el orden de declaración de los campos. Una lista de inicializadores de constructor puede anular el inicializador predeterminado de declaración de un campo (incluidos los campos `const`), omitiendo la evaluación del valor predeterminado anulado; los campos omitidos siguen utilizando sus valores predeterminados. Consulta [Constantes](constants.md) para ver las reglas de los campos `const`.

Las clases no son agregados (a diferencia de los tipos `struct` que cumplen los requisitos), por lo que se inicializan a través de sus constructores. Las clases genéricas admiten la deducción de argumentos de plantilla de clase (CTAD) cuando los argumentos del constructor determinan los parámetros de tipo (por ejemplo, `Box b(42);` o `Box{42}` deduciendo `Box<int>`), y los constructores de clase pueden declarar un parámetro variádico tipado final (por ejemplo, `Counter(int... values)`).

Durante la construcción o destrucción, las llamadas virtuales sobre el objeto utilizan la implementación perteneciente al tipo cuyo constructor o destructor se está ejecutando en ese momento, incluidas las llamadas a través de funciones auxiliares o métodos vinculados. Un constructor base no llama a una sobrescritura de la parte derivada aún sin inicializar. Llamar a un método virtual puro sin implementación en esa fase produce un error en tiempo de ejecución. Una vez finalizada la construcción, el despacho dinámico ordinario utiliza el tipo derivado real.

Si la construcción falla, no se ejecuta el destructor del tipo fallido. Los miembros inicializados y las bases completadas se liberan en orden inverso al de construcción.

Un identificador de clase puede contener `nullptr`:

```VeroScript
Counter empty = nullptr;
if (empty == nullptr)
{
	print("empty");
}
```

Llamar a un miembro de instancia a través de un identificador nulo produce un error en tiempo de ejecución. Asegúrate de que un identificador apunte a un objeto válido antes de usarlo.

## Identidad compartida

Asignar una variable de clase a otra hace que ambas variables apunten al mismo objeto:

```VeroScript
class Box
{
public:
	int value = 0;

	void set(int next)
	{
		value = next;
	}
};

Box first = Box();
Box second = first;
second.set(10);

print(first.value);  // 10
```

Construye otro objeto cuando se requiera identidad independiente; no copies el identificador. Los campos de clase, los valores de clase en contenedores y los parámetros de clase siguen la misma semántica de identidad compartida.

## Objetos constantes y métodos de consulta

Una función miembro puede calificarse con `const`, lo que significa que no puede modificar miembros a través del objeto actual. Un objeto constante solo puede llamar a métodos válidos para objetos constantes:

```VeroScript
class Counter
{
public:
	int value = 0;

	int get() const
	{
		return value;
	}
};

const Counter counter = Counter();
print(counter.get());
```

Prefiere funciones miembro `const` para operaciones que solo inspeccionan el estado del objeto. No se puede llamar a una función miembro no `const` a través de un objeto `const`.

### Campos de implementación mutables

`mutable` es un especificador contextual de campo para un campo de instancia no estático de un `struct` o `class`. Permite que ese único campo se actualice desde una función miembro `const`:

```VeroScript
class Label
{
	string source;
	mutable string cached;

public:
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

`mutable` no hace escribible todo el objeto, no proporciona seguridad en hilos y no puede combinarse con `const`, `static` ni con un campo de referencia. Es contextual en lugar de estar reservado globalmente: fuera de una declaración de campo, `mutable` puede seguir usándose como un identificador ordinario donde la gramática lo permita.

## Herencia y métodos virtuales

Una clase puede heredar de una o más clases base e implementar interfaces. Usa `virtual` para métodos con despacho dinámico y `override` para hacer explícita la sobrescritura de un método base:

```VeroScript
class Base
{
public:
	virtual int value() const
	{
		return 1;
	}
};

class Derived : public Base
{
public:
	int value() const override
	{
		return 2;
	}
};

int main()
{
	Base object = Derived();
	print(object.value());
}
```

Una clase abstracta puede declarar un método virtual puro como `virtual int value() const = 0;`. Una clase con una ranura virtual pura sin implementar no puede instanciarse. Un destructor virtual garantiza la ruta de destrucción correcta cuando un objeto derivado se destruye a través de una identidad de clase base.

### Llamadas explícitas a métodos de ancestros

Para omitir el despacho dinámico en una llamada e invocar la implementación de un ancestro concreto, cualifica el nombre del método con el tipo del ancestro destino usando `::`:

```VeroScript
class A
{
public:
	virtual int value() const
	{
		return 1;
	}
};

class B : public A
{
public:
	int value() const override
	{
		return A::value() + 10;
	}
};

class C : public B
{
public:
	int fromA() const
	{
		return A::value(); // 1 (skips B)
	}

	int fromSuper() const
	{
		return Super::value(); // 11 (immediate base B)
	}
};

int main()
{
	C item = C();
	print(item.A::value()); // 1
	print(item.B::value()); // 11
	return 0;
}
```

- Dentro de un método de instancia, `A::f()` y `this.A::f()` invocan la implementación de `A` sobre el objeto actual. Fuera, usa `obj.A::f()` (o nombres de ancestros cualificados/genéricos como `obj.N::Base<int>::f()`).
- A diferencia de `Super::f()`, que siempre apunta a la clase base inmediata, la cualificación explícita de ancestro puede apuntar a cualquier clase base directa o indirecta alcanzable, o desambiguar la herencia múltiple (`Left::f()` frente a `Right::f()`).
- Solo la llamada cualificada en sí se enlaza estáticamente; las llamadas virtuales ordinarias realizadas dentro del método base elegido siguen despachándose dinámicamente sobre el objeto real.
- Si un tipo derivado también declara un campo con el mismo nombre que un tipo ancestro `A`, `obj.A.f()` accede al campo mientras que `obj.A::f()` se diagnostica como conflicto; introduce un alias de tipo (`using ParentA = A;`) y escribe `obj.ParentA::f()` para seleccionar la implementación del ancestro.

Las reglas completas de interfaces, acceso de herencia y herencia múltiple se describen en la documentación de [Interfaces](interfaces.md).

## Destructores

Una clase puede declarar un destructor como `~TypeName()`, que se ejecuta cuando termina el tiempo de vida del objeto. Un destructor también puede ser virtual o virtual puro. Cuando interviene la herencia, elige el diseño de destructor virtual según cómo se vaya a destruir el objeto.


## Definiciones fuera de la clase

Declara miembros en la clase y defínelos más adelante en el mismo módulo fuente usando `Type::member`. La definición debe coincidir con los tipos de parámetros y retorno declarados, los calificadores de referencia y `const`. Los constructores no tienen tipo de retorno. Son definiciones de código fuente; no dividas declaraciones e implementaciones en módulos de script enlazados independientemente.

```VeroScript
class Counter
{
public:
	Counter(int seed);
	int Add(int delta) const;
	int value;
};

Counter::Counter(int seed)
{
	this.value = seed;
}

int Counter::Add(int delta) const
{
	return this.value + delta;
}

void main()
{
	Counter counter = Counter(6);
	print(counter.Add(1));
}
```

Los tipos anidados, las declaraciones locales, las reglas de acceso y los argumentos genéricos segmentados se describen en [Ámbitos de tipo](scope.md).

## Campos autorreferenciales

Una clase genérica puede almacenar un identificador a su propia especialización. El campo puede comenzar como `nullptr`; asignar otro objeto preserva su identidad.

```VeroScript
class Node<T>
{
public:
	T value;
	Node<T> next = nullptr;
};
```

Los campos de estructura recursivos directos o mutuos almacenados por valor siguen siendo inválidos. La herencia cíclica y la expansión de plantillas no acotada también se rechazan; los límites de profundidad del compilador siguen aplicándose.

<!-- docs-navigation -->

---

[Documentación de usuario](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../../en-US/language-basics/classes.md) · [de-DE](../../de-DE/language-basics/classes.md) · [es-ES](classes.md) · [fr-FR](../../fr-FR/language-basics/classes.md) · [it-IT](../../it-IT/language-basics/classes.md) · [ja-JP](../../ja-JP/language-basics/classes.md) · [ko-KR](../../ko-KR/language-basics/classes.md) · [pt-BR](../../pt-BR/language-basics/classes.md) · [ru-RU](../../ru-RU/language-basics/classes.md) · [zh-CN](../../zh-CN/language-basics/classes.md) · [zh-TW](../../zh-TW/language-basics/classes.md)
