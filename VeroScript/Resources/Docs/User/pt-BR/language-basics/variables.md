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

## `auto`, `decltype` e structured bindings

`auto` infere o tipo a partir do inicializador e oferece suporte à inicialização por cópia (`=`), direta entre parênteses (`auto a(1)`) e direta com chaves de elemento único (`auto b{1}`), bem como a grupos de declaração do mesmo tipo (`auto x(1), y{2}, z = x + y;`):

```VeroScript
int main()
{
	auto a(1);
	auto b{2};
	auto c = a + b;
	auto first = 1, second = first + 1;
	assert(c == 3 && second == 2);
	return 0;
}
```

Uma variável `auto` deve ser inicializada. Listas entre chaves vazias ou com múltiplos elementos (`auto x{}`, `auto x{1, 2}`), formas copy-list (`auto x = {1}`), `null`/`nullptr` isolados sem tipo de destino e grupos `auto` heterogêneos (`auto a = 1, b = 2.0;`) são rejeitados. Uma vez inferida, a variável permanece estaticamente tipada.

### `decltype(expr)` e `decltype(auto)`

- **`decltype(expr)`** produz o tipo estático de `expr` **sem avaliar `expr`** (efeitos colaterais como `++x` ou chamadas de função não são executados). Para um identificador simples ou nome de campo `x`, `decltype(x)` produz seu tipo declarado; para uma expressão lvalue entre parênteses `(x)`, `decltype((x))` produz um tipo de referência (`T&` ou `const T&`).
- **`decltype(auto)`** deduz o tipo exato de seu inicializador usando as regras de `decltype` (preservando referências e qualificadores), ao contrário do `auto` comum, que remove referências e `const` de nível superior. Parênteses de inicialização direta (`decltype(auto) v(a);`) são delimitadores de declaração, não parênteses de expressão, portanto `v` deduz uma cópia por valor, enquanto `decltype(auto) r = (a);` deduz `int&`:

```VeroScript
int main()
{
	int a = 1;
	auto copy = a;
	decltype(auto) exact_val(a);
	decltype(auto) exact_ref = (a);
	exact_ref = 4;
	assert(copy == 1 && exact_val == 1 && a == 4);
	return 0;
}
```

### Structured bindings locais

Structured bindings de nível único desempacotam `pair<A, B>`, arrays de tamanho fixo e structs agregadas qualificadas em variáveis locais (`auto [a, b] = ...;` para cópias por valor, `auto& [c, d] = ...;` ou `const auto& [c, d] = ...;` para referências):

```VeroScript
int main()
{
	auto p = pair(1, 2);
	auto [x, y] = p;
	x = 10;
	assert(p.first == 1 && x == 10 && y == 2);

	auto& [rx, ry] = p;
	rx = 7;
	assert(p.first == 7 && ry == 2);
	return 0;
}
```

A expressão de origem é avaliada uma única vez. Desestruturação aninhada multinível (como `auto [a, [b, c]] = ...;`) e contêineres de comprimento dinâmico (`array<T>`) não são suportados.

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
