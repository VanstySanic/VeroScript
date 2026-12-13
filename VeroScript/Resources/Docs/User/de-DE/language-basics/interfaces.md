# Schnittstellen

`interface` deklariert eine Menge von Member-Verträgen, die Strukturen oder Klassen implementieren können. Eine Schnittstelle kann nicht direkt instanziiert werden, lässt sich jedoch als Parameter-, Rückgabe- oder Variablentyp verwenden, um einheitlich auf verschiedene Implementierungen zuzugreifen.

## Schnittstellendeklarationen

Schnittstellenmethoden werden üblicherweise als rein virtuelle Methoden deklariert. Eine rein virtuelle Methode muss `virtual` verwenden und mit `= 0;` enden:

```VeroScript
interface IReadable
{
	virtual int read() const = 0;
};
```

Eine rein virtuelle Methode muss `public` sein. Ihre Parameterliste, ihr Rückgabetyp und ihre `const`-Qualifizierung bilden zusammen den Implementierungsvertrag.

## Eine Schnittstelle implementieren

Eine Struktur oder Klasse nennt die Schnittstelle in ihrer Vererbungsliste und stellt eine passende Methodenimplementierung bereit:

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

Verwenden Sie `override`, um die Implementierung einer Schnittstellenmethode explizit zu machen. Eine Klasse oder Struktur, die noch eine nicht implementierte rein virtuelle Methode besitzt, kann nicht als konkretes Objekt instanziiert werden.

Ein Typ kann mehrere Schnittstellen implementieren:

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

## Standardimplementierungen

Eine Schnittstellenmethode kann auch einen Rumpf bereitstellen und damit eine Standardimplementierung bilden. Ein implementierender Typ kann diese Implementierung erben oder mit `override` eine eigene Version bereitstellen:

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

Eine Standardmethode bleibt Teil des Schnittstellenvertrags; nur eine nicht implementierte rein virtuelle Methode verhindert die konkrete Instanziierung. Ein überschreibender Typ oder ein externer Aufrufer kann die Standardimplementierung einer bestimmten Schnittstelle explizit mit `IDescribable::describe()` (innerhalb einer Instanzmethode) oder `obj.IDescribable::describe()` aufrufen, sofern der statische Empfängertyp diese Schnittstelle implementiert oder erbt und ein eindeutiger ausführbarer Standardrumpf existiert.

## Schnittstellenvererbung

Eine Schnittstelle kann von einer oder mehreren übergeordneten Schnittstellen erben:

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

Ein Typ, der `IResource` implementiert, muss alle rein virtuellen Methoden erfüllen, die von ihr und ihren übergeordneten Schnittstellen deklariert werden. Jeder Typ in einer Schnittstellen-Vererbungsliste muss selbst eine Schnittstelle sein.

## Schnittstellenwerte und Konvertierungen

Die Konvertierung einer Struktur in einen Schnittstellentyp erzeugt die für die Schnittstelle erforderliche Strukturwert-Darstellung; der Zugriff über diesen Schnittstellenwert ändert die ursprüngliche Struktur nicht. Die Konvertierung einer Klasse in eine Schnittstelle bewahrt hingegen die gemeinsame Identität des Klassenobjekts:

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

Das Kopieren und Aufrufen eines Schnittstellenwerts hängt daher von der zugrunde liegenden Implementierung ab: Ein Struktur-Schnittstellenwert folgt der Wertsemantik, während ein Klassen-Schnittstellenwert der Klassen-Handle-Semantik folgt. Eine Schnittstellenvariable kann nicht verwendet werden, um ein neues Implementierungsobjekt zu konstruieren.

Verschachtelte Typen, lokale Deklarationen, Zugriffsregeln und segmentierte generische Argumente sind unter [Typ-Gültigkeitsbereiche](scope.md) beschrieben.

<!-- docs-navigation -->

---

[Benutzerdokumentation](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../../en-US/language-basics/interfaces.md) · [de-DE](interfaces.md) · [es-ES](../../es-ES/language-basics/interfaces.md) · [fr-FR](../../fr-FR/language-basics/interfaces.md) · [it-IT](../../it-IT/language-basics/interfaces.md) · [ja-JP](../../ja-JP/language-basics/interfaces.md) · [ko-KR](../../ko-KR/language-basics/interfaces.md) · [pt-BR](../../pt-BR/language-basics/interfaces.md) · [ru-RU](../../ru-RU/language-basics/interfaces.md) · [zh-CN](../../zh-CN/language-basics/interfaces.md) · [zh-TW](../../zh-TW/language-basics/interfaces.md)
