# Interfaces

`interface` declara um conjunto de contratos de membro que structs ou classes podem implementar. Uma interface não pode ser instanciada diretamente, mas pode ser usada como parâmetro, tipo de retorno ou tipo de variável para acessar diferentes implementações de forma uniforme.

## Declarações de interface

Os métodos de interface são comumente declarados como métodos virtuais puros. Um método virtual puro deve usar `virtual` e terminar com `= 0;`:

```VeroScript
interface IReadable
{
	virtual int read() const = 0;
};
```

Um método virtual puro deve ser público. Sua lista de parâmetros, seu tipo de retorno e sua qualificação `const` formam juntos o contrato de implementação.

## Implementando uma interface

Uma struct ou classe nomeia a interface em sua lista de herança e fornece uma implementação de método correspondente:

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

Use `override` para tornar explícita a implementação de um método de interface. Uma classe ou struct que ainda possua um método virtual puro não implementado não pode ser instanciada como um objeto concreto.

Um tipo pode implementar múltiplas interfaces:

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

## Implementações padrão

Um método de interface também pode fornecer um corpo, formando uma implementação padrão. Um tipo implementador pode herdar essa implementação ou fornecer sua própria versão com `override`:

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

Um método padrão continua fazendo parte do contrato da interface; apenas um método virtual puro não implementado impede a instanciação concreta. Um tipo que sobrescreve ou um chamador externo pode invocar explicitamente a implementação padrão de uma interface específica usando `IDescribable::describe()` (dentro de um método de instância) ou `obj.IDescribable::describe()`, desde que o tipo estático do receptor implemente ou herde essa interface e exista um corpo padrão executável único.

## Herança de interfaces

Uma interface pode herdar de uma ou mais interfaces pai:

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

Um tipo que implementa `IResource` deve satisfazer todos os métodos virtuais puros declarados por ela e por suas interfaces pai. Todo tipo em uma lista de herança de interface deve ser ele próprio uma interface.

## Valores de interface e conversões

Converter uma struct para um tipo de interface cria a representação de valor da struct exigida pela interface; acessar esse valor de interface não modifica a struct original. Converter uma classe para uma interface preserva a identidade compartilhada do objeto de classe:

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

Copiar e chamar um valor de interface depende, portanto, da implementação subjacente: um valor de interface de struct segue semântica de valor, enquanto um valor de interface de classe segue semântica de handle de classe. Uma variável de interface não pode ser usada para construir um novo objeto de implementação.

Tipos aninhados, declarações locais, regras de acesso e argumentos genéricos segmentados são descritos em [Escopos de tipo](scope.md).

<!-- docs-navigation -->

---

[Documentação do usuário](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../../en-US/language-basics/interfaces.md) · [de-DE](../../de-DE/language-basics/interfaces.md) · [es-ES](../../es-ES/language-basics/interfaces.md) · [fr-FR](../../fr-FR/language-basics/interfaces.md) · [it-IT](../../it-IT/language-basics/interfaces.md) · [ja-JP](../../ja-JP/language-basics/interfaces.md) · [ko-KR](../../ko-KR/language-basics/interfaces.md) · [pt-BR](interfaces.md) · [ru-RU](../../ru-RU/language-basics/interfaces.md) · [zh-CN](../../zh-CN/language-basics/interfaces.md) · [zh-TW](../../zh-TW/language-basics/interfaces.md)
