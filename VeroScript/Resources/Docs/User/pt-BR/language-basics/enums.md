# Enums

Um enum representa um conjunto finito de valores inteiros nomeados. O VeroScript oferece suporte a enums comuns e enums com escopo (`enum class`), e permite especificar explicitamente o tipo inteiro subjacente.

## Declarando um enum

Os membros de um enum comum começam em `0` por padrão, e os membros subsequentes aumentam de um em um:

```VeroScript
enum State
{
	Stopped,
	Running,
	Paused
};
```

Os membros também podem receber valores inteiros explícitos. Um membro sem valor explícito continua a partir do membro anterior:

```VeroScript
enum ErrorCode
{
	None = 0,
	NotFound = 404,
	Timeout = 408
};
```

Os valores dos membros de enum devem ser expressões constantes integrais representáveis pelo tipo subjacente. Aritmética verificada, enumeradores anteriores e [chamadas constexpr](../language-reference/constexpr.md) qualificadas são suportados; referências antecipadas, ciclos e estouro são erros.

## Enums com escopo

Use `enum class` para manter os membros dentro do escopo do tipo enum:

```VeroScript
enum class RunState : uint8
{
	Stopped = 0u,
	Running = 1u
};

RunState state = RunState::Running;
```

Os membros de um enum com escopo não são introduzidos como nomes simples no escopo envolvente. Isso faz de `enum class` uma boa escolha quando nomes de membros podem colidir ou quando diferentes tipos de enum devem permanecer claramente distintos. O acesso qualificado a membros de enum exige `Type::Member` (`Type.Member` é rejeitado).

Os membros de um enum comum podem ser usados diretamente:

```VeroScript
State state = Running;
```

## Tipos inteiros subjacentes

Quando nenhum tipo subjacente é especificado, um enum usa `int` por padrão. Para controlar seu intervalo representável explicitamente, use tipos inteiros de largura fixa como `int8`, `uint8`, `int16`, `uint16`, `int32`, `uint32` e `int64`:

```VeroScript
enum class ByteState : uint8
{
	Empty = 0u,
	Full = 1u
};

enum class SignedLimit : int16
{
	Minimum = -32768,
	Maximum = 32767
};
```

Um tipo subjacente sem sinal não pode representar valores negativos. Depois que um tipo subjacente é especificado, todo valor de membro deve caber no intervalo desse tipo.

## Usando valores de enum

Valores de enum podem ser comparados e usados como chaves ou elementos em contêineres:

```VeroScript
enum class RunState : uint8
{
	Stopped = 0u,
	Running = 1u,
	Paused = 2u
};

map<RunState, string> labels = map<RunState, string>();
labels[RunState::Running] = "running";

set<RunState> states = set<RunState>();
states.add(RunState::Paused);
```

Enums são adequados para conjuntos finitos e estáveis de estados. Para um `enum class`, preserve sua semântica de tipo enum em vez de tratá-lo como um inteiro arbitrário que pode ser misturado livremente com valores não relacionados.

## Exportando um enum

Um enum pode ser exportado para uso por outros módulos por meio de `import`:

```VeroScript
export enum class Operation : uint8
{
	Add = 1u,
	Multiply = 2u
};
```

Após importar o módulo, use o nome completo do tipo enum para acessar membros com escopo:

```VeroScript
Operation operation = Operation::Add;
```

Tipos aninhados, declarações locais, regras de acesso e argumentos genéricos segmentados são descritos em [Escopos de tipo](scope.md).

<!-- docs-navigation -->

---

[Documentação do usuário](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../../en-US/language-basics/enums.md) · [de-DE](../../de-DE/language-basics/enums.md) · [es-ES](../../es-ES/language-basics/enums.md) · [fr-FR](../../fr-FR/language-basics/enums.md) · [it-IT](../../it-IT/language-basics/enums.md) · [ja-JP](../../ja-JP/language-basics/enums.md) · [ko-KR](../../ko-KR/language-basics/enums.md) · [pt-BR](enums.md) · [ru-RU](../../ru-RU/language-basics/enums.md) · [zh-CN](../../zh-CN/language-basics/enums.md) · [zh-TW](../../zh-TW/language-basics/enums.md)
