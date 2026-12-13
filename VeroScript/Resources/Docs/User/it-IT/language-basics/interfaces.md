# Interfacce

`interface` dichiara un insieme di contratti di membri che struct o classi possono implementare. Un'interfaccia non può essere istanziata direttamente, ma può essere usata come parametro, tipo di ritorno o tipo di variabile per accedere in modo uniforme a implementazioni diverse.

## Dichiarazioni di interfaccia

I metodi di un'interfaccia sono comunemente dichiarati come metodi virtuali puri. Un metodo virtuale puro deve usare `virtual` e terminare con `= 0;`:

```VeroScript
interface IReadable
{
	virtual int read() const = 0;
};
```

Un metodo virtuale puro deve essere pubblico. La lista dei parametri, il tipo di ritorno e la qualificazione `const` formano insieme il contratto di implementazione.

## Implementare un'interfaccia

Una struct o una classe indica l'interfaccia nella propria lista di ereditarietà e fornisce un'implementazione di metodo corrispondente:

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

Usa `override` per rendere esplicita l'implementazione di un metodo di interfaccia. Una classe o struct che conserva ancora un metodo virtuale puro non implementato non può essere istanziata come oggetto concreto.

Un tipo può implementare più interfacce:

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

## Implementazioni predefinite

Un metodo di interfaccia può anche fornire un corpo, formando un'implementazione predefinita. Un tipo che implementa l'interfaccia può ereditare quell'implementazione o fornire la propria versione con `override`:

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

Un metodo predefinito rimane parte del contratto dell'interfaccia; solo un metodo virtuale puro non implementato impedisce l'istanziazione concreta. Un tipo che esegue l'override o un chiamante esterno può invocare esplicitamente l'implementazione predefinita di una specifica interfaccia usando `IDescribable::describe()` (all'interno di un metodo di istanza) oppure `obj.IDescribable::describe()`, purché il tipo statico del ricevitore implementi o erediti quell'interfaccia ed esista un unico corpo predefinito eseguibile.

## Ereditarietà delle interfacce

Un'interfaccia può ereditare da una o più interfacce padre:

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

Un tipo che implementa `IResource` deve soddisfare tutti i metodi virtuali puri dichiarati da essa e dalle sue interfacce padre. Ogni tipo nella lista di ereditarietà di un'interfaccia deve essere a sua volta un'interfaccia.

## Valori interfaccia e conversioni

Convertire una struct in un tipo interfaccia crea la rappresentazione per valore della struct richiesta dall'interfaccia; accedere a quel valore interfaccia non modifica la struct originale. Convertire una classe in un'interfaccia preserva l'identità condivisa dell'oggetto classe:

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

La copia e la chiamata su un valore interfaccia dipendono quindi dall'implementazione sottostante: un valore interfaccia basato su struct segue la semantica per valore, mentre uno basato su classe segue la semantica degli handle di classe. Una variabile interfaccia non può essere usata per costruire un nuovo oggetto di implementazione.

I tipi annidati, le dichiarazioni locali, le regole di accesso e gli argomenti generici segmentati sono descritti in [Scope dei tipi](scope.md).

<!-- docs-navigation -->

---

[Documentazione utente](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../../en-US/language-basics/interfaces.md) · [de-DE](../../de-DE/language-basics/interfaces.md) · [es-ES](../../es-ES/language-basics/interfaces.md) · [fr-FR](../../fr-FR/language-basics/interfaces.md) · [it-IT](interfaces.md) · [ja-JP](../../ja-JP/language-basics/interfaces.md) · [ko-KR](../../ko-KR/language-basics/interfaces.md) · [pt-BR](../../pt-BR/language-basics/interfaces.md) · [ru-RU](../../ru-RU/language-basics/interfaces.md) · [zh-CN](../../zh-CN/language-basics/interfaces.md) · [zh-TW](../../zh-TW/language-basics/interfaces.md)
