# Classes

`class` define um tipo definido pelo usuário com identidade compartilhada. Valores de classe são handles, podem ser nulos e oferecem suporte a campos, métodos, construtores, destrutores, herança e métodos virtuais. Ao contrário de uma struct, atribuir uma variável de classe normalmente copia o handle do objeto, e não o objeto em si.

## Declaração e controle de acesso

Uma classe pode conter campos e funções-membro. Os membros de uma classe são `private` por padrão, portanto use uma seção `public` explícita para a interface exposta aos chamadores:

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

Os membros também podem ser `protected` ou `private`. Um especificador de acesso controla quais membros são visíveis para a classe, classes derivadas e código externo. `friend` pode conceder acesso adicional a uma função ou classe especificada.

## Construção e objetos nulos

Uma classe pode declarar um ou mais construtores. Uma expressão de construção cria um novo objeto de classe:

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

Uma lista de inicializadores de construtor pode chamar construtores de bases diretas e inicializar campos de instância diretos antes do corpo do construtor. As entradas de campo na lista são inicializadas na ordem de declaração dos campos. Uma lista de inicializadores de construtor pode sobrescrever o inicializador padrão na declaração de um campo (incluindo campos `const`), ignorando a avaliação do padrão sobrescrito; campos omitidos continuam usando seus padrões. Consulte [Constantes](constants.md) para as regras de campos `const`.

Classes não são agregados (ao contrário de tipos `struct` qualificados), portanto são inicializadas por meio de seus construtores. Classes genéricas oferecem suporte à dedução de argumentos de template de classe (CTAD) quando os argumentos do construtor determinam os parâmetros de tipo (por exemplo, `Box b(42);` ou `Box{42}` deduzindo `Box<int>`), e construtores de classe podem declarar um parâmetro variádico tipado final (por exemplo, `Counter(int... values)`).

Durante a construção ou destruição, chamadas virtuais no objeto usam a implementação pertencente ao tipo cujo construtor ou destrutor está em execução no momento, incluindo chamadas por meio de auxiliares ou métodos vinculados. Um construtor base não chama uma sobrescrita na parte derivada ainda não inicializada. Chamar um método virtual puro sem implementação nesse estágio produz um erro de tempo de execução. Assim que a construção é concluída, o despacho dinâmico normal usa o tipo derivado real.

Se a construção falhar, o destrutor do tipo que falhou não é executado. Membros inicializados e bases concluídas são liberados na ordem inversa à de construção.

Um handle de classe pode conter `nullptr`:

```VeroScript
Counter empty = nullptr;
if (empty == nullptr)
{
	print("empty");
}
```

Chamar um membro de instância por meio de um handle nulo gera um erro de tempo de execução. Garanta que um handle se refira a um objeto válido antes de usá-lo.

## Identidade compartilhada

Atribuir uma variável de classe a outra faz com que ambas as variáveis se refiram ao mesmo objeto:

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

Construa outro objeto quando for necessária uma identidade independente; não copie o handle. Campos de classe, valores de classe em contêineres e parâmetros de classe seguem a mesma semântica de identidade compartilhada.

## Objetos const e métodos de consulta

Uma função-membro pode ser qualificada com `const`, o que significa que ela não pode modificar membros por meio do objeto atual. Um objeto const só pode chamar métodos válidos para objetos const:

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

Prefira funções-membro `const` para operações que apenas inspecionam o estado do objeto. Uma função-membro não `const` não pode ser chamada por meio de um objeto `const`.

### Campos de implementação mutáveis

`mutable` é um especificador contextual de campo para um campo de instância não estático de uma `struct` ou `class`. Ele permite que esse único campo seja atualizado a partir de uma função-membro `const`:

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

`mutable` não torna o objeto inteiro gravável, não fornece segurança entre threads e não pode ser combinado com `const`, `static` ou um campo de referência. Ele é contextual em vez de globalmente reservado: fora de uma declaração de campo, `mutable` ainda pode ser usado como um identificador comum onde a gramática permitir.

## Herança e métodos virtuais

Uma classe pode herdar de uma ou mais classes base e implementar interfaces. Use `virtual` para métodos despachados dinamicamente e `override` para tornar explícita a sobrescrita de um método base:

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

Uma classe abstrata pode declarar um método virtual puro como `virtual int value() const = 0;`. Uma classe com um slot virtual puro não implementado não pode ser instanciada. Um destrutor virtual garante o caminho correto de destruição quando um objeto derivado é destruído por meio de uma identidade de classe base.

### Chamadas explícitas a métodos ancestrais

Para ignorar o despacho dinâmico em uma chamada e invocar a implementação de um ancestral específico, qualifique o nome do método com o tipo ancestral de destino usando `::`:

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

- Dentro de um método de instância, `A::f()` e `this.A::f()` invocam a implementação de `A` no objeto atual. Do lado de fora, use `obj.A::f()` (ou nomes ancestrais qualificados/genéricos como `obj.N::Base<int>::f()`).
- Ao contrário de `Super::f()`, que sempre aponta para a classe base imediata, a qualificação explícita de ancestral pode apontar para qualquer classe base direta ou indireta alcançável, ou desambiguar herança múltipla (`Left::f()` vs `Right::f()`).
- Apenas a chamada qualificada em si é vinculada estaticamente; chamadas virtuais comuns feitas dentro do método base escolhido continuam sendo despachadas dinamicamente no objeto real.
- Se um tipo derivado também declarar um campo com o mesmo nome de um tipo ancestral `A`, `obj.A.f()` acessa o campo enquanto `obj.A::f()` é diagnosticado como um conflito; introduza um alias de tipo (`using ParentA = A;`) e escreva `obj.ParentA::f()` para selecionar a implementação ancestral.

As regras completas para interfaces, acesso em herança e herança múltipla são abordadas na documentação de [Interfaces](interfaces.md).

## Destrutores

Uma classe pode declarar um destrutor como `~TypeName()`, que é executado quando o tempo de vida do objeto termina. Um destrutor também pode ser virtual ou virtual puro. Quando houver herança envolvida, escolha o design de destrutor virtual de acordo com a forma como o objeto será destruído.

## Definições fora da classe

Declare membros na classe e defina-os posteriormente no mesmo módulo-fonte usando `Type::member`. A definição deve corresponder aos tipos declarados de parâmetro e retorno, qualificadores de referência e `const`. Construtores não têm tipo de retorno. Essas são definições de código-fonte; não divida declarações e implementações em módulos de script vinculados de forma independente.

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

Tipos aninhados, declarações locais, regras de acesso e argumentos genéricos segmentados são descritos em [Escopos de tipo](scope.md).

## Campos autorreferenciais

Uma classe genérica pode armazenar um handle para sua própria especialização. O campo pode começar como `nullptr`; atribuir outro objeto preserva sua identidade.

```VeroScript
class Node<T>
{
public:
	T value;
	Node<T> next = nullptr;
};
```

Campos de struct recursivos diretos ou mútuos armazenados por valor continuam inválidos. Herança cíclica e expansão ilimitada de templates também são rejeitadas; os limites de profundidade do compilador continuam sendo aplicados.

<!-- docs-navigation -->

---

[Documentação do usuário](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../../en-US/language-basics/classes.md) · [de-DE](../../de-DE/language-basics/classes.md) · [es-ES](../../es-ES/language-basics/classes.md) · [fr-FR](../../fr-FR/language-basics/classes.md) · [it-IT](../../it-IT/language-basics/classes.md) · [ja-JP](../../ja-JP/language-basics/classes.md) · [ko-KR](../../ko-KR/language-basics/classes.md) · [pt-BR](classes.md) · [ru-RU](../../ru-RU/language-basics/classes.md) · [zh-CN](../../zh-CN/language-basics/classes.md) · [zh-TW](../../zh-TW/language-basics/classes.md)
