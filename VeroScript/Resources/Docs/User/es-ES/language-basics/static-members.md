# Miembros estáticos

Un miembro declarado con `static` pertenece al propio tipo en lugar de a una instancia de objeto concreta. Un campo estático tiene una única ubicación de almacenamiento a nivel de tipo, y un método estático no necesita un objeto receptor.

## Tipos utilitarios estáticos

`static class` y `static struct` declaran contenedores utilitarios no instanciables. Cada campo y método declarado en su interior se trata como estático y se accede mediante el nombre del tipo y `::`:

```VeroScript
public static class Math
{
	public double Square(double value)
	{
		return value * value;
	}
}

static struct Limits
{
	int MaxRetries = 3;
}

void main()
{
	print(Math::Square(4.0));
	print(Limits::MaxRetries);
}
```

Una clase estática o estructura estática no puede construirse ni usarse como tipo base. No puede ser genérica, declarar constructores o destructores, declarar miembros `using` ni contener un bloque de inicialización predeterminada. Sus campos no pueden ser `mutable` y sus métodos no pueden usar modificadores de instancia como `virtual`, `override`, `final`, virtual puro o `const`. Las secciones de acceso siguen aplicándose: una clase estática sigue el acceso predeterminado de clase, mientras que una estructura estática sigue el acceso predeterminado de estructura. Usa un `class` o `struct` ordinario cuando el tipo necesite instancias, herencia o estado de instancia.

## Campos estáticos

Accede a un campo estático mediante el nombre del tipo y `::`. El campo `Total` siguiente lo comparten todas las instancias de `Counter`:

```VeroScript
class Counter
{
public:
	static int Total = 0;
	int id;

	Counter()
	{
		Counter::Total = Counter::Total + 1;
		id = Counter::Total;
	}
};

Counter first = Counter();
Counter second = Counter();
print("{} {}", first.id, Counter::Total);
```

Los campos estáticos siguen sujetos al control de acceso. Declara un campo en una sección `public` cuando código externo al tipo deba acceder a él.

## Métodos estáticos

Llama a un método estático a través del nombre del tipo sin crear un objeto para la llamada:

```VeroScript
class Counter
{
public:
	static int Total = 0;

	static int Peek()
	{
		return Counter::Total;
	}
};

int current = Counter::Peek();
```

Un método estático no tiene un objeto de instancia implícito, por lo que no puede acceder directamente a campos no estáticos ni llamar a miembros que dependan de una instancia. Pasa un objeto explícitamente cuando se necesite un miembro de instancia:

```VeroScript
class Formatter
{
public:
	string prefix;

	static string with_prefix(Formatter formatter, string value)
	{
		return formatter.prefix + value;
	}
};
```

## Miembros estáticos en tipos genéricos

Cada instancia de tipo concreto de un tipo genérico tiene almacenamiento estático independiente. Por ejemplo, `Box<int>::Count` y `Box<string>::Count` son valores separados:

```VeroScript
class Box<T>
{
public:
	static int Count = 0;
	T value;
};

Box<int>::Count = Box<int>::Count + 1;
Box<string>::Count = Box<string>::Count + 1;
```

Al usar un miembro estático, prefiere cualificarlo con el nombre completo del tipo. Esto deja claro que el miembro pertenece al tipo y no a una instancia de objeto.

## Valores predeterminados de miembros e inicialización

El valor predeterminado de un campo de instancia se evalúa durante la construcción normal de esa instancia. Puede llamar a un método estático declarado más adelante en su propietario, incluido un propietario genérico, y lee el valor estático actual en lugar de una instantánea capturada en compilación. Construir otra instancia no reinicia los campos estáticos del tipo. Siguen aplicándose las reglas de control de acceso, constancia e inicialización del constructor.

```VeroScript
class Sample<T>
{
public:
	static int Seed = 7;
	T snapshot = Sample<T>::Read();

	static T Read()
	{
		return cast<T>(Sample<T>::Seed);
	}
};

int main()
{
	Sample<int> first = Sample<int>();
	Sample<int>::Seed = 11;
	Sample<int> second = Sample<int>();
	print(first.snapshot);
	print(second.snapshot);
	print(first.snapshot);
	return 0;
}
```

La salida es `7`, `11`, `7`, en líneas separadas.

Dentro de un tipo genérico o anidado, su propio nombre léxico se refiere a la especialización actual y conserva los argumentos de tipo o valor envolventes. Los argumentos envolventes explícitos, como `Outer<int>::Inner`, permanecen explícitos. Un alias del mismo tipo concreto comparte su almacenamiento estático. Un valor local con el mismo nombre sigue siendo un valor en expresiones, y un `::` inicial sigue seleccionando el ámbito raíz; consulta [Ámbito](scope.md).

Los campos estáticos de tipo se inicializan como parte del arranque del módulo en cada estado de ejecución; esto difiere de la inicialización al primer alcance de una estática local de función. Las dependencias estáticas genéricas identificables se preparan antes de su inicializador consumidor. Almacenar simplemente una lambda no llama a su cuerpo, y un campo anulable o un contenedor vacío no construye sus valores de elemento. No trates esto como inicialización diferida arbitraria ni como un orden total de tipos no relacionados: mantén las dependencias simples y realiza los efectos secundarios sensibles al orden explícitamente en `main`.

<!-- docs-navigation -->

---

[Documentación de usuario](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../../en-US/language-basics/static-members.md) · [de-DE](../../de-DE/language-basics/static-members.md) · [es-ES](static-members.md) · [fr-FR](../../fr-FR/language-basics/static-members.md) · [it-IT](../../it-IT/language-basics/static-members.md) · [ja-JP](../../ja-JP/language-basics/static-members.md) · [ko-KR](../../ko-KR/language-basics/static-members.md) · [pt-BR](../../pt-BR/language-basics/static-members.md) · [ru-RU](../../ru-RU/language-basics/static-members.md) · [zh-CN](../../zh-CN/language-basics/static-members.md) · [zh-TW](../../zh-TW/language-basics/static-members.md)
