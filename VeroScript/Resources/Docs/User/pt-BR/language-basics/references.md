# Referências e semântica de referência

Uma referência cria um alias para um local de armazenamento ou slot de handle existente. Ela não cria um objeto independente e não possui o objeto ao qual se refere. As referências no VeroScript são usadas para parâmetros, aliases locais, iteração por intervalo, acesso a elementos, retornos por referência e capturas por referência em lambdas. Elas não são ponteiros de uso geral em scripts e não oferecem suporte a aritmética de ponteiros.

## Parâmetros de referência

Declare parâmetros de referência com `&` ao final. Os chamadores normalmente passam argumentos diretamente sem prefixo; o compilador vincula a referência automaticamente quando o parâmetro selecionado é uma referência:

```VeroScript
void increment(int& value)
{
	value += 1;
}

int main()
{
	int value = 1;
	increment(value);
	print(value);
	return 0;
}
```

### Desambiguação explícita com `&x`

Você pode escrever `&expression` em um ponto de chamada para indicar explicitamente que o argumento deve ser vinculado a um parâmetro de referência:

- `&x` rejeita parâmetros por valor e temporários sem armazenamento subjacente (e aplica-se apenas a argumentos de chamada, não a expressões de operador).
- Quando existem tanto uma sobrecarga por valor `f(T)` quanto uma sobrecarga por referência `f(T&)` para o mesmo tipo exato, `f(x)` prefere `f(T)` por valor (sem modificar `x`), enquanto `f(&x)` seleciona a sobrecarga por referência `f(T&)` sem ambiguidade.
- `f(x)` e `f(&x)` vinculam-se ao mesmo slot subjacente e selecionam a mesma instanciação de template quando resolvem para a mesma declaração.

Como chamadas comuns como `increment(value)` vinculam `int&` automaticamente, os chamadores devem estar cientes de que uma função que recebe `T&` pode gravar de volta na variável do chamador. Quando um conjunto de sobrecargas possui tanto `f(int&)` quanto `f(double)`, passar uma variável `int` em `f(a)` prefere a correspondência exata `int&` em vez de uma conversão numérica para `double`; escreva `f(cast<double>(a))` para forçar a sobrecarga por valor sem modificar `a`.

## Referências somente leitura e `const` em dois níveis

Para tipos de valor como escalares e structs, `const T&` (e `T const&`) é uma referência somente leitura. Ela pode ser vinculada a uma variável `const`, a uma variável mutável ou a um valor temporário/convertido (criando um slot temporário com escopo de chamada):

```VeroScript
int read_value(const int& value)
{
	return value;
}

int main()
{
	const int value = 42;
	print(read_value(value));
	print(read_value(10 + 5));
	return 0;
}
```

Para handles de classe (`class C`), `const` aplica-se independentemente ao objeto de destino e ao slot de handle:

| Tipo do parâmetro | Pode mutar campos do objeto? | Pode revincular o slot de handle do chamador? |
| --- | --- | --- |
| `C&` | Sim | Sim |
| `C const&` | Sim | Não |
| `const C&` | Não | Sim |
| `const C const&` | Não | Não |

Quando um handle mutável `C` é passado para `const C const&`, o compilador converte o handle uma vez em um slot temporário somente leitura com escopo de chamada, em vez de emprestar diretamente o slot de handle mutável do chamador (de forma consistente com a inicialização local de `const C const&`). Mutações no objeto original por meio de outro handle mutável continuam visíveis, enquanto revincular a variável `C` original do chamador não redireciona o parâmetro durante a chamada. Passar uma variável `const C` empresta diretamente o slot original.

Uma referência mutável não pode ser vinculada a um objeto `const` nem a um retorno por referência `const`. Prefira `const T&` (ou `const C const&`) quando uma função precisa apenas inspecionar um objeto.

### Migração da sintaxe `ref` da versão 0.6.1

A palavra-chave `ref` e o marcador de chamada `ref x` foram removidos na versão 0.7.1. Atualize declarações e chamadas conforme abaixo:

| Sintaxe 0.6.1 | Substituição 0.7.1 | Observações |
| --- | --- | --- |
| `ref T` (tipo de valor ou classe) | `T&` | Referência mutável ao slot. |
| `const ref T` (escalar / struct) | `const T&` | Referência somente leitura de valor. |
| `const ref C` (handle de classe) | `C const&` | **Cuidado:** na 0.6.1, `const ref C` fixava o slot de handle mantendo o objeto `C` mutável. Use `const C const&` somente se quiser tanto o objeto quanto o slot somente leitura. |
| `f(ref x)` | `f(x)` ou `f(&x)` | A vinculação automática `f(x)` é o padrão; use `f(&x)` quando desejar desambiguação explícita. |
| `catch (ref E e)` | `catch (E& e)` | Vinculação de exceção por referência. |

## Aliases locais por referência

Uma variável local pode ser declarada como um alias para um objeto existente:

```VeroScript
int main()
{
	int value = 1;
	int& alias = value;
	const int& view = value;

	alias = 2;
	print(view);
	return 0;
}
```

Tanto `alias` quanto `view` referem-se ao armazenamento de `value`. Uma variável de referência não se torna um objeto independente e não copia seu alvo.

## Referências na iteração por intervalo

Uma variável de intervalo normal recebe um valor de elemento. Para tipos de valor como structs, modificar a variável do laço não grava de volta no contêiner original:

```VeroScript
for (Point point : points)
{
	point.x = 0;
}
```

Use `T&` para tornar a variável do laço um alias para o elemento original:

```VeroScript
for (Point& point : points)
{
	point.x = 0;
}
```

Arrays, arrays nativos de tamanho fixo, deques e valores de mapa oferecem suporte à iteração por intervalo com referência. Use `const T&` para uma coleção somente leitura.

Quando a iteração de mapa precisar tanto da chave quanto do valor, use `pair<K, V>&`; quando apenas o valor for necessário, itere sobre `V&`:

```VeroScript
for (pair<string, int>& entry : counts)
{
	entry.second += 1;
}
```

## Referências a elementos

Um elemento de array ou mapa pode ser passado diretamente como argumento por referência:

```VeroScript
void bump(int& value)
{
	value += 1;
}

bump(values[0]);
bump(counts["total"]);
```

Uma referência a elemento não copia o elemento, portanto alterações feitas por meio dela permanecem no contêiner original após a chamada. Campos aninhados e caminhos de elementos também podem produzir referências, desde que todos os objetos no caminho permaneçam válidos.

## Retornos por referência

Uma função pode retornar uma referência mutável ou somente leitura. Uma expressão que retorna referência permanece um lvalue atribuível e pode ser incrementada ou vinculada a outra referência:

```VeroScript
int Counter = 1;
array<int> Values = array<int>();

int& counter_ref()
{
	return Counter;
}

int& first_value()
{
	return Values[0];
}

const int& read_counter()
{
	return Counter;
}

int main()
{
	Values.push(40);
	counter_ref() += 4;
	first_value() += 2;
	print(read_counter());
	return 0;
}
```

Um retorno por referência deve apontar para um armazenamento que permaneça válido. Ele pode retornar uma variável global, um elemento de contêiner, um campo de objeto ou uma referência existente; não pode retornar uma variável local comum de função cujo armazenamento na pilha termina junto com a função. Uma referência mutável não pode ser vinculada a um retorno por referência `const`.

Uma variável de handle de classe também pode ser revinculada por meio de um retorno por referência: a referência aponta para o slot de handle em vez de copiar um novo objeto. Isso difere do comportamento de identidade compartilhada da própria classe e deve ser documentado explicitamente em uma API.

## Referências e tipos de função

A direção da referência faz parte de um tipo de função. Valores de função e lambdas podem usar `int&` ou `const int&`; as chamadas vinculam argumentos por referência automaticamente (ou aceitam `&value` explícito para desambiguação):

```VeroScript
void add_one(int& value)
{
	value += 1;
}

int main()
{
	function(int&) -> void mutate = add_one;
	int value = 3;
	mutate(value);
	print(value);
	return 0;
}
```

## Classificação de sobrecargas com referências

Quando múltiplas sobrecargas são viáveis, o compilador compara os argumentos aos pares usando dominância de Pareto: um candidato vence se não for pior em nenhum parâmetro e for estritamente melhor em pelo menos um parâmetro.

- **Parâmetro único do mesmo tipo**: Quando `f(T)` e `f(T&)` (ou `f(const T&)`) possuem correspondências de tipo igualmente exatas em um único argumento `x`, `f(x)` prefere `f(T)` por valor (e um temporário da mesma forma prefere `f(T)` em vez de `f(const T&)`); passe `f(&x)` para selecionar `f(T&)` e gravar de volta em `x`. Quando apenas `f(T&)` e `f(const T&)` existem, um lvalue mutável prefere `f(T&)` e um lvalue somente leitura prefere `f(const T&)`. Uma correspondência exata `T&` ainda vence uma conversão numérica implícita (por exemplo, `f(int&)` vence `f(double)` para uma variável `int`).
- **Ambiguidade genuína multiparâmetro**: Quando parâmetros diferentes favorecem candidatos diferentes (por exemplo, `f(int, int&)` vs `f(int&, int)` chamados como `f(a, b)`), nenhum candidato domina e a chamada é genuinamente ambígua. Use `f(a, &b)` ou `f(&a, b)` para selecionar a sobrecarga pretendida.
- **Expressões de operador**: `&x` explícito é apenas um marcador de argumento de chamada e nunca é usado em expressões de operador (`a + b`, `a[i]`).

```VeroScript
int pick(int value) { return 1; }
int pick(int& value) { value = 8; return 2; }

int main()
{
	int x = 3;
	assert(pick(x) == 1 && x == 3);
	assert(pick(&x) == 2 && x == 8);
	return 0;
}
```

## Restrições e tempo de vida

- Parâmetros de referência mutável não podem ter valores padrão. Parâmetros de referência somente leitura podem usar valores padrão literais suportados, que vinculam temporários pertencentes ao chamador. Parâmetros de referência não podem ser variádicos.
- Referências não possuem objetos, não oferecem suporte a aritmética de ponteiros nem estendem automaticamente o tempo de vida de objetos comuns.
- `T&`, `T const&`, `const T&` e `const T const&` afetam tipos de função, sobrecargas e verificações de vinculação.
- Um temporário vinculado a uma referência somente leitura vive durante toda a chamada envolvente; retornar ou capturar uma referência para um temporário é rejeitado.
- Uma referência comum deve ser usada enquanto seu armazenamento de destino permanecer válido.
- Capturas por referência em lambdas usam células de referência compartilhadas gerenciadas, de modo que uma closure pode sobreviver com segurança à função que a criou; consulte [Lambdas e valores de função](lambdas.md).

Exemplos executáveis de referências estão listados no [Índice de exemplos](../examples.md).

Uma referência a elemento de contêiner empresta o contêiner e a entrada originais. Revincular a variável do contêiner não a redireciona. Atribuição no local, adição ao final e inserção não relacionada em mapa preservam o alvo; uma entrada expirada ou uma posição ocupada por outro elemento gera um diagnóstico de referência inválida. Retornos por referência gerenciados e capturas de lambda mantêm suas regras existentes de tempo de vida.

<!-- docs-navigation -->

---

[Documentação do usuário](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../../en-US/language-basics/references.md) · [de-DE](../../de-DE/language-basics/references.md) · [es-ES](../../es-ES/language-basics/references.md) · [fr-FR](../../fr-FR/language-basics/references.md) · [it-IT](../../it-IT/language-basics/references.md) · [ja-JP](../../ja-JP/language-basics/references.md) · [ko-KR](../../ko-KR/language-basics/references.md) · [pt-BR](references.md) · [ru-RU](../../ru-RU/language-basics/references.md) · [zh-CN](../../zh-CN/language-basics/references.md) · [zh-TW](../../zh-TW/language-basics/references.md)
