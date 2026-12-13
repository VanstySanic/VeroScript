# Variáveis

Uma variável é uma declaração nomeada com um tipo que armazena um valor em tempo de execução. Variáveis podem ser declaradas no escopo de módulo, dentro de funções ou blocos e como membros de struct ou classe.

## Declarações

Uma declaração de variável especifica um tipo, um nome e um inicializador:

```VeroScript
int count = 0;
int limit = 10;
string name = "VeroScript";
```

Variáveis de nível de módulo, variáveis `const`, variáveis `auto` e referências exigem um inicializador explícito na declaração. Variáveis locais mutáveis explicitamente tipadas podem omitir um inicializador (por exemplo, `int count;`), desde que todo caminho de fluxo de controle atribua um valor antes da primeira leitura; variáveis locais de contêiner são construídas por padrão quando declaradas sem inicializador. Campos de struct e classe podem omitir um inicializador e, nesse caso, usam as regras padrão de campo do seu tipo.

## Inicialização

O VeroScript oferece suporte a chamadas de construtor e inicialização com chaves:

```VeroScript
array<int> values = array<int>{1, 2, 3};
map<string, int> counts = map<string, int>();
```

Tipos definidos pelo usuário podem ser inicializados chamando um construtor:

```VeroScript
struct Point
{
	int x;
	int y;
};

int main()
{
	Point point = Point();
	point.x = 10;
	point.y = 20;
}
```

## Atribuição

Após a declaração, uma variável pode ser modificada com uma expressão de atribuição:

```VeroScript
int value = 1;
value = 2;
value += 3;
```

Os dois lados de uma atribuição devem satisfazer as regras de conversão da linguagem. A atribuição não altera o tipo estático da variável.

## Variáveis locais e globais

Uma variável declarada em uma função ou bloco é local. Uma variável declarada no escopo de módulo é global e pode ser acessada por funções no mesmo módulo:

```VeroScript
int global_count = 0;

void increment()
{
	global_count += 1;
}
```

O acesso a uma variável global entre módulos está sujeito às regras de importação e exportação. O escopo descreve onde um nome é válido; a visibilidade também é afetada pelos limites de módulo e pelos especificadores de acesso.

## Variáveis `auto`

`auto` infere o tipo a partir do inicializador:

```VeroScript
auto answer = 42;
auto text = "hello";
```

Uma variável `auto` deve ser inicializada. Uma vez inferida, ela permanece uma variável estaticamente tipada e não pode receber um tipo diferente posteriormente.

## Atribuição definitiva, `const` em dois níveis e `null`

- **Atribuição definitiva**: variáveis locais mutáveis explicitamente tipadas podem ser declaradas sem inicializador e atribuídas antes da primeira leitura. A análise completa do grafo de fluxo de controle (CFG) rejeita leituras ao longo de qualquer caminho em que a variável não esteja definitivamente atribuída — incluindo ramos, laços que podem executar zero vezes, arestas de lançamento de operadores sobrecarregados, ordem de manipuladores `catch` tipados, blocos `try`/`finally` aninhados e cadeias de `goto` para trás. A primeira atribuição completa a uma struct local adiada é tratada como construção, enquanto atribuições subsequentes invocam operadores de atribuição. Consulte [examples/definite_assignment.vs](../../../../Scripts/examples/definite_assignment.vs).
- **`const` em dois níveis (handles diretos vs. tipos wrapper)**:
  - Para **handles diretos de classe ou interface** (`class C`, `interface I`): `const C` torna o objeto de destino imutável enquanto permite revincular o slot do handle; `C const` torna o slot do handle não revinculável enquanto o objeto de destino permanece mutável; `const C const` torna ambos imutáveis.
  - Para **tipos de valor wrapper** (`shared<T>`, `handle<T>`, `weak<T>`, `optional<T>`): o `const` externo qualifica o próprio slot do wrapper, enquanto o `const` interno qualifica o payload. Por exemplo, `const shared<C>` impede revincular o slot do wrapper (o payload `C` permanece mutável), `shared<const C>` impede mutar o destino por meio desse wrapper (o slot do wrapper ainda pode ser revinculado) e `const shared<const C>` impede ambos.
  - `readonly<T>` foi removido em favor de `const` em dois níveis; o nome permanece reservado apenas para relatar um diagnóstico de migração.

```VeroScript
// Bare class handle:
const Node view = Node();   // target read-only; slot can be rebound
Node const fixed = Node();  // slot fixed; target mutable
const Node const locked = Node(); // both fixed and read-only

// Wrapper value type:
const shared<Node> fixed_wrapper = shared<Node>(Node()); // wrapper slot fixed; target mutable
shared<const Node> readonly_payload = shared<const Node>(Node()); // target read-only; slot rebindable
```

- **`null` reservado**: `null` é um literal de handle nulo reservado equivalente a `nullptr` e não pode mais ser usado como identificador.

<!-- docs-navigation -->

---

[Documentação do usuário](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../../en-US/language-basics/variables.md) · [de-DE](../../de-DE/language-basics/variables.md) · [es-ES](../../es-ES/language-basics/variables.md) · [fr-FR](../../fr-FR/language-basics/variables.md) · [it-IT](../../it-IT/language-basics/variables.md) · [ja-JP](../../ja-JP/language-basics/variables.md) · [ko-KR](../../ko-KR/language-basics/variables.md) · [pt-BR](variables.md) · [ru-RU](../../ru-RU/language-basics/variables.md) · [zh-CN](../../zh-CN/language-basics/variables.md) · [zh-TW](../../zh-TW/language-basics/variables.md)
