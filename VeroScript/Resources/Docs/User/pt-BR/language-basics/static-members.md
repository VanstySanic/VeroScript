# Membros estáticos

Um membro declarado com `static` pertence ao próprio tipo, e não a uma instância específica do objeto. Um campo estático possui um único local de armazenamento em nível de tipo, e um método estático não precisa de um objeto receptor.

## Tipos utilitários estáticos

`static class` e `static struct` declaram contêineres utilitários não instanciáveis. Todo campo e método declarado internamente é tratado como estático e é acessado pelo nome do tipo com `::`:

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

Uma classe estática ou struct estática não pode ser construída nem usada como tipo base. Ela não pode ser genérica, declarar construtores ou destrutores, declarar membros `using` nem conter um bloco de inicialização padrão. Seus campos não podem ser `mutable`, e seus métodos não podem usar modificadores de instância como `virtual`, `override`, `final`, virtual puro ou `const`. Seções de acesso continuam sendo aplicadas: uma classe estática segue o acesso padrão de classe, enquanto uma struct estática segue o acesso padrão de struct. Use uma `class` ou `struct` comum quando o tipo precisar de instâncias, herança ou estado de instância.

## Campos estáticos

Acesse um campo estático pelo nome do tipo com `::`. O campo `Total` abaixo é compartilhado por todas as instâncias de `Counter`:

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

Campos estáticos continuam sujeitos ao controle de acesso. Declare um campo em uma seção `public` quando código externo ao tipo precisar acessá-lo.

## Métodos estáticos

Chame um método estático pelo nome do tipo sem criar um objeto para a chamada:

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

Um método estático não possui objeto de instância implícito, portanto não pode acessar diretamente campos não estáticos nem chamar membros dependentes de instância. Passe um objeto explicitamente quando um membro de instância for necessário:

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

## Membros estáticos em tipos genéricos

Cada instância de tipo concreto de um tipo genérico possui armazenamento estático independente. Por exemplo, `Box<int>::Count` e `Box<string>::Count` são valores separados:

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

Ao usar um membro estático, prefira qualificá-lo com o nome completo do tipo. Isso deixa claro que o membro pertence ao tipo e não a uma instância de objeto.

## Valores padrão de membros e inicialização

O valor padrão de um campo de instância é avaliado durante a construção normal dessa instância. Ele pode chamar um método estático declarado posteriormente em seu proprietário, inclusive em um proprietário genérico, e lê o valor estático atual em vez de um instantâneo capturado na compilação. Construir outra instância não redefine os campos estáticos do tipo. Controle de acesso, `const` e regras de inicialização de construtor continuam sendo aplicados.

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

A saída é `7`, `11`, `7`, em linhas separadas.

Dentro de um tipo genérico ou aninhado, seu nome léxico próprio refere-se à especialização atual e retém os argumentos de tipo/valor envolventes. Argumentos envolventes explícitos, como `Outer<int>::Inner`, permanecem explícitos. Um alias do mesmo tipo concreto compartilha seu armazenamento estático. Um valor local com o mesmo nome permanece como valor em expressões, e um `::` inicial ainda seleciona o escopo raiz; consulte [Escopo](scope.md).

Campos estáticos de tipo são inicializados como parte da inicialização do módulo em cada estado de execução; isso difere da inicialização no primeiro alcance de uma variável estática local de função. Dependências estáticas genéricas identificáveis são preparadas antes de seu inicializador consumidor. Apenas armazenar uma lambda não chama seu corpo, e um campo anulável ou contêiner vazio não constrói seus valores de elemento. Não trate isso como inicialização preguiçosa arbitrária nem como uma ordenação total de tipos não relacionados: mantenha as dependências simples e execute efeitos colaterais sensíveis à ordem explicitamente em `main`.

<!-- docs-navigation -->

---

[Documentação do usuário](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../../en-US/language-basics/static-members.md) · [de-DE](../../de-DE/language-basics/static-members.md) · [es-ES](../../es-ES/language-basics/static-members.md) · [fr-FR](../../fr-FR/language-basics/static-members.md) · [it-IT](../../it-IT/language-basics/static-members.md) · [ja-JP](../../ja-JP/language-basics/static-members.md) · [ko-KR](../../ko-KR/language-basics/static-members.md) · [pt-BR](static-members.md) · [ru-RU](../../ru-RU/language-basics/static-members.md) · [zh-CN](../../zh-CN/language-basics/static-members.md) · [zh-TW](../../zh-TW/language-basics/static-members.md)
