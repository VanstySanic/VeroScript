# Genéricos

Los genéricos permiten que un tipo o función utilice parámetros de tipo y de valor en su declaración y sustituya argumentos concretos en los puntos de uso. VeroScript admite estructuras, clases, interfaces y funciones genéricas, junto con restricciones de interfaz `where`, restricciones en tiempo de compilación `requires (...)` finales y declaraciones reutilizables `concept`.

## Tipos genéricos

Declara parámetros de tipo entre corchetes angulares después del nombre del tipo:

```VeroScript
class Duo<T, U = int>
{
public:
	T first;
	U second;

	Duo(T first_value, U second_value)
	{
		first = first_value;
		second = second_value;
	}
};

Duo<string> text_pair = Duo<string>("score", 10);
Duo<int, string> number_pair = Duo<int, string>(10, "points");
```

Los parámetros de tipo finales pueden tener tipos predeterminados, y un valor predeterminado puede hacer referencia a un parámetro de tipo anterior. Los argumentos de tipo explícitos forman un prefijo; los argumentos posteriores pueden deducirse a partir del contexto o de los argumentos de la llamada. Las clases genéricas, las estructuras y el tipo integrado `pair` también admiten la **deducción de argumentos de plantilla de clase (CTAD)** a partir de argumentos de constructor o de agregado (por ejemplo, `Duo("score", 10)` deduce `Duo<string, int>`, y `pair(1, "x")` / `pair{1, "x"}` deduce `pair<int, string>`).

## Funciones genéricas

Declara parámetros de tipo de función después del nombre de la función:

```VeroScript
T identity<T>(T value)
{
	return value;
}

string text = identity<string>("VeroScript");
int number = identity(42);
```

Cuando los argumentos proporcionan suficiente información, los argumentos de tipo pueden omitirse. Proporciónalos explícitamente cuando deba seleccionarse un tipo concreto.

`template<T>` es otra escritura legible para una declaración genérica. Sigue las mismas reglas genéricas que un nombre de tipo o función seguido de `<T>`:

```VeroScript
template<T>
T identity_again(T value)
{
	return value;
}
```

## Restricciones de tipo

Usa `where` para exigir un contrato de interfaz a un parámetro de tipo:

```VeroScript
interface IReadable
{
	virtual int read() const = 0;
};

T read_once<T>(T value) where T : IReadable
{
	return value;
}
```

Un parámetro de tipo puede tener múltiples restricciones de interfaz:

```VeroScript
T describe<T>(T value) where T : IReadable, IName
{
	return value;
}
```

Las restricciones se comprueban en tiempo de compilación. Un tipo concreto utilizado para llamar a una función genérica o instanciar un tipo genérico debe cumplir todas las restricciones declaradas.

Puede usarse un alias de tipo de interfaz o una cadena de alias como restricción: tras `using Readable = IReadable;`, escribe `where T : Readable`. También se admiten alias a interfaces genéricas concretas como `IBox<int>`. El alias se resuelve en el módulo de la declaración y el argumento concreto debe seguir implementando la interfaz resultante.

## Restricciones en tiempo de compilación (`requires`), `concept` e `if constexpr`

VeroScript separa las restricciones de interfaz, las restricciones booleanas en tiempo de compilación, los conceptos estructurales reutilizables y la ramificación en tiempo de compilación dentro del cuerpo:

| Construcción | Función | Ejemplo |
| --- | --- | --- |
| `template<...>` o `<...>` tras el nombre | Declara parámetros de plantilla de tipo y de valor | `template<T, int N>` o `readBlock<T, int N>` |
| `template<Concept T>` | Abreviatura de restricción de concepto de un parámetro | `template<Addable T>` o `combine<Addable T>` |
| `where` | Exige conformidad con una interfaz | `where T : IReader` |
| `requires (...)` | Filtra un candidato mediante una expresión `bool` en tiempo de compilación | `requires (N > 0 && N <= 64)` |
| `concept` | Nombra una restricción o comprobación de expresión reutilizable en tiempo de compilación | `concept Readable<T> = requires(T x) { x.read(); };` |
| `if constexpr (...)` | Selecciona una rama en tiempo de compilación dentro de un cuerpo ya elegido | `if constexpr (std::Hashable<T>) { ... }` |

### Cláusulas `requires (...)` finales

Las funciones libres genéricas, las plantillas de método, las clases genéricas, las estructuras y las interfaces aceptan una cláusula `requires` final opcional después de `where` (y después de los calificadores de método o la lista de herencia):

```VeroScript
interface IReader
{
	virtual int read(int size) = 0;
};

class Reader : public IReader
{
public:
	int read(int size) override
	{
		return size;
	}
};

template<T, int N>
int readBlock(T input)
	where T : IReader
	requires (N > 0 && N <= 64)
{
	return input.read(N);
}

int main()
{
	print(readBlock<Reader, 16>(Reader())); // 16
	return 0;
}
```

- La condición debe evaluarse a un `bool` en tiempo de compilación (los enteros no se convierten implícitamente). Se aplica la evaluación en cortocircuito estándar (`&&`, `||`, `!`), por lo que `requires (N != 0 && 64 / N > 0)` se evalúa de forma segura a `false` cuando `N == 0`.
- Cuando toda la condición es una única referencia de concepto, pueden omitirse los paréntesis exteriores (`requires Readable<T>`).
- Las restricciones se comprueban en orden: primero `where`, después las abreviaturas de concepto en la lista de parámetros de izquierda a derecha y por último el `requires` final. Una restricción `false` descarta al candidato sin instanciar su cuerpo, lo que permite seleccionar otras sobrecargas viables.
- **Límites de alcance v1**: actualmente no se admiten cláusulas `requires` prefijo independientes, restricciones en plantillas de alias, restricciones en declaraciones no plantilla ni declarar dos sobrecargas con firma por lo demás idéntica diferenciadas únicamente por distintas cláusulas `requires`.

### Declaraciones `concept` y comprobaciones `requires(T x) { ... }`

Usa `concept` para nombrar restricciones reutilizables sobre parámetros de tipo o valor. Una expresión `requires(params) { ... }` comprueba si las expresiones son válidas y opcionalmente verifica su tipo de resultado exacto con `{ expr } -> ExpectedType;`:

```VeroScript
template<T>
concept Addable = requires(T a, T b)
{
	a + b;
};

template<T>
concept ClosedAddable = requires(T a, T b)
{
	{ a + b } -> T;
};

template<Addable T>
T sum_two(T a, T b)
{
	return a + b;
}

int main()
{
	print(sum_two(20, 22)); // 42
	if constexpr (ClosedAddable<int>)
	{
		print("closed");
	}
	return 0;
}
```

- Se admiten tanto `template<T> concept Name = ...;` como `concept Name<T> = ...;`.
- `concept` y `requires` son palabras clave contextuales: las funciones, variables o tipos ordinarios llamados `concept` o `requires` siguen siendo válidos fuera de posiciones de restricción.
- Las pruebas de concepto verifican la validez de las expresiones y el acceso sin ejecutar constructores, métodos ni callbacks del anfitrión.
- Para los conceptos integrados de clave de contenedor (`std::Equatable<T>` y `std::Hashable<K>`), consulta [Contenedores](containers.md). Para consultas y transformaciones de tipos en tiempo de compilación (`std::traits`), consulta [Rasgos de tipo en tiempo de compilación](../standard-library/traits.md).

## Paquetes de parámetros variádicos y expresiones de plegado

Las declaraciones de plantilla admiten **paquetes de parámetros** finales para tipos (`typename... Ts`, `class... Ts`, `Concept... Ts` o `<Ts...>` tras el nombre), valores en tiempo de compilación (`int... Ns`) y parámetros de función (`Ts... args`, `Ts&... refs`):

- **Tamaño y expansión de paquetes**: `sizeof...(Ts)` y `sizeof...(args)` evalúan al recuento de elementos en tiempo de compilación. Los patrones seguidos de `...` se expanden elemento por elemento (por ejemplo `forward(args...)`, `array<int>{args...}` o `Point{xs, ys}...`).
- **Cuatro formas de expresiones de plegado** (siempre entre paréntesis):
  - Plegado unario por la izquierda: `(... op pack)` — p. ej., `(... - xs)` para `10, 3, 2` da `((10 - 3) - 2) == 5`.
  - Plegado unario por la derecha: `(pack op ...)` — p. ej., `(xs - ...)` para `10, 3, 2` da `(10 - (3 - 2)) == 9`.
  - Plegado binario por la izquierda: `(init op ... op pack)` — p. ej., `(20 - ... - xs)` da `(((20 - 10) - 3) - 2) == 5`.
  - Plegado binario por la derecha: `(pack op ... op init)` — p. ej., `(xs - ... - 20)` da `(10 - (3 - (2 - 20))) == -11`.
- **Paquetes vacíos**: `&&` unario se pliega a `true`, `||` unario se pliega a `false`, los plegados binarios evalúan `init` una vez y los plegados aritméticos unarios vacíos se rechazan.
- **Distinción respecto a variádicos tipados**: Un variádico tipado homogéneo `int... xs` recopila argumentos en un `array<int>` (y no admite `xs...` ni `sizeof...(xs)`), mientras que un paquete de parámetros de plantilla `Ts... xs` expande cada argumento heterogéneo de forma independiente.

```VeroScript
template<typename... Ts>
auto left_sub(Ts... xs)
{
	return (... - xs);
}

template<typename... Ts>
auto right_sub(Ts... xs)
{
	return (xs - ...);
}

template<typename... Ts>
int count_args(Ts... xs)
{
	return sizeof...(xs);
}

int main()
{
	assert(left_sub(10, 3, 2) == 5);
	assert(right_sub(10, 3, 2) == 9);
	assert(count_args(1, "a", true) == 3);
	assert(count_args() == 0);
	return 0;
}
```

## Miembros genéricos e interfaces

Un tipo genérico puede heredar una interfaz o un tipo base genérico, y una interfaz puede tener a su vez parámetros de tipo:

```VeroScript
interface IBox<T>
{
	virtual T get() const = 0;
};

class Box<T> : public IBox<T>
{
public:
	T value;

	T get() const override
	{
		return value;
	}
};
```

Los miembros de una declaración genérica siguen cumpliendo las reglas normales de control de acceso, métodos virtuales, sobrecargas y miembros estáticos. Los miembros estáticos genéricos tienen almacenamiento independiente para cada tipo concreto; consulta [Miembros estáticos](static-members.md).

## Límites para parámetros de tipo

Un parámetro de tipo solo puede utilizarse con operaciones que el compilador pueda establecer a partir de su declaración. Añade una restricción `where` antes de llamar a un método de interfaz o acceder a un miembro restringido; no dependas de miembros implícitos no declarados.

El acceso estático cualificado como `T::member` se comprueba tras sustituir el tipo concreto: ese tipo debe proporcionar el campo o método estático accesible correspondiente. Siguen aplicándose las reglas de acceso, sobrecarga y `const`/referencia. Consulta [Miembros estáticos](static-members.md) para ver ejemplos con tipos propios, alias y valores predeterminados de campo.

Los tipos anidados, las declaraciones locales, las reglas de acceso y los argumentos genéricos segmentados se describen en [Ámbitos de tipo](scope.md).

## Plantillas de método y parámetros de valor

`T`, `typename T` y `class T` declaran parámetros de tipo. Los métodos de instancia, los métodos estáticos y los auxiliares de interfaz no virtuales con cuerpo pueden tener sus propios parámetros de plantilla. Los parámetros internos no pueden ocultar parámetros envolventes. Las plantillas de método no pueden ser `virtual`, `override` ni `final`.

```VeroScript
template<typename T>
class Box
{
public:
	template<class U = T>
	U echo(U value)
	{
		return value;
	}
};

template<typename T, int Count = 4>
struct Buffer
{
	T values[Count];
	int capacity() const { return Count; }
};
```

Los parámetros de valor aceptan `bool`, enteros de ancho fijo y enumeraciones de script o de anfitrión registradas. Su tipo puede depender de un parámetro de tipo anterior: `template<typename T, T Value>`. Los valores son constantes inmutables en tiempo de compilación. Se admiten expresiones escalares puras, conversiones comprobadas, miembros de enumeración e inicializadores `const` evaluables; pueden evaluarse [funciones `constexpr`](../language-reference/constexpr.md) cualificadas; otras funciones y callbacks del anfitrión no se ejecutan. El desbordamiento, la división por cero, los valores fuera de rango y las identidades de enumeración incompatibles son errores. Las extensiones de arreglos fijos se comprueban tras la sustitución.

Después del primer valor predeterminado, todos los parámetros propios restantes necesitan valores predeterminados. Los valores predeterminados se enlazan en el contexto de la declaración y pueden hacer referencia a parámetros envolventes o anteriores. Las llamadas aplican los argumentos prefijo explícitos, infieren a partir de la estructura de tipos de los argumentos y luego rellenan los valores predeterminados. Los valores de argumentos en tiempo de ejecución no deducen parámetros de valor.

`box.echo<string>("x")` selecciona explícitamente plantillas; `box.echo("x")` permite inferencia. `f<>()` considera únicamente plantillas. Primero se compara la calidad de conversión; los candidatos ordinarios ganan en conversiones iguales. La ordenación posterior utiliza especialización estructural demostrable; en caso contrario la llamada es ambigua. La búsqueda de tipos prefiere la aridad total propia exacta antes de completar con valores predeterminados; varias declaraciones completables por defecto resultan ambiguas.

`identity<int>`, `box.echo<string>` y las referencias a métodos estáticos forman invocables; una firma destino explícita `fn(...) -> ...` puede ayudar a la inferencia. Los nombres de cadena dinámicos nunca instancian plantillas de método abiertas. Las definiciones fuera de clase utilizan un encabezado de plantilla para cada propietario genérico y para el método, asociando parámetros por posición sin repetir valores predeterminados.

Consulta [method_templates.vs](../../../../Scripts/examples/method_templates.vs), [value_template_parameters.vs](../../../../Scripts/examples/value_template_parameters.vs) y [template_methods_main.vs](../../../../Scripts/examples/template_methods_main.vs). Estas características usan Core VM/Mixed/JIT o Core AOT; los exportadores de código fuente independientes diagnostican las plantillas no admitidas antes de generar la salida. Las bibliotecas compiladas conservan declaraciones abiertas para nuevos argumentos del consumidor sin necesidad del código fuente original. La reflexión de declaraciones abiertas no instancia cuerpos ejecutables.

<!-- docs-navigation -->

---

[Documentación de usuario](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../../en-US/language-basics/generics.md) · [de-DE](../../de-DE/language-basics/generics.md) · [es-ES](generics.md) · [fr-FR](../../fr-FR/language-basics/generics.md) · [it-IT](../../it-IT/language-basics/generics.md) · [ja-JP](../../ja-JP/language-basics/generics.md) · [ko-KR](../../ko-KR/language-basics/generics.md) · [pt-BR](../../pt-BR/language-basics/generics.md) · [ru-RU](../../ru-RU/language-basics/generics.md) · [zh-CN](../../zh-CN/language-basics/generics.md) · [zh-TW](../../zh-TW/language-basics/generics.md)
