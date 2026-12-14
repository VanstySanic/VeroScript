# Estructuras

`struct` define un tipo de usuario con semántica de valor. Una estructura puede contener campos, métodos, constructores y destructores. También puede heredar de un tipo base o implementar interfaces. El propio objeto de estructura se copia por valor; cada campo sigue manteniendo la semántica de su propio tipo.

## Declaración y miembros

Una declaración de estructura consta de un nombre y una lista de miembros. Los miembros de una estructura son `public` de forma predeterminada:

```VeroScript
struct Point
{
	int x = 0;
	int y = 0;

	void translate(int dx, int dy)
	{
		this.x += dx;
		this.y += dy;
	}
};
```

Dentro de una función miembro, `this` hace referencia al objeto de estructura actual. Un miembro al que se puede acceder por su nombre sin cualificar también puede accederse como `this.member`.

Las estructuras admiten control de acceso `public`, `protected` y `private`. Aunque los miembros son públicos de forma predeterminada, usa un especificador de acceso explícito cuando deba restringirse el acceso:

```VeroScript
struct Account
{
public:
	int id = 0;

private:
	int balance = 0;
};
```

## Construcción e inicialización

Los campos pueden proporcionar expresiones de inicialización predeterminadas. Una estructura también puede declarar constructores; la construcción selecciona una sobrecarga según la lista de argumentos:

```VeroScript
struct Point
{
	int x = 0;
	int y = 0;

	Point()
	{
	}

	Point(int new_x, int new_y)
	{
		x = new_x;
		y = new_y;
	}
};

Point origin = Point();
Point point = Point(3, 4);
Point literal = Point{7, 8};
```

Una lista de inicializadores de constructor puede inicializar campos de instancia directos antes del cuerpo del constructor. Las entradas de campos de la lista se inicializan en el orden de declaración de los campos. Una lista de inicializadores de constructor puede anular el inicializador predeterminado de declaración de un campo (incluidos los campos `const`): la expresión predeterminada no se evalúa cuando se anula y los campos omitidos siguen utilizando sus valores predeterminados de declaración; consulta [Constantes](constants.md) para ver las reglas de los campos `const`. Un campo no puede aparecer más de una vez en la misma lista de inicializadores.

### Construcción agregada, designada y variádica

Una estructura `struct` que solo tiene campos públicos no estáticos, sin clases base, sin campos de referencia y sin constructores ni destructores declarados por el usuario es un **agregado** y admite tres formas adicionales de inicialización (todas evaluadas estrictamente de izquierda a derecha):

- **Inicialización agregada con llaves**: `Point p{3, 4};`, `Point p = {3, 4};` o `Point{3}` (los campos finales omitidos utilizan sus valores predeterminados de declaración). Las listas entre llaves rechazan conversiones de estrechamiento (por ejemplo, `int{3.25}` se rechaza).
- **Inicialización agregada con paréntesis**: `Point p(3, 4);` o `Point(3)`. La inicialización agregada con paréntesis sigue las reglas ordinarias de conversión implícita en lugar de las reglas de estrechamiento de las listas entre llaves.
- **Inicializadores designados**: `Point p{.x = 3, .y = 4};` o `Point{.y = 4};` inicializa los campos por nombre en orden de declaración. Los campos omitidos utilizan sus valores predeterminados (los valores predeterminados anulados no se evalúan). Se rechazan los nombres duplicados, los nombres fuera de orden, la mezcla de entradas posicionales y designadas en el mismo nivel y los designadores entre paréntesis.

Las estructuras y clases genéricas también admiten la **deducción de argumentos de plantilla de clase (CTAD)** (por ejemplo `Duo p(3, 4)` o `Duo{3, 4}` para `template<typename T> struct Duo { T x; T y; };`, y el tipo integrado `pair(1, "x")` / `pair{1, "x"}`), y los constructores pueden declarar un **parámetro variádico tipado** final como `S(int... xs)` (recopilado en un `array<int>`).

```VeroScript
struct Config
{
	int width = 800;
	int height = 600;
	bool fullscreen = false;
};

int main()
{
	Config a{.height = 720};
	Config b(1280, 600, true);
	assert(a.width == 800 && a.height == 720 && !a.fullscreen);
	assert(b.width == 1280 && b.height == 600 && b.fullscreen);
	return 0;
}
```

## Semántica de valor

Asignar una estructura copia su valor. Modificar un campo directo en la copia no cambia la estructura original:

```VeroScript
struct Counter
{
	int value = 0;
};

Counter first = Counter();
Counter second = first;
second.value = 10;

print(first.value);  // 0
print(second.value); // 10
```

La semántica de valor describe el objeto de estructura en sí. Si un campo es un `array<T>`, `map<K, V>` u otro tipo con identificador compartido, ese campo conserva su comportamiento de identificador compartido cuando se copia la estructura. Copia explícitamente el contenido del contenedor cuando necesites un contenedor independiente.

## Métodos y referencias

Un método de estructura puede leer o modificar el objeto actual. Usa un parámetro por referencia cuando una función deba modificar directamente la estructura del llamador:

```VeroScript
struct Point
{
	int x = 0;
	int y = 0;

	Point(int new_x, int new_y)
	{
		x = new_x;
		y = new_y;
	}

	void translate(int dx, int dy)
	{
		x += dx;
		y += dy;
	}
};

void reset(Point& point)
{
	point.x = 0;
	point.y = 0;
}

int main()
{
	Point point = Point{3, 4};
	point.translate(1, 2);
	reset(point);
	print("{}, {}", point.x, point.y);
	return 0;
}
```

Los parámetros ordinarios y la iteración por rango por valor crean copias de valor de la estructura. Los parámetros por referencia y la iteración por rango con referencias escriben directamente en el objeto original. Consulta [Referencias](references.md) para ver las reglas detalladas.

## Campos de implementación mutables

Un campo de estructura no estático puede marcarse como `mutable` cuando una función miembro `const` necesite actualizar un estado de implementación como una caché:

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

Solo el campo marcado recibe esta excepción. `mutable` no puede combinarse con `const`, `static` ni con un campo de referencia, y no es un mecanismo de sincronización.

## Herencia e interfaces

Una estructura puede heredar de una estructura base e implementar una o más interfaces:

```VeroScript
interface IReadable
{
	virtual int read() const = 0;
};

struct Counter : IReadable
{
	int value = 0;

	int read() const
	{
		return value;
	}
};
```

Convertir una estructura a un tipo de interfaz crea la representación de valor requerida por la interfaz. Mutar ese valor de interfaz no escribe de vuelta en la estructura original. La herencia de interfaces se trata en la página [Interfaces](interfaces.md); las restricciones genéricas se tratan en la página [Genéricos](generics.md).

## Miembros especiales predeterminados

```VeroScript
struct Record
{
	int value = 0;
	Record() = default;
	Record(const Record& other) = default;
	Record& operator=(const Record& other) = default;
	bool operator==(const Record& other) const = default;
	bool operator!=(const Record& other) const = default;
};
```

Una estructura puede solicitar construcción por copia, asignación e igualdad miembro a miembro. La construcción por copia no vuelve a ejecutar los inicializadores de campos. La asignación actualiza los subobjetos existentes y devuelve el objeto original por referencia. Un campo `const` o de referencia puede impedir que la asignación predeterminada esté disponible; la copia y la igualdad siguen siendo capacidades independientes.

Las clases pueden solicitar igualdad predeterminada mientras conservan la copia de identificador compartido. Las operaciones eliminadas o inaccesibles nunca recurren a una copia sin procesar. La construcción directa puede seleccionar un constructor de copia explícito; la inicialización implícita no puede. Los resultados recién construidos de un constructor no necesitan una copia adicional. No se introducen operaciones de movimiento en script.

Estas declaraciones utilizan ejecución Core, incluido el respaldo de VM en Mixed/JIT y Core AOT. La exportación independiente de código fuente a C++, C# y Python rechaza los miembros predeterminados no admitidos. Ejemplo: `default_special_members.vs`.

Los tipos anidados, las declaraciones locales, las reglas de acceso y los argumentos genéricos segmentados se describen en [Ámbitos de tipo](scope.md).

<!-- docs-navigation -->

---

[Documentación de usuario](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../../en-US/language-basics/structs.md) · [de-DE](../../de-DE/language-basics/structs.md) · [es-ES](structs.md) · [fr-FR](../../fr-FR/language-basics/structs.md) · [it-IT](../../it-IT/language-basics/structs.md) · [ja-JP](../../ja-JP/language-basics/structs.md) · [ko-KR](../../ko-KR/language-basics/structs.md) · [pt-BR](../../pt-BR/language-basics/structs.md) · [ru-RU](../../ru-RU/language-basics/structs.md) · [zh-CN](../../zh-CN/language-basics/structs.md) · [zh-TW](../../zh-TW/language-basics/structs.md)
