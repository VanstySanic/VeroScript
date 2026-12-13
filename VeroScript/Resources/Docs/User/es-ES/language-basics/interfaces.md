# Interfaces

`interface` declara un conjunto de contratos de miembros que las estructuras o clases pueden implementar. Una interfaz no puede instanciarse directamente, pero puede usarse como parámetro, tipo de retorno o tipo de variable para acceder a distintas implementaciones de manera uniforme.

## Declaraciones de interfaz

Los métodos de interfaz suelen declararse como métodos virtuales puros. Un método virtual puro debe usar `virtual` y terminar con `= 0;`:

```VeroScript
interface IReadable
{
	virtual int read() const = 0;
};
```

Un método virtual puro debe ser público. Su lista de parámetros, su tipo de retorno y su calificación `const` forman conjuntamente el contrato de implementación.

## Implementación de una interfaz

Una estructura o clase nombra la interfaz en su lista de herencia y proporciona una implementación de método coincidente:

```VeroScript
interface IReadable
{
	virtual int read() const = 0;
};

class Counter : public IReadable
{
public:
	int value = 0;

	int read() const override
	{
		return value;
	}
};
```

Usa `override` para hacer explícita la implementación de un método de interfaz. Una clase o estructura que aún tenga un método virtual puro sin implementar no puede instanciarse como objeto concreto.

Un tipo puede implementar múltiples interfaces:

```VeroScript
interface IId
{
	virtual int id() const = 0;
};

interface IName
{
	virtual string name() const = 0;
};

class Person : public IId, public IName
{
public:
	int id() const override
	{
		return 42;
	}

	string name() const override
	{
		return "Ada";
	}
};
```

## Implementaciones predeterminadas

Un método de interfaz también puede proporcionar un cuerpo, formando una implementación predeterminada. Un tipo implementador puede heredar esa implementación o proporcionar su propia versión con `override`:

```VeroScript
interface IDescribable
{
	virtual string name() const = 0;

	string describe() const
	{
		return "name=" + name();
	}
};
```

Un método predeterminado sigue formando parte del contrato de la interfaz; solo un método virtual puro sin implementar impide la instanciación concreta. Un tipo que sobrescribe o un llamador externo puede invocar explícitamente la implementación predeterminada de una interfaz específica mediante `IDescribable::describe()` (dentro de un método de instancia) o `obj.IDescribable::describe()`, siempre que el tipo estático del receptor implemente o herede esa interfaz y exista un cuerpo predeterminado ejecutable único.

## Herencia de interfaces

Una interfaz puede heredar de una o más interfaces padre:

```VeroScript
interface IReadable
{
	virtual int read() const = 0;
};

interface IResource : IReadable
{
	virtual void close() = 0;
};
```

Un tipo que implemente `IResource` debe satisfacer todos los métodos virtuales puros declarados por ella y por sus interfaces padre. Todos los tipos en la lista de herencia de una interfaz deben ser a su vez interfaces.

## Valores de interfaz y conversiones

Convertir una estructura a un tipo de interfaz crea la representación de valor de estructura requerida por la interfaz; acceder a ese valor de interfaz no modifica la estructura original. Convertir una clase a una interfaz conserva la identidad compartida del objeto de clase:

```VeroScript
interface ICounter
{
	virtual void add(int amount) = 0;
};

struct ValueCounter : ICounter
{
	int value = 0;
	void add(int amount)
	{
		value += amount;
	}
};

class SharedCounter : ICounter
{
public:
	int value = 0;
	void add(int amount) override
	{
		value += amount;
	}
};
```

Por lo tanto, copiar e invocar un valor de interfaz depende de la implementación subyacente: un valor de interfaz de estructura sigue la semántica de valor, mientras que un valor de interfaz de clase sigue la semántica de identificador de clase. Una variable de interfaz no puede usarse para construir un nuevo objeto de implementación.

Los tipos anidados, las declaraciones locales, las reglas de acceso y los argumentos genéricos segmentados se describen en [Ámbitos de tipo](scope.md).

<!-- docs-navigation -->

---

[Documentación de usuario](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../../en-US/language-basics/interfaces.md) · [de-DE](../../de-DE/language-basics/interfaces.md) · [es-ES](interfaces.md) · [fr-FR](../../fr-FR/language-basics/interfaces.md) · [it-IT](../../it-IT/language-basics/interfaces.md) · [ja-JP](../../ja-JP/language-basics/interfaces.md) · [ko-KR](../../ko-KR/language-basics/interfaces.md) · [pt-BR](../../pt-BR/language-basics/interfaces.md) · [ru-RU](../../ru-RU/language-basics/interfaces.md) · [zh-CN](../../zh-CN/language-basics/interfaces.md) · [zh-TW](../../zh-TW/language-basics/interfaces.md)
