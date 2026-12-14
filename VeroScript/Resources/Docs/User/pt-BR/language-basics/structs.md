# Structs

`struct` define um tipo de usuário com semântica de valor. Uma struct pode conter campos, métodos, construtores e destrutores. Ela também pode herdar de um tipo base ou implementar interfaces. O objeto struct em si é copiado por valor; cada campo continua seguindo a semântica de seu próprio tipo.

## Declaração e membros

Uma declaração de struct consiste em um nome e uma lista de membros. Os membros de uma struct são `public` por padrão:

```VeroScript
struct Point
{
	int x = 0;
	int y = 0;

	void translate(int dx, int dy)
	{
		this.x += dx;
		this.y += dy;
	}
};
```

Dentro de uma função-membro, `this` refere-se ao objeto struct atual. Um membro que pode ser acessado por seu nome simples também pode ser acessado como `this.member`.

Structs oferecem suporte a controle de acesso `public`, `protected` e `private`. Embora os membros sejam públicos por padrão, use um especificador de acesso explícito quando o acesso precisar ser restringido:

```VeroScript
struct Account
{
public:
	int id = 0;

private:
	int balance = 0;
};
```

## Construção e inicialização

Campos podem fornecer expressões de inicialização padrão. Uma struct também pode declarar construtores; a construção seleciona uma sobrecarga a partir da lista de argumentos:

```VeroScript
struct Point
{
	int x = 0;
	int y = 0;

	Point()
	{
	}

	Point(int new_x, int new_y)
	{
		x = new_x;
		y = new_y;
	}
};

Point origin = Point();
Point point = Point(3, 4);
Point literal = Point{7, 8};
```

Uma lista de inicializadores de construtor pode inicializar campos de instância diretos antes do corpo do construtor. As entradas de campo na lista são inicializadas na ordem de declaração dos campos. Uma lista de inicializadores de construtor pode sobrescrever o inicializador padrão na declaração de um campo (incluindo campos `const`): a expressão padrão não é avaliada quando sobrescrita, e campos omitidos continuam usando seus padrões na declaração; consulte [Constantes](constants.md) para as regras de campos `const`. Um campo não pode aparecer mais de uma vez na mesma lista de inicializadores.

### Construção agregada, designada e variádica

Uma `struct` com apenas campos públicos não estáticos, sem classes base, sem campos de referência e sem construtores ou destrutores declarados pelo usuário é um **agregado** e oferece suporte a três formas adicionais de inicialização (todas avaliadas estritamente da esquerda para a direita):

- **Inicialização agregada com chaves**: `Point p{3, 4};`, `Point p = {3, 4};` ou `Point{3}` (campos finais omitidos usam seus padrões na declaração). Listas entre chaves rejeitam conversões de estreitamento (por exemplo, `int{3.25}` é rejeitado).
- **Inicialização agregada entre parênteses**: `Point p(3, 4);` ou `Point(3)`. A inicialização agregada entre parênteses segue as regras comuns de conversão implícita em vez das regras de estreitamento com chaves.
- **Inicializadores designados**: `Point p{.x = 3, .y = 4};` ou `Point{.y = 4};` inicializa campos pelo nome na ordem de declaração. Campos omitidos usam seus padrões (padrões sobrescritos não são avaliados). Nomes duplicados, nomes fora de ordem, mistura de entradas posicionais e designadas no mesmo nível e designadores entre parênteses são rejeitados.

Structs e classes genéricas também oferecem suporte à **dedução de argumentos de template de classe (CTAD)** (por exemplo, `Duo p(3, 4)` ou `Duo{3, 4}` para `template<typename T> struct Duo { T x; T y; };`, e o tipo integrado `pair(1, "x")` / `pair{1, "x"}`), e construtores podem declarar um **parâmetro variádico tipado** final como `S(int... xs)` (coletado em um `array<int>`).

```VeroScript
struct Config
{
	int width = 800;
	int height = 600;
	bool fullscreen = false;
};

int main()
{
	Config a{.height = 720};
	Config b(1280, 600, true);
	assert(a.width == 800 && a.height == 720 && !a.fullscreen);
	assert(b.width == 1280 && b.height == 600 && b.fullscreen);
	return 0;
}
```

## Semântica de valor

Atribuir uma struct copia seu valor. Modificar um campo direto na cópia não altera a struct original:

```VeroScript
struct Counter
{
	int value = 0;
};

Counter first = Counter();
Counter second = first;
second.value = 10;

print(first.value);  // 0
print(second.value); // 10
```

A semântica de valor descreve o objeto struct em si. Se um campo for um `array<T>`, `map<K, V>` ou outro tipo de handle compartilhado, esse campo mantém seu próprio comportamento de handle compartilhado quando a struct é copiada. Copie explicitamente o conteúdo do contêiner quando for necessário um contêiner independente.

## Métodos e referências

Um método de struct pode ler ou modificar o objeto atual. Use um parâmetro de referência quando uma função precisar modificar diretamente a struct do chamador:

```VeroScript
struct Point
{
	int x = 0;
	int y = 0;

	Point(int new_x, int new_y)
	{
		x = new_x;
		y = new_y;
	}

	void translate(int dx, int dy)
	{
		x += dx;
		y += dy;
	}
};

void reset(Point& point)
{
	point.x = 0;
	point.y = 0;
}

int main()
{
	Point point = Point{3, 4};
	point.translate(1, 2);
	reset(point);
	print("{}, {}", point.x, point.y);
	return 0;
}
```

Parâmetros comuns e iteração por intervalo por valor criam cópias de valor da struct. Parâmetros de referência e iteração por intervalo com referência gravam diretamente no objeto original. Consulte [Referências](references.md) para as regras detalhadas.

## Campos de implementação mutáveis

Um campo de struct não estático pode ser marcado como `mutable` quando uma função-membro `const` precisa atualizar estado de implementação, como um cache:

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

Apenas o campo marcado recebe essa exceção. `mutable` não pode ser combinado com `const`, `static` ou um campo de referência, e não é um mecanismo de sincronização.

## Herança e interfaces

Uma struct pode herdar de uma struct base e implementar uma ou mais interfaces:

```VeroScript
interface IReadable
{
	virtual int read() const = 0;
};

struct Counter : IReadable
{
	int value = 0;

	int read() const
	{
		return value;
	}
};
```

Converter uma struct para um tipo de interface cria a representação de valor exigida pela interface. Mutar esse valor de interface não grava de volta na struct original. A herança de interfaces é abordada na página [Interfaces](interfaces.md); restrições genéricas são abordadas na página [Genéricos](generics.md).

## Membros especiais padrão

```VeroScript
struct Record
{
	int value = 0;
	Record() = default;
	Record(const Record& other) = default;
	Record& operator=(const Record& other) = default;
	bool operator==(const Record& other) const = default;
	bool operator!=(const Record& other) const = default;
};
```

Uma struct pode solicitar construção por cópia, atribuição e igualdade membro a membro. A construção por cópia não executa novamente os inicializadores de campo. A atribuição atualiza os subobjetos existentes e retorna o objeto original por referência. Um campo `const` ou de referência pode tornar a atribuição padrão indisponível; cópia e igualdade permanecem capacidades separadas.

Classes podem solicitar igualdade padrão mantendo a cópia de handle compartilhado. Operações excluídas ou inacessíveis nunca fazem fallback para cópia bruta. A construção direta pode selecionar um construtor de cópia explícito; a inicialização implícita não pode. Resultados recém-criados de construtores não precisam de uma cópia extra. Operações de movimentação em script não são introduzidas.

Essas declarações usam execução Core, incluindo fallback de VM sob Mixed/JIT e Core AOT. A exportação autônoma de código-fonte C++, C# e Python rejeita membros padrão não suportados. Exemplo: `default_special_members.vs`.

Tipos aninhados, declarações locais, regras de acesso e argumentos genéricos segmentados são descritos em [Escopos de tipo](scope.md).

<!-- docs-navigation -->

---

[Documentação do usuário](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../../en-US/language-basics/structs.md) · [de-DE](../../de-DE/language-basics/structs.md) · [es-ES](../../es-ES/language-basics/structs.md) · [fr-FR](../../fr-FR/language-basics/structs.md) · [it-IT](../../it-IT/language-basics/structs.md) · [ja-JP](../../ja-JP/language-basics/structs.md) · [ko-KR](../../ko-KR/language-basics/structs.md) · [pt-BR](structs.md) · [ru-RU](../../ru-RU/language-basics/structs.md) · [zh-CN](../../zh-CN/language-basics/structs.md) · [zh-TW](../../zh-TW/language-basics/structs.md)
