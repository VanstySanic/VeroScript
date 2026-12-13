# Интерфейсы

`interface` объявляет набор контрактов членов, которые могут реализовывать структуры или классы. Интерфейс нельзя инстанцировать напрямую, но его можно использовать как тип параметра, возвращаемого значения или переменной для единообразного доступа к разным реализациям.

## Объявления интерфейсов

Методы интерфейса обычно объявляются как чисто виртуальные методы. Чисто виртуальный метод должен использовать `virtual` и заканчиваться на `= 0;`:

```VeroScript
interface IReadable
{
	virtual int read() const = 0;
};
```

Чисто виртуальный метод должен быть публичным. Его список параметров, тип возвращаемого значения и квалификатор `const` вместе образуют контракт реализации.

## Реализация интерфейса

Структура или класс указывает интерфейс в своём списке наследования и предоставляет соответствующую реализацию метода:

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

Используйте `override`, чтобы сделать реализацию метода интерфейса явной. Класс или структура, у которых остаётся нереализованный чисто виртуальный метод, не могут быть инстанцированы как конкретный объект.

Тип может реализовывать несколько интерфейсов:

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

## Реализации по умолчанию

Метод интерфейса также может предоставлять тело, образуя реализацию по умолчанию. Реализующий тип может унаследовать эту реализацию или предоставить собственную версию с помощью `override`:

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

Метод по умолчанию остаётся частью контракта интерфейса; конкретному инстанцированию препятствует только нереализованный чисто виртуальный метод. Переопределяющий тип или внешний вызывающий код может явно вызвать реализацию по умолчанию конкретного интерфейса с помощью `IDescribable::describe()` (внутри метода экземпляра) или `obj.IDescribable::describe()`, при условии, что статический тип получателя реализует или наследует этот интерфейс и существует единственное исполняемое тело по умолчанию.

## Наследование интерфейсов

Интерфейс может наследовать от одного или нескольких родительских интерфейсов:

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

Тип, реализующий `IResource`, должен удовлетворять всем чисто виртуальным методам, объявленным в нём и его родительских интерфейсах. Каждый тип в списке наследования интерфейса сам должен быть интерфейсом.

## Значения интерфейсов и преобразования

Преобразование структуры к интерфейсному типу создаёт представление значения структуры, требуемое интерфейсом; доступ к этому значению интерфейса не изменяет исходную структуру. Преобразование класса к интерфейсу сохраняет разделяемую идентичность объекта класса:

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

Таким образом, копирование и вызов значения интерфейса зависят от нижележащей реализации: интерфейсное значение структуры следует семантике значений, а интерфейсное значение класса — семантике дескрипторов классов. Переменную интерфейса нельзя использовать для создания нового объекта реализации.

Вложенные типы, локальные объявления, правила доступа и сегментированные обобщённые аргументы описаны в разделе [Области видимости типов](scope.md).

<!-- docs-navigation -->

---

[Документация пользователя](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/ru-RU/index.md)

Язык: [en-US](../../en-US/language-basics/interfaces.md) · [de-DE](../../de-DE/language-basics/interfaces.md) · [es-ES](../../es-ES/language-basics/interfaces.md) · [fr-FR](../../fr-FR/language-basics/interfaces.md) · [it-IT](../../it-IT/language-basics/interfaces.md) · [ja-JP](../../ja-JP/language-basics/interfaces.md) · [ko-KR](../../ko-KR/language-basics/interfaces.md) · [pt-BR](../../pt-BR/language-basics/interfaces.md) · [ru-RU](interfaces.md) · [zh-CN](../../zh-CN/language-basics/interfaces.md) · [zh-TW](../../zh-TW/language-basics/interfaces.md)
