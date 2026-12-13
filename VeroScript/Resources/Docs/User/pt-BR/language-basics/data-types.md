# Tipos de dados

Os tipos determinam como um valor é representado, quais operações podem ser aplicadas a ele e quais conversões são permitidas. Os tipos do VeroScript são agrupados em tipos embutidos, de contêiner e definidos pelo usuário.

## Tipos embutidos

| Categoria | Tipos |
| --- | --- |
| Sem valor | `void` |
| Booleano | `bool` |
| Inteiros com sinal | `char`, `short`, `int`, `long` |
| Inteiros sem sinal | `unsigned char`, `unsigned short`, `unsigned int`, `unsigned long` |
| Inteiros de largura fixa | `int8`, `uint8`, `int16`, `uint16`, `int32`, `uint32`, `int64`, `uint64` |
| Ponto flutuante | `float` (binary32), `double` (binary64) |
| Texto | `string`, `wstring` |

`void` só pode ser usado como tipo de retorno de função; não pode ser usado em variáveis. Inteiros de largura fixa e `float`/`double` são tipos distintos da linguagem, e não aliases apenas de documentação. Eles são úteis para interfaces e estruturas de dados que exigem uma largura explícita ou precisão de ponto flutuante específica.

Os intervalos de inteiros de largura fixa são `-128` a `127` para `int8`, `0` a `255` para `uint8`, `-32768` a `32767` para `int16` e `0` a `65535` para `uint16`; `int32`, `uint32`, `int64` e `uint64` usam os intervalos correspondentes de 32 bits e 64 bits com e sem sinal. Um literal fora de seu intervalo de destino é um erro; não conte com truncamento.

```VeroScript
int8 signed_byte = -128;
uint8 byte = 255u;
float single = 2.05f;
double precise = 2.05;
```

Um literal de ponto flutuante com sufixo `f`/`F` é armazenado como `float`; um literal de ponto flutuante sem sufixo é armazenado como `double`. Portanto, seu comportamento de arredondamento pode diferir.

## Tipos de contêiner

Os tipos de contêiner usam argumentos de tipo para descrever seus tipos de elemento ou chave/valor:

```VeroScript
array<int> values = array<int>{1, 2, 3};
map<string, int> counts = map<string, int>();
set<string> names = set<string>();
queue<int> pending = queue<int>();
```

O VeroScript fornece estas categorias de contêiner:

- Contêineres de sequência: `array`, `deque`.
- Contêineres associativos: `map`, `multimap`, `ordered_map`, `ordered_multimap`.
- Contêineres de conjunto: `set`, `multiset`, `ordered_multiset`.
- Adaptadores: `queue`, `priority_queue`, `stack`.
- Contêineres concorrentes: `channel`.

Operações de contêineres, semântica de elementos e regras de concorrência pertencem às referências de contêineres e de concorrência.

## Arrays nativos

Arrays nativos de tamanho fixo colocam suas dimensões após o tipo do elemento:

```VeroScript
int numbers[3] = {10, 20, 30};
int matrix[2][3] = {{1, 2, 3}, {4, 5, 6}};
```

`T[N]` inclui seu comprimento no tipo, enquanto `array<T>` é um contêiner de array dinâmico. Ambos podem ser indexados, mas são tipos diferentes.

## Tipos definidos pelo usuário

Os usuários podem definir novos tipos com `struct`, `class`, `interface` e `enum`:

```VeroScript
struct Point
{
	int x;
	int y;
};

enum class Color
{
	Red,
	Green,
	Blue
};
```

`struct` tem semântica de valor, enquanto `class` tem identidade compartilhada. Consulte [Structs](structs.md) e [Classes](classes.md) para campos, métodos e semântica de objetos; consulte [Interfaces](interfaces.md) e [Enums](enums.md) para essas formas de tipo, enquanto genéricos são abordados separadamente.

## `auto`

`auto` infere o tipo de uma variável a partir de seu inicializador:

```VeroScript
auto count = 3;
auto values = array<int>{1, 2, 3};
```

Uma declaração `auto` deve ter um inicializador. A inferência ocorre na declaração; a variável continua tendo um tipo estático definido depois disso.

## Qualificadores `const` em dois níveis

`const` aplica-se diretamente a tipos e slots de armazenamento (`readonly<T>` foi removido na versão 0.5.1). Para tipos de valor, `const S` e `S const` são equivalentes. Para handles de classe e interface, `const C` torna o objeto de destino somente leitura enquanto permite revincular o slot, `C const` fixa o slot enquanto permite mutação do objeto e `const C const` fixa ambos:

```VeroScript
const int count = 41;
const int& view = count;
print(view);
```

Consulte [Variáveis](variables.md) e [Conversões de tipo](../language-reference/type-conversions.md) para as regras de `const` em dois níveis e a válvula de escape de slot externo `const_cast<T>`.

Os nomes de tipos embutidos `optional`, `weak`, `shared`, `type`, `field_info`, `method_info`, `module_info`, `function_info`, `global_info` e `enum_member_info` são reservados e não podem ser redeclarados por um script.

## Tipos utilitários fornecidos pelo compilador

O VeroScript também fornece `optional<T>`, `weak<T>`, `pair<T, U>` e `shared<T>` / `handle<T>`. Seus construtores, regras de estado, comportamento de propriedade e semântica de entrada de mapa estão documentados em [Tipos utilitários de valor](value-utility-types.md).

`pair<T, U>` e `handle<T>` são tipos genéricos embutidos flexíveis: uma declaração do usuário com o mesmo nome e aridade genérica tem precedência sobre a forma fornecida pelo compilador. Isso difere dos nomes estritamente reservados listados acima.

## Conversões de tipo

Tipos numéricos compatíveis podem ser convertidos de acordo com as regras da linguagem. `string` e `wstring` não podem ser misturados implicitamente; use a função de conversão explícita apropriada ao converter entre tipos de texto.

A permissão de uma conversão depende do tipo de origem, do tipo de destino e do contexto da expressão. Vinculações de host e interfaces genéricas devem usar tipos explícitos em vez de depender de conversões implícitas sempre que possível.

<!-- docs-navigation -->

---

[Documentação do usuário](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../../en-US/language-basics/data-types.md) · [de-DE](../../de-DE/language-basics/data-types.md) · [es-ES](../../es-ES/language-basics/data-types.md) · [fr-FR](../../fr-FR/language-basics/data-types.md) · [it-IT](../../it-IT/language-basics/data-types.md) · [ja-JP](../../ja-JP/language-basics/data-types.md) · [ko-KR](../../ko-KR/language-basics/data-types.md) · [pt-BR](data-types.md) · [ru-RU](../../ru-RU/language-basics/data-types.md) · [zh-CN](../../zh-CN/language-basics/data-types.md) · [zh-TW](../../zh-TW/language-basics/data-types.md)
