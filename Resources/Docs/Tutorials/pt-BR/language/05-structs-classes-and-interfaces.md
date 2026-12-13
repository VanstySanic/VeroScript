# 05: Structs, classes e interfaces

Este tutorial usa um pequeno exemplo de objeto legível para comparar três tipos definidos pelo usuário: structs para valores, classes para identidade compartilhada e interfaces para comportamento substituível.

## Passo 1: represente um valor com uma struct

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

Uma struct normalmente representa um grupo de valores. Atribuir uma struct a outra variável é normalmente entendido como cópia de valor, o que funciona bem para coordenadas, configurações e pequenos registros.

## Passo 2: represente identidade compartilhada com uma class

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

Isso imprime `15` porque `first` e `second` referem-se ao mesmo objeto de classe. Uma atribuição de classe copia a identidade do objeto, não um objeto independente. Construa outro objeto quando precisar de estado separado.

Membros de classe são privados por padrão, portanto o exemplo usa `public:` para o construtor e os membros. Em um programa maior, mantenha os campos privados quando os chamadores deverem usar operações controladas.

### Construtores de conversão e `explicit`

Um construtor não `explicit` com um único parâmetro por valor pode participar de uma conversão implícita. Marque-o como `explicit` quando a construção deva ocorrer apenas por construção direta ou `cast<T>`:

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

`UserId invalid = 9;` é rejeitado. Isso mantém a resolução de sobrecargas previsível e evita construções acidentais de wrappers.

`(T)expression` é açúcar sintático para `cast<T>(expression)` e segue exatamente as mesmas regras de conversão:

```VeroScript
double b = 3.75;
int a = (int)b;
int same = cast<int>(b);
```

Prefira `cast<T>` quando um nome simples de tipo do usuário puder ser confundido com uma expressão de valor que o sombreia. `(void)expression;` é um descarte explícito de resultado válido apenas como instrução. Ele avalia a expressão uma vez, preserva efeitos colaterais e falhas em tempo de execução e descarta o resultado; uma instrução comum `expression;` tem o mesmo comportamento em tempo de execução. Essa forma também é válida em um inicializador `for`, mas `(void)expression` não pode ser usado como valor aninhado ou argumento de função.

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

### Campos de cache `mutable`

Use o modificador contextual `mutable` apenas em um campo não estático de `struct` ou `class` quando um método `const` precisar atualizar estado de implementação como um cache. Ele não torna o objeto gravável em geral, não torna o código seguro para threads e não pode ser combinado com `const`, `static` ou um campo de referência.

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

### Cargas úteis portáveis somente leitura

Use qualificadores `const` em dois níveis em vez de um wrapper somente leitura (`readonly<T>` foi removido na 0.5.1): `const S` protege um slot de tipo de valor, enquanto para um handle de classe `const C` torna o objeto apontado somente leitura, `C const` fixa o slot e `const C const` fixa ambos.

Use `const_cast<T>(value)` apenas para remover o `const` do slot externo quando a expressão de origem tiver o mesmo tipo canônico de `T`. Ele nunca remove o `const` em nível de objeto de `const C`, e `cast<T>` comum preserva `const` deliberadamente.

Mantenha a declaração `Label` acima e use este `main` para o próximo passo; a primeira saída é `source`.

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

### Escolhendo entre `cast` e `try_cast`

Use `cast<T>` quando uma conversão for obrigatória e uma conversão verificada de referência que falhar deva gerar erro. Use `try_cast<T>` quando a relação puder não se sustentar e o chamador dever inspecionar um `optional<T>` em vez disso:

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

`try_cast<T>` trata conversões primitivas, de enum com escopo e de referência/interface; ele não invoca um construtor `explicit`. Consulte [Conversões de tipo](../../../../../VeroScript/Resources/Docs/User/pt-BR/language-reference/type-conversions.md) para as regras completas de conversão.

`cast<T>` também pode solicitar um operador de conversão definido pelo usuário correspondente. `try_cast<T>` não invoca construtores nem operadores de conversão definidos pelo usuário.

## Passo 3: descreva comportamento com uma interface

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

Uma interface não cria objetos; ela declara o que uma implementação deve fornecer. `read_twice` depende do contrato `IReadable` em vez de um único tipo concreto de sensor.

## Passo 4: defina um tipo utilitário estático

Use `static class` ou `static struct` quando um tipo for apenas um contêiner nomeado para operações ou constantes. Todo membro declarado é tratado como estático, de modo que os chamadores usam o nome do tipo e `::` sem criar um objeto:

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

Tipos utilitários estáticos não podem ser construídos, herdados nem declarados como tipos genéricos. Eles não podem conter construtores, destrutores, membros `using`, bloco de inicialização padrão, campos `mutable` ou modificadores de instância como `virtual` e `const`. Use uma `class` ou `struct` comum quando o tipo precisar de estado por objeto ou herança.

## Uma escolha prática

- Use uma `struct` quando cópias de valor independentes forem úteis.
- Use uma `class` quando várias partes de um programa precisarem compartilhar identidade mutável.
- Use uma `interface` quando os chamadores deverem depender de comportamento em vez de uma implementação concreta.
- Use um tipo utilitário estático quando não houver necessidade de identidade de objeto nem estado de instância.

## Exercícios

1. Adicione um método `move` a `Point`.
2. Adicione `reset` a `Counter` e mantenha `value` privado.
3. Crie uma segunda implementação de `IReadable` chamada `FixedSensor`.

Consulte [Structs](../../../../../VeroScript/Resources/Docs/User/pt-BR/language-basics/structs.md), [Classes](../../../../../VeroScript/Resources/Docs/User/pt-BR/language-basics/classes.md) e [Interfaces](../../../../../VeroScript/Resources/Docs/User/pt-BR/language-basics/interfaces.md). Um exemplo combinado é [`examples/object_basics.vs`](../../../../../VeroScript/Resources/Scripts/examples/object_basics.vs).

Próximo: [Referências, retornos por referência e capturas de lambda](06-references-and-captures.md).

<!-- docs-navigation -->

---

[Tutoriais](../index.md)

Idioma: [en-US](../../en-US/language/05-structs-classes-and-interfaces.md) · [de-DE](../../de-DE/language/05-structs-classes-and-interfaces.md) · [es-ES](../../es-ES/language/05-structs-classes-and-interfaces.md) · [fr-FR](../../fr-FR/language/05-structs-classes-and-interfaces.md) · [it-IT](../../it-IT/language/05-structs-classes-and-interfaces.md) · [ja-JP](../../ja-JP/language/05-structs-classes-and-interfaces.md) · [ko-KR](../../ko-KR/language/05-structs-classes-and-interfaces.md) · [pt-BR](05-structs-classes-and-interfaces.md) · [ru-RU](../../ru-RU/language/05-structs-classes-and-interfaces.md) · [zh-CN](../../zh-CN/language/05-structs-classes-and-interfaces.md) · [zh-TW](../../zh-TW/language/05-structs-classes-and-interfaces.md)
