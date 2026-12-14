# Arrays

O VeroScript possui duas formas de array: o array dinâmico `array<T>` e o array nativo de tamanho fixo `T[N]`. Ambos oferecem suporte a indexação e iteração por intervalo, mas são tipos diferentes com semânticas de tempo de execução distintas.

## Arrays dinâmicos

`array<T>` é um contêiner dinâmico parametrizado por um tipo de elemento `T`:

```VeroScript
array<int> values = array<int>();
values.push(10);
values.push(20);

print(values[0]);
print(len(values));
```

A inicialização com chaves (tanto copy-list quanto inicialização direta com chaves, avaliadas estritamente da esquerda para a direita) também é suportada; formas entre parênteses com múltiplos elementos como `array<int> a(3, 4);` são rejeitadas:

```VeroScript
array<int> values{1, 2, 3};
```

As operações comuns incluem:

| Operação | Descrição |
| --- | --- |
| `values[index]` | Lê ou modifica um elemento em um índice |
| `values.push(value)` | Adiciona um elemento ao final e retorna o array |
| `values.remove(value)` | Remove o primeiro elemento igual e retorna se ele foi removido |
| `values.remove_at(index)` | Remove o elemento em um índice |
| `values.clear()` | Limpa o array e retorna o array |
| `values.reserve(count)` | Reserva capacidade e retorna o array |
| `values.capacity()` | Retorna a capacidade atual |
| `len(values)` | Retorna o número de elementos |

Todo elemento inserido em um `array<T>` deve corresponder a `T`. Structs e arrays nativos são copiados de acordo com a semântica de valor ao serem inseridos; classes e outros tipos handle mantêm sua semântica de handle.

Arrays dinâmicos são armazenados por meio de um handle de contêiner compartilhado. Atribuir uma variável `array<T>` a outra faz com que ambas as variáveis se refiram ao mesmo array dinâmico. Construa um array independente e copie seus elementos quando for necessária uma cópia independente.

## Arrays nativos de tamanho fixo

Um array nativo coloca seu comprimento após o tipo do elemento e oferece suporte tanto a `= {...}` quanto à inicialização direta com chaves (`int numbers[3]{10, 20, 30};`), além de structured bindings de nível único (`auto [a, b, c] = numbers;`):

```VeroScript
int numbers[3]{10, 20, 30};
```

O comprimento faz parte do tipo. `int[3]`, `int[4]` e `array<int>` são tipos diferentes. Arrays nativos podem ser campos de struct e podem ser multidimensionais:

```VeroScript
struct GridRow
{
	int cells[3] = {1, 2, 3};
};

int matrix[2][3] = {
	{1, 2, 3},
	{4, 5, 6}
};
```

Um array nativo multidimensional consiste em arrays nativos aninhados. `len(matrix)` retorna o comprimento da primeira dimensão, e `len(matrix[0])` retorna o comprimento da segunda dimensão.

Um tipo de array nativo pode ter no máximo 64 dimensões. Cada dimensão pode conter no máximo 65.536 elementos, e o produto achatado de todas as dimensões pode conter no máximo 1.048.576 elementos. Código-fonte que exceda qualquer limite é rejeitado durante a compilação.

## Indexação

Os índices de array começam em `0`:

```VeroScript
array<string> names = array<string>{"Ada", "Linus"};
string first = names[0];
names[1] = "Grace";
```

O resultado de uma expressão de indexação tem o tipo do elemento. Índices não inteiros (como `string`, `bool` ou `double`) são rejeitados em tempo de compilação; um índice inteiro fora do intervalo válido do array atual gera um erro de tempo de execução.

## Iteração por intervalo

Use `for` com dois-pontos para iterar sobre um array. Uma variável de laço comum recebe o valor do elemento:

```VeroScript
array<int> values = array<int>{1, 2, 3};
for (int value : values)
{
	print(value);
}
```

Use uma variável de laço por referência para modificar os elementos originais:

```VeroScript
for (int& value : values)
{
	value += 1;
}
```

Em um array de structs, modificar uma variável de laço por valor não grava de volta no array. Use `T&` para modificar o elemento original. Tanto arrays dinâmicos quanto arrays nativos oferecem suporte à iteração por referência.

## Escolhendo uma forma de array

Use `T[N]` quando o comprimento for fixo e fizer parte do layout dos dados. Use `array<T>` quando o comprimento mudar em tempo de execução ou quando operações como `push` e `remove_at` forem necessárias. Use `array<T>` quando um contêiner mutável precisar ser compartilhado entre funções, e um array nativo quando for necessário um valor de layout fixo.

`len(values)` e `values.capacity()` retornam um `int64` não negativo. Índices lineares, `remove_at(index)` e `reserve(count)` aceitam `int64`; os índices devem satisfazer `0 <= index < len(values)` e as contagens de reserva devem ser não negativas e caber na plataforma host. Os limites de alocação continuam sendo aplicados. As regras de conversão verificada são descritas em [Funções embutidas](../standard-library/builtins.md).

<!-- docs-navigation -->

---

[Documentação do usuário](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../../en-US/language-basics/arrays.md) · [de-DE](../../de-DE/language-basics/arrays.md) · [es-ES](../../es-ES/language-basics/arrays.md) · [fr-FR](../../fr-FR/language-basics/arrays.md) · [it-IT](../../it-IT/language-basics/arrays.md) · [ja-JP](../../ja-JP/language-basics/arrays.md) · [ko-KR](../../ko-KR/language-basics/arrays.md) · [pt-BR](arrays.md) · [ru-RU](../../ru-RU/language-basics/arrays.md) · [zh-CN](../../zh-CN/language-basics/arrays.md) · [zh-TW](../../zh-TW/language-basics/arrays.md)
