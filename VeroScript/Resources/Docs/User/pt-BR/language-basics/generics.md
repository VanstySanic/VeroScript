# Genéricos

Os genéricos permitem que um tipo ou função use parâmetros de tipo e de valor em sua declaração e substitua argumentos concretos nos pontos de uso. O VeroScript oferece suporte a structs, classes, interfaces e funções genéricas, juntamente com limites de interface `where`, restrições finais `requires (...)` em tempo de compilação e declarações `concept` reutilizáveis.

## Tipos genéricos

Declare parâmetros de tipo entre colchetes angulares após o nome do tipo:

```VeroScript
class Duo<T, U = int>
{
public:
	T first;
	U second;

	Duo(T first_value, U second_value)
	{
		first = first_value;
		second = second_value;
	}
};

Duo<string> text_pair = Duo<string>("score", 10);
Duo<int, string> number_pair = Duo<int, string>(10, "points");
```

Parâmetros de tipo finais podem ter tipos padrão, e um padrão pode referir-se a um parâmetro de tipo anterior. Argumentos de tipo explícitos formam um prefixo; argumentos posteriores podem ser deduzidos do contexto ou dos argumentos da chamada. Classes genéricas, structs genéricas e o tipo integrado `pair` também oferecem suporte à **dedução de argumentos de template de classe (CTAD)** a partir de argumentos de construtor ou de agregado (por exemplo, `Duo("score", 10)` deduz `Duo<string, int>`, e `pair(1, "x")` / `pair{1, "x"}` deduz `pair<int, string>`).

## Funções genéricas

Declare parâmetros de tipo de função após o nome da função:

```VeroScript
T identity<T>(T value)
{
	return value;
}

string text = identity<string>("VeroScript");
int number = identity(42);
```

Quando os argumentos fornecem informações suficientes, os argumentos de tipo podem ser omitidos. Forneça-os explicitamente quando um tipo específico precisar ser selecionado.

`template<T>` é outra grafia legível para uma declaração genérica. Ela segue as mesmas regras genéricas que um nome de tipo ou função seguido por `<T>`:

```VeroScript
template<T>
T identity_again(T value)
{
	return value;
}
```

## Restrições de tipo

Use `where` para exigir um contrato de interface de um parâmetro de tipo:

```VeroScript
interface IReadable
{
	virtual int read() const = 0;
};

T read_once<T>(T value) where T : IReadable
{
	return value;
}
```

Um parâmetro de tipo pode ter múltiplas restrições de interface:

```VeroScript
T describe<T>(T value) where T : IReadable, IName
{
	return value;
}
```

As restrições são verificadas em tempo de compilação. Um tipo concreto usado para chamar uma função genérica ou instanciar um tipo genérico deve satisfazer todas as restrições declaradas.

Um alias de tipo de interface ou cadeia de aliases pode ser usado como restrição: após `using Readable = IReadable;`, escreva `where T : Readable`. Aliases para interfaces genéricas concretas como `IBox<int>` também são suportados. O alias é resolvido no módulo da declaração, e o argumento concreto ainda deve implementar a interface resultante.

## Restrições em tempo de compilação (`requires`), `concept` e `if constexpr`

O VeroScript separa limites de interface, restrições booleanas em tempo de compilação, conceitos estruturais reutilizáveis e ramificação em tempo de compilação no nível do corpo:

| Construção | Papel | Exemplo |
| --- | --- | --- |
| `template<...>` ou `<...>` pós-nome | Declara parâmetros de template de tipo e de valor | `template<T, int N>` ou `readBlock<T, int N>` |
| `template<Concept T>` | Forma abreviada de restrição de conceito de parâmetro único | `template<Addable T>` ou `combine<Addable T>` |
| `where` | Exige conformidade com interface | `where T : IReader` |
| `requires (...)` | Filtra um candidato por uma expressão `bool` em tempo de compilação | `requires (N > 0 && N <= 64)` |
| `concept` | Nomeia uma restrição reutilizável ou verificação de expressão em tempo de compilação | `concept Readable<T> = requires(T x) { x.read(); };` |
| `if constexpr (...)` | Seleciona um ramo em tempo de compilação dentro de um corpo já escolhido | `if constexpr (std::Hashable<T>) { ... }` |

### Cláusulas finais `requires (...)`

Funções livres genéricas, templates de método, classes, structs e interfaces genéricas aceitam uma cláusula final `requires` opcional após `where` (e após quaisquer qualificadores de método ou lista de herança):

```VeroScript
interface IReader
{
	virtual int read(int size) = 0;
};

class Reader : public IReader
{
public:
	int read(int size) override
	{
		return size;
	}
};

template<T, int N>
int readBlock(T input)
	where T : IReader
	requires (N > 0 && N <= 64)
{
	return input.read(N);
}

int main()
{
	print(readBlock<Reader, 16>(Reader())); // 16
	return 0;
}
```

- A condição deve ser avaliada como um `bool` em tempo de compilação (inteiros não são convertidos implicitamente). O curto-circuito padrão (`&&`, `||`, `!`) se aplica, portanto `requires (N != 0 && 64 / N > 0)` é avaliado com segurança como `false` quando `N == 0`.
- Quando toda a condição é uma única referência de conceito, os parênteses externos podem ser omitidos (`requires Readable<T>`).
- As restrições são verificadas em ordem: `where` primeiro, depois as abreviações de conceito na lista de parâmetros da esquerda para a direita e, em seguida, o `requires` final. Uma restrição `false` elimina o candidato sem instanciar seu corpo, permitindo que outras sobrecargas viáveis sejam selecionadas.
- **Limites de escopo da v1**: cláusulas `requires` prefixadas isoladas, restrições em templates de alias, restrições em declarações não template e declarar duas sobrecargas de assinatura idêntica distinguidas apenas por cláusulas `requires` diferentes atualmente não são suportados.

### Declarações `concept` e verificações `requires(T x) { ... }`

Use `concept` para nomear restrições reutilizáveis sobre parâmetros de tipo ou de valor. Uma expressão `requires(params) { ... }` verifica se as expressões são válidas e, opcionalmente, verifica seu tipo exato de resultado com `{ expr } -> ExpectedType;`:

```VeroScript
template<T>
concept Addable = requires(T a, T b)
{
	a + b;
};

template<T>
concept ClosedAddable = requires(T a, T b)
{
	{ a + b } -> T;
};

template<Addable T>
T sum_two(T a, T b)
{
	return a + b;
}

int main()
{
	print(sum_two(20, 22)); // 42
	if constexpr (ClosedAddable<int>)
	{
		print("closed");
	}
	return 0;
}
```

- Tanto `template<T> concept Name = ...;` quanto `concept Name<T> = ...;` são suportados.
- `concept` e `requires` são palavras-chave contextuais: funções comuns, variáveis ou tipos chamados `concept` ou `requires` permanecem válidos fora de posições de restrição.
- Sondagens de conceito verificam a validade de expressões e o acesso sem executar construtores, métodos ou callbacks de host.
- Para os conceitos embutidos de chave de contêiner (`std::Equatable<T>` e `std::Hashable<K>`), consulte [Contêineres](containers.md). Para consultas e transformações de tipo em tempo de compilação (`std::traits`), consulte [Traits de tipo em tempo de compilação](../standard-library/traits.md).

## Pacotes de parâmetros variádicos e expressões fold

Declarações de template oferecem suporte a **pacotes de parâmetros** finais para tipos (`typename... Ts`, `class... Ts`, `Concept... Ts` ou pós-nome `<Ts...>`), valores em tempo de compilação (`int... Ns`) e parâmetros de função (`Ts... args`, `Ts&... refs`):

- **Tamanho e expansão de pacotes**: `sizeof...(Ts)` e `sizeof...(args)` avaliam para a contagem de elementos em tempo de compilação. Padrões seguidos por `...` expandem elemento por elemento (por exemplo, `forward(args...)`, `array<int>{args...}` ou `Point{xs, ys}...`).
- **Quatro formas de expressão fold** (sempre entre parênteses):
  - Fold unário à esquerda: `(... op pack)` — por exemplo, `(... - xs)` para `10, 3, 2` produz `((10 - 3) - 2) == 5`.
  - Fold unário à direita: `(pack op ...)` — por exemplo, `(xs - ...)` para `10, 3, 2` produz `(10 - (3 - 2)) == 9`.
  - Fold binário à esquerda: `(init op ... op pack)` — por exemplo, `(20 - ... - xs)` produz `(((20 - 10) - 3) - 2) == 5`.
  - Fold binário à direita: `(pack op ... op init)` — por exemplo, `(xs - ... - 20)` produz `(10 - (3 - (2 - 20))) == -11`.
- **Pacotes vazios**: `&&` unário avalia para `true`, `||` unário avalia para `false`, folds binários avaliam `init` uma vez e folds aritméticos unários vazios são rejeitados.
- **Distinção de variádicos tipados**: Um parâmetro variádico tipado homogêneo `int... xs` coleta os argumentos em um `array<int>` (e não oferece suporte a `xs...` nem `sizeof...(xs)`), enquanto um pacote de parâmetros de template `Ts... xs` expande cada argumento heterogêneo independentemente.

```VeroScript
template<typename... Ts>
auto left_sub(Ts... xs)
{
	return (... - xs);
}

template<typename... Ts>
auto right_sub(Ts... xs)
{
	return (xs - ...);
}

template<typename... Ts>
int count_args(Ts... xs)
{
	return sizeof...(xs);
}

int main()
{
	assert(left_sub(10, 3, 2) == 5);
	assert(right_sub(10, 3, 2) == 9);
	assert(count_args(1, "a", true) == 3);
	assert(count_args() == 0);
	return 0;
}
```

## Membros genéricos e interfaces

Um tipo genérico pode herdar de uma interface ou de um tipo base genérico, e uma interface pode ela própria ter parâmetros de tipo:

```VeroScript
interface IBox<T>
{
	virtual T get() const = 0;
};

class Box<T> : public IBox<T>
{
public:
	T value;

	T get() const override
	{
		return value;
	}
};
```

Membros de uma declaração genérica ainda seguem as regras normais de controle de acesso, métodos virtuais, sobrecargas e membros estáticos. Membros estáticos genéricos possuem armazenamento independente para cada tipo concreto; consulte [Membros estáticos](static-members.md).

## Limites para parâmetros de tipo

Um parâmetro de tipo só pode ser usado com operações que o compilador consiga estabelecer a partir de sua declaração. Adicione uma restrição `where` antes de chamar um método de interface ou acessar um membro restrito; não dependa de membros implícitos não declarados.

O acesso estático qualificado como `T::member` é verificado após a substituição do tipo concreto: esse tipo deve fornecer o campo ou método estático acessível correspondente. As regras de acesso, sobrecarga e `const`/referência continuam sendo aplicadas. Consulte [Membros estáticos](static-members.md) para exemplos com tipos próprios, aliases e valores padrão de campos.

Tipos aninhados, declarações locais, regras de acesso e argumentos genéricos segmentados são descritos em [Escopos de tipo](scope.md).

## Templates de método e parâmetros de valor

`T`, `typename T` e `class T` declaram parâmetros de tipo. Métodos de instância, métodos estáticos e auxiliares de interface não virtuais com corpo podem possuir parâmetros de template próprios. Parâmetros internos não podem sombrear parâmetros envolventes. Templates de método não podem ser `virtual`, `override` ou `final`.

```VeroScript
template<typename T>
class Box
{
public:
	template<class U = T>
	U echo(U value)
	{
		return value;
	}
};

template<typename T, int Count = 4>
struct Buffer
{
	T values[Count];
	int capacity() const { return Count; }
};
```

Parâmetros de valor aceitam `bool`, inteiros de largura fixa e enums de script ou de host registrados. Seu tipo pode depender de um parâmetro de tipo anterior: `template<typename T, T Value>`. Os valores são constantes imutáveis em tempo de compilação. Expressões escalares puras, conversões verificadas, membros de enum e inicializadores `const` avaliáveis são suportados; [funções constexpr](../language-reference/constexpr.md) qualificadas podem ser avaliadas; outras funções e callbacks de host não são executados. Estouro, divisão por zero, valores fora do intervalo e identidades de enum incompatíveis são erros. Extensões de array fixo são verificadas após a substituição.

Após o primeiro padrão, todos os demais parâmetros próprios precisam de padrões. Os padrões são vinculados no contexto da declaração e podem referir-se a parâmetros envolventes ou anteriores. As chamadas aplicam argumentos de prefixo explícitos, inferem a partir da estrutura de tipos dos argumentos e, em seguida, preenchem os padrões. Valores de argumentos em tempo de execução não deduzem parâmetros de valor.

`box.echo<string>("x")` seleciona templates explicitamente; `box.echo("x")` permite inferência. `f<>()` considera apenas templates. A qualidade da conversão é comparada primeiro; candidatos comuns vencem conversões iguais. A ordenação adicional usa especialização estrutural comprovável; caso contrário, a chamada é ambígua. A busca de tipos prefere aridade total própria exata antes do preenchimento de padrões; múltiplas declarações completáveis por padrão são ambíguas.

`identity<int>`, `box.echo<string>` e referências de métodos estáticos formam chamáveis; uma assinatura de destino explícita `fn(...) -> ...` pode auxiliar a inferência. Nomes dinâmicos em string nunca instanciam templates de método abertos. Definições fora da classe usam um cabeçalho de template para cada proprietário genérico e para o método, mapeando parâmetros por posição sem repetir padrões.

Consulte [method_templates.vs](../../../../Scripts/examples/method_templates.vs), [value_template_parameters.vs](../../../../Scripts/examples/value_template_parameters.vs) e [template_methods_main.vs](../../../../Scripts/examples/template_methods_main.vs). Esses recursos usam Core VM/Mixed/JIT ou Core AOT; exportadores de código-fonte independentes diagnosticam templates não suportados antes da saída. Bibliotecas compiladas retêm declarações abertas para novos argumentos do consumidor sem os arquivos-fonte originais. Refletir declarações abertas não instancia corpos executáveis.

<!-- docs-navigation -->

---

[Documentação do usuário](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../../en-US/language-basics/generics.md) · [de-DE](../../de-DE/language-basics/generics.md) · [es-ES](../../es-ES/language-basics/generics.md) · [fr-FR](../../fr-FR/language-basics/generics.md) · [it-IT](../../it-IT/language-basics/generics.md) · [ja-JP](../../ja-JP/language-basics/generics.md) · [ko-KR](../../ko-KR/language-basics/generics.md) · [pt-BR](generics.md) · [ru-RU](../../ru-RU/language-basics/generics.md) · [zh-CN](../../zh-CN/language-basics/generics.md) · [zh-TW](../../zh-TW/language-basics/generics.md)
