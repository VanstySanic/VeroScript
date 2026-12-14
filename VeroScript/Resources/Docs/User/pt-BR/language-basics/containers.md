# Contêineres

Os tipos de contêiner do VeroScript usam argumentos genéricos para descrever seus tipos de elemento ou chave/valor. Com exceção dos arrays nativos de tamanho fixo, os contêineres são geralmente representados por handles compartilhados; atribuir um contêiner a outra variável pode fazer com que ambas as variáveis se refiram ao mesmo objeto contêiner.

## Regras comuns

Os tipos de contêiner usam colchetes angulares para argumentos de tipo, oferecem suporte tanto à inicialização copy-list (`= {...}`) quanto à inicialização direta com chaves (`array<int> values{1, 2, 3};`, avaliadas estritamente da esquerda para a direita), e `len` retorna a contagem de elementos ou entradas:

```VeroScript
array<int> values{1, 2, 3};
map<string, int> counts = map<string, int>();
auto item = pair(1, "x");

print(len(values));
print(len(counts));
print(item.first);
```

O tipo integrado `pair<A, B>` oferece suporte à construção com dois valores e à CTAD (`pair(1, "x")` / `pair{1, "x"}`), e é desempacotado de forma limpa com structured bindings locais (`auto [k, v] = item;`). Os elementos inseridos devem corresponder ao tipo de elemento declarado; tipos incorretos de índice ou de chave de mapa (como indexar `map<int, int>` com `string` ou `int64`) são rejeitados em tempo de compilação. Tipos de valor, como structs, são copiados na inserção; classes e outros tipos handle mantêm sua semântica de handle.

A maioria dos contêineres oferece suporte à iteração por intervalo. Uma variável de laço por valor recebe uma cópia do elemento; uma variável de laço `T&` pode modificar o elemento no contêiner. Mapas também oferecem suporte à iteração por valor, chave e entrada chave/valor.

## `map` e `ordered_map`

`map<K, V>` associa chaves a valores e usa indexação para acessar um valor:

```VeroScript
map<string, int> scores = map<string, int>();
scores["alice"] = 95;
scores["bob"] = 88;

print(scores["alice"]);
print(scores.has("bob"));
```

As operações comuns incluem:

| Operação | Descrição |
| --- | --- |
| `m[key]` | Lê ou grava o valor para uma chave |
| `key in m` | Testa se uma chave existe (operador de pertinência; também funciona em conjuntos) |
| `m.has(key)` | Testa se uma chave existe |
| `m.remove(key)` | Remove uma chave e retorna se ela foi removida |
| `m.keys()` | Retorna as chaves como `array<K>` |
| `m.values()` | Retorna os valores como `array<V>` |
| `m.entries()` | Retorna as entradas chave/valor como um array |
| `m.clear()` | Limpa o mapa |
| `len(m)` | Retorna o número de chaves |

`map` é não ordenado; a ordem retornada por `keys()` não é especificada. `ordered_map` preserva a ordem da primeira inserção de chaves distintas. Atualizar uma chave existente não altera sua posição.

Uma classe de script pode ser usada como chave em um mapa ou como membro de um conjunto, incluindo as variantes ordenadas e múltiplas. Os contêineres mantêm esses objetos com referência forte e comparam sua identidade. Duas instâncias distintas permanecem separadas mesmo quando seus campos coincidem. Uma referência de script nula não possui identidade de chave.

## Elegibilidade de chaves, conceitos padrão e chaves de struct de script

Todos os sete contêineres associativos (`map`, `ordered_map`, `multimap`, `ordered_multimap`, `set`, `multiset`, `ordered_multiset`) compartilham uma única verificação unificada de elegibilidade de chave. Aliases de tipo declarados com `using` ou `typedef` (por exemplo `using Index = int;`) são resolvidos de forma transparente tanto em declarações diretas (`map<Index, int>`, `set<Index>`) quanto em instanciações genéricas.

### Categorias de chave suportadas

| Tipo de chave | Regra de igualdade e armazenamento |
| --- | --- |
| Escalares embutidos e strings | `char`, `int`, `unsigned int`, `int64`, `uint64`, `string`, `wstring` (e seus aliases) são comparados por valor. |
| Enums | Enums com escopo e enums de host elegíveis preservam a identidade do tipo enum e são comparados por valor. |
| Classes de script, classes de host, `shared<T>` / `handle<T>` | Mantidos com referência forte e comparados por **identidade da instância ou do wrapper**, ignorando campos e qualquer `operator==` ou `hash()` definido pelo usuário. Handles nulos ou inválidos são rejeitados. |
| Structs de host | Armazenados por cópia quando o host registra callbacks de clone, igualdade e hash para o tipo. |
| Structs de script | Armazenados como **instantâneos de valor independentes** e comparados por valor quando a struct satisfaz o contrato de chave de valor v1 abaixo. |
| Tipos rejeitados | `bool`, `float`, `double`, `variant`, interfaces, `weak<T>` e contêineres dinâmicos não podem ser chaves. |

### `std::Equatable<T>`, `std::Hashable<K>`, `std::hash` e `std::key_equal`

O namespace `std` fornece dois conceitos independentes de parâmetro único e duas funções de protocolo de chave:

- `std::Equatable<T>`: satisfeito quando `requires(const T a, const T b) { { a == b } -> bool; }` é válido.
- `std::Hashable<K>`: satisfeito quando `K` possui um protocolo completo de chave de contêiner. Uma classe com `operator==` excluído ainda satisfaz `std::Hashable<K>` (por identidade) enquanto falha em `std::Equatable<K>`; uma struct apenas com `operator==` satisfaz `std::Equatable<T>`, mas não `std::Hashable<T>`.
- `std::hash(k) -> uint64` e `std::key_equal(a, b) -> bool`: invocam exatamente o protocolo de chave usado pelos contêineres associativos (com empréstimo automático somente leitura; `std::hash<K>(k)` / `std::key_equal<K>(a, b)` explícitos também são suportados).

### Chaves de valor de struct de script (contrato v1)

Para usar uma `struct K` de script como chave de mapa ou elemento de conjunto:

1. **Métodos obrigatórios**: `K` deve declarar um `bool operator==(const K& other) const` público, não excluído e não template (que pode ser `= default`) e `uint64 hash() const`. Apenas a igualdade implícita membro a membro não é suficiente.
2. **Campos de valor copiáveis**: `K` deve ser copiável membro a membro (construtor de cópia implícito ou `= default`; construtores normais personalizados são permitidos e um construtor padrão não é obrigatório). Campos de instância e campos de base podem ser inteiros, `char`, `bool`, `string`, enums ou structs de script copiáveis aninhadas. Campos de referência, campos `mutable`, campos de ponto flutuante (`float`/`double`), handles de classe, wrappers, contêineres e construtores de cópia ou destrutores definidos pelo usuário são rejeitados para chaves de struct na v1.
3. **Obrigação de consistência de hash**: `operator==` deve ser reflexivo, simétrico e transitivo, e `std::key_equal(a, b)` deve implicar `std::hash(a) == std::hash(b)`. Ambos os métodos devem ser estáveis e livres de efeitos colaterais observáveis. Os valores de hash não têm garantia de estabilidade entre processos, arquiteturas ou versões.
4. **Instantâneo, mutação e reentrância**: inserir uma chave de struct armazena um instantâneo independente; mutar a variável do chamador ou uma cópia retornada por `keys()` / `entries()` não altera as chaves armazenadas. A iteração direta de entradas de mapa (`pair<K, V>&`) proíbe mutar `.first`. Reentrar no mesmo contêiner enquanto `hash()` ou `operator==` de sua chave estiver em execução é rejeitado, e exceções deixam o estado do contêiner inalterado.

```VeroScript
struct Key
{
	int id = 0;

	Key(int n)
	{
		id = n;
	}

	bool operator==(const Key& other) const = default;

	uint64 hash() const
	{
		return cast<uint64>(id & 1); // intentional hash collision for 1 and 3
	}
};

template<std::Hashable K>
bool containsKey(std::map<K, int> m, K k)
{
	return k in m;
}

int main()
{
	Key a = Key(1);
	Key b = Key(1);
	Key c = Key(3);
	print(std::hash(a) == std::hash(c)); // true (collision)
	print(std::key_equal(a, c));         // false

	std::map<Key, int> m = std::map<Key, int>();
	m[a] = 10;
	m[c] = 30;
	m[b] = 11;
	a.id = 9;
	print(len(m));              // 2
	print(m[b]);                // 11
	print(m[c]);                // 30
	print(containsKey(m, a));   // false
	return 0;
}
```

## `multimap` e `ordered_multimap`

`multimap<K, V>` permite que uma chave tenha múltiplos valores. Use `add` para acrescentar um valor; a indexação retorna o `array<V>` associado à chave:

```VeroScript
multimap<string, int> grouped = multimap<string, int>();
grouped.add("alpha", 1).add("alpha", 2);

print(grouped["alpha"][0]);
print(len(grouped["alpha"]));
```

`remove(key)` remove todos os valores armazenados sob essa chave. `ordered_multimap` preserva adicionalmente a ordem da primeira inserção de chaves distintas.

## `set` e `multiset`

`set<T>` armazena elementos únicos. Adicionar um elemento existente não cria um segundo elemento:

```VeroScript
set<string> names = set<string>();
names.add("alice");
names.add("alice");
print(names.has("alice"));
```

`remove(value)` remove um elemento, e `clear()` esvazia o conjunto. `multiset<T>` permite valores repetidos e fornece `count(value)`:

```VeroScript
multiset<int> numbers = {2, 1, 2, 3, 2};
print(numbers.count(2));
numbers.remove(2);
```

Em um `multiset`, `remove(value)` remove uma ocorrência. `ordered_multiset` preserva a ordem da primeira inserção de valores distintos.

## Filas, pilhas, filas de prioridade e deques

| Tipo | Semântica | Operações comuns |
| --- | --- | --- |
| `queue<T>` | Primeiro a entrar, primeiro a sair (FIFO) | `push`, `pop`, `front` |
| `stack<T>` | Último a entrar, primeiro a sair (LIFO) | `push`, `pop`, `top` |
| `priority_queue<T>` | Remove por prioridade; a implementação atual retorna o maior primeiro | `push`, `pop`, `top` |
| `deque<T>` | Inserção e remoção em ambas as extremidades, além de indexação por inteiro | `push_front`, `push_back`, `pop_front`, `pop_back` |

Por exemplo, `queue<T>` adiciona no final e remove do início, enquanto `stack<T>` adiciona e remove no topo. Use `len` para obter o número atual de elementos.

## Iteração em mapas

Um mapa pode ser iterado por valor ou por entrada chave/valor:

```VeroScript
map<string, int> scores = map<string, int>();
scores["alice"] = 95;

for (int value : scores)
{
	print(value);
}

for (pair<string, int>& entry : scores)
{
	entry.second += 1;
}
```

Você também pode iterar sobre `scores.keys()` e acessar cada valor com `scores[key]`. A ordem de um mapa não ordenado não deve ser usada como lógica do programa.

### Instantâneos e visões de entrada

`m.entries()` retorna um `array<pair<K, V>>` de instantâneos de valor. Um `pair<K, V>&` obtido ao iterar `m` diretamente é uma visão gravável da entrada do mapa. Não use uma referência a um elemento de `m.entries()` como se fosse uma referência dentro do mapa; modifique o mapa por meio da iteração direta de entradas ou de `m[key]`.

## `channel`

`channel<T>` é um handle compartilhado usado para comunicação entre tarefas concorrentes. A biblioteca padrão `concurrent.vs` fornece as funções `channel_send`, `channel_recv` e `channel_close`:

```VeroScript
import "concurrent.vs";

channel<int> values = channel<int>();
std::concurrent::channel_send(values, 42);
int result = std::concurrent::channel_recv(values);
std::concurrent::channel_close(values);
```

Canais são normalmente usados com `spawn`, `join` e funções de tarefa. O comportamento de bloqueio, os tipos transferíveis e o tempo de vida das tarefas pertencem à referência do runtime de concorrência, e não à referência geral de contêineres.

Comprimentos de contêineres e contagens de elementos, incluindo `multiset.count(value)`, retornam um `int64` não negativo. Índices de deque usam `int64`, enquanto chaves de mapa mantêm seu tipo de chave declarado. Consulte [Funções embutidas](../standard-library/builtins.md) para regras de conversão de comprimento e intervalo, e [Concorrência](../standard-library/concurrent.md) para contagens e capacidades de canais.

<!-- docs-navigation -->

---

[Documentação do usuário](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../../en-US/language-basics/containers.md) · [de-DE](../../de-DE/language-basics/containers.md) · [es-ES](../../es-ES/language-basics/containers.md) · [fr-FR](../../fr-FR/language-basics/containers.md) · [it-IT](../../it-IT/language-basics/containers.md) · [ja-JP](../../ja-JP/language-basics/containers.md) · [ko-KR](../../ko-KR/language-basics/containers.md) · [pt-BR](containers.md) · [ru-RU](../../ru-RU/language-basics/containers.md) · [zh-CN](../../zh-CN/language-basics/containers.md) · [zh-TW](../../zh-TW/language-basics/containers.md)
