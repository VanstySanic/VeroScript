# Operadores

Operadores calculam, comparam, combinam ou modificam valores de expressões. O VeroScript oferece suporte a operadores aritméticos, de comparação, lógicos, bit a bit, de atribuição, de indexação, de acesso a membros e condicionais.

## Categorias de operadores

| Categoria | Operadores |
| --- | --- |
| Aritméticos | `+`, `-`, `*`, `/`, `%` |
| Comparação | `==`, `!=`, `<`, `>`, `<=`, `>=`, `in` |
| Lógicos | `!`, `&&`, `||` |
| Bit a bit | `&`, `|`, `^`, `<<`, `>>` |
| Atribuição | `=`, `+=`, `-=`, `*=`, `/=`, `%=`, `&=`, `|=`, `^=`, `<<=`, `>>=` |
| Incremento/decremento | `++`, `--` |
| Condicional | `condition ? when_true : when_false` |
| Acesso | `.`, `::`, `[]`, `()` |

## Precedência e associatividade

Os níveis a seguir estão ordenados da menor para a maior precedência:

| Nível | Operadores | Associatividade |
| --- | --- | --- |
| Atribuição | `=`, `+=`, `-=`, `*=`, `/=`, `%=`, `&=`, `|=`, `^=`, `<<=`, `>>=` | direita |
| Condicional | `?:` | direita |
| OU lógico | `||` | esquerda |
| E lógico | `&&` | esquerda |
| OU bit a bit | `|` | esquerda |
| XOR bit a bit | `^` | esquerda |
| E bit a bit | `&` | esquerda |
| Comparação | `==`, `!=`, `<`, `>`, `<=`, `>=`, `in` | esquerda |
| Deslocamento | `<<`, `>>` | esquerda |
| Aditivos | `+`, `-` | esquerda |
| Multiplicativos | `*`, `/`, `%` | esquerda |
| Prefixo | `!`, `~`, `+`/`-` unário, `++`/`--` prefixado, `new`, `delete`, casts e `&` (marcador explícito de argumento por referência) | direita |
| Sufixo/acesso | chamadas `()`, indexação `[]`, `.`, `::`, `++`/`--` posfixado | esquerda |

`&&` e `||` avaliam seu operando esquerdo primeiro e fazem curto-circuito. `?:` avalia sua condição primeiro e, em seguida, exatamente um ramo. Fora dessas garantias, não dependa da ordem relativa de avaliação de operandos ou argumentos de função quando efeitos colaterais importarem; divida esse trabalho em instruções separadas. A sobrecarga de operadores nunca altera a precedência nem a associatividade. O VeroScript não possui um operador vírgula genérico; expressões separadas por vírgula são suportadas apenas nas cláusulas de inicialização e iteração de um `for` clássico.

Operadores têm precedência e associatividade definidas pela linguagem. Use parênteses para tornar explícita a ordem de cálculo:

```VeroScript
int result = (a + b) * c;
bool valid = (value >= minimum) && (value <= maximum);
```

## Operadores aritméticos

`+`, `-`, `*`, `/` e `%` executam operações numéricas. `+` também pode concatenar valores do mesmo tipo de texto:

```VeroScript
int total = 10 + 2;
int remainder = total % 3;
string message = "value: " + to_string(total);
```

`string` e `wstring` não podem ser concatenadas diretamente entre si.

## Operadores de comparação e lógicos

Operadores de comparação produzem resultados booleanos. O operador de pertinência `in` verifica se um valor está presente em um conjunto (`set`, `multiset`, `ordered_multiset`) ou se uma chave existe em um mapa (`map`, `multimap`, `ordered_map`, `ordered_multimap`). Arrays comuns (`array<T>` e arrays fixos) são rejeitados por `in`. Operadores lógicos combinam expressões booleanas:

```VeroScript
bool in_range = value >= 0 && value <= 100;
bool invalid = value < 0 || value > 100;
bool enabled = !disabled;
bool has_key = "timeout" in settings;
```

Como os operadores de igualdade (`==`, `!=`) e relacionais (`<`, `>`, `<=`, `>=`) compartilham o mesmo nível de precedência associativo à esquerda, coloque parênteses explicitamente em comparações mistas: `1 < 2 == true` é avaliado como `(1 < 2) == true` (`true`, e editores emitem uma dica de agrupamento), enquanto `true == 1 < 2` é analisado como `(true == 1) < 2` e gera um erro de tipo em tempo de compilação; escreva `true == (1 < 2)`.

## Operadores de atribuição

`=` realiza atribuição comum. A atribuição composta combina uma operação com atribuição:

```VeroScript
value = 10;
value += 2;
value *= 3;
```

Ambos os lados de uma atribuição devem satisfazer as regras de conversão da linguagem. A atribuição não altera o tipo estático da variável à esquerda. Atribuições compostas (`+=`, `-=`, etc.) e `++`/`--` prefixados/posfixados convertem e gravam o valor atualizado de volta no tipo declarado do slot de destino (por exemplo, slots `int8` ou `uint16` preservam sua largura escalar e sinal declarados em vez de ampliar o slot).

## Operadores de acesso

O operador de indexação `[]` acessa um elemento de array ou contêiner. `.` e `::` são estritamente separados de acordo com a entidade à esquerda:

- Use `.` para expressões de valor e instância: campos de instância, métodos de instância e membros estáticos acessados por meio de uma instância (`obj.static_member`).
- Use `::` para entidades de escopo e tipo: namespaces (`std::print`, `Math::add`), membros estáticos em um tipo (`Counter::total`), tipos aninhados, valores de enum (`Color::Red`), `Super::member` e chamadas explícitas a métodos ancestrais (`obj.Base::value()`).

```VeroScript
int first = values[0];
point.x = 10;
Color color = Color::Red;
```

Usar `.` em um namespace, tipo, enum ou `Super` (como `std.print`, `Color.Red`, `Counter.total` ou `Super.value()`), ou usar `::` em uma expressão de instância comum (como `point::x`), é um erro de compilação. Um `::` inicial começa a busca no escopo global/raiz (por exemplo `::std::print` ou `::Math::add`) e não faz fallback para o namespace atual, aliases locais nem diretivas `using namespace`.

## Sobrecarga de operadores

Tipos definidos pelo usuário podem declarar métodos de operador para que o tipo participe de operações selecionadas. Uma sobrecarga deve satisfazer as regras de parâmetros e tipo de retorno do compilador; não sobrecarregue um operador com um significado surpreendente para o tipo.

Um operador-membro usa o objeto atual como seu operando esquerdo implícito. Uma função de operador não membro pode declarar seus operandos explicitamente:

```VeroScript
class Vec
{
public:
	int x;

	Vec(int value)
	{
		x = value;
	}

	Vec operator+(Vec other)
	{
		return Vec(x + other.x);
	}

	void operator+=(Vec other)
	{
		x = x + other.x;
	}

	bool operator==(Vec other)
	{
		return x == other.x;
	}

	int operator[](int index)
	{
		return x + index;
	}
};

Vec operator+(int value, Vec vector)
{
	return Vec(value + vector.x);
}

Vec sum = Vec(3) + Vec(4);
Vec shifted = 1 + Vec(2);
int item = sum[0];
```

Sobrecargas de operador podem cobrir operações binárias e unárias, atribuição composta, indexação e sintaxe de chamada de função. Um tipo também pode declarar um operador de conversão como `bool operator bool()` para que um objeto possa ser convertido explicitamente em um valor booleano:

```VeroScript
class Token
{
public:
	int value = 42;
	bool operator bool()
	{
		return value != 0;
	}
};

int main()
{
	Token token = Token();
	bool available = token;
	print(available);
	return 0;
}
```

Os operadores booleanos embutidos `&&` e `||` sempre permanecem com curto-circuito; sobrecargas definidas pelo usuário não os substituem. Um candidato de operador definido pelo usuário só é considerado quando pelo menos um operando pertence a um tipo de usuário ou de host sobrecarregável, portanto um operador que exigiria converter dois operandos primitivos não é selecionado.

Algumas formas de comparação podem obter comportamento espelhado a partir de um operador base declarado, como usar `operator<` para dar suporte à direção inversa. Prefira declarar operadores que expressem diretamente a semântica do tipo e mantenha operadores sobrecarregados consistentes com seu significado familiar.

## Referências em sobrecargas de operadores

Operandos de operadores e chamadas comuns vinculam parâmetros de referência automaticamente: `a + b` e `a[i]` não usam o marcador de argumento de chamada `&x` (que se aplica apenas a chamadas de função/método/construtor, não a expressões de operador). `T&` aceita armazenamento gravável do mesmo tipo canônico (após normalização de aliases); rejeita objetos `const`, temporários e conversões numéricas. `const T&` aceita armazenamento somente leitura e temporários convertidos.

Quando sobrecargas candidatas possuem exatamente o mesmo tipo de operando em uma única posição de parâmetro/operando, um candidato por valor tem preferência sobre um candidato por referência (e entre `T&` e `const T&` apenas, um lvalue mutável prefere `T&` enquanto um lvalue somente leitura prefere `const T&`). Quando múltiplos operandos favorecem candidatos diferentes (por exemplo, um candidato é melhor no operando esquerdo e outro é melhor no operando direito), nenhum candidato domina e o compilador rejeita a expressão como genuinamente ambígua.

Um operador que retorna `T&` pode ser usado como destino de atribuição ou como alias local. Um resultado `const T&` é somente leitura. Restrições de `const` do receptor e de acesso a membros também se aplicam a operadores sobrecarregados. Verificações de tempo de vida de retorno por referência continuam sendo aplicadas; `return this` refere-se ao handle do objeto atual.

Incremento/decremento prefixado não usa parâmetros explícitos de membro; posfixado usa uma tag `int` por valor. Uma sobrecarga livre prefixada recebe o operando, e uma sobrecarga livre posfixada recebe o operando mais a tag. Uma sobrecarga explícita determina seu valor de retorno: uma atribuição composta `void` não pode ser usada como valor de objeto, e um resultado não `void` não é atribuído automaticamente de volta ao destino.

`operator()` aceita argumentos padrão e os parâmetros variádicos tipados da linguagem. Outros operadores não podem usar nenhum dos dois. `operator=` membro recebe um parâmetro; `operator=` livre é rejeitado. A inicialização na declaração mantém seu comportamento de inicialização existente.

Apenas `operator()` e `operator[]` podem ser declarados como `static`. Operadores herdados usam os argumentos genéricos de seu tipo declarante. Campos estáticos e globais de namespace podem vincular parâmetros de referência; um campo de uma struct temporária não pode vincular uma referência mutável.

Essas regras estendem o modelo de operadores existente do VeroScript. `operator[]`/`operator()` livres, comparações espelhadas e atribuição composta sintetizada continuam sendo extensões da linguagem. Handles de classe e valores de struct mantêm a semântica do VeroScript; isso não é suporte completo a ponteiros, referências rvalue ou movimentação do C++.

Os exemplos desta seção têm como alvo os backends de execução VM, misto e JIT. Exportadores de código-fonte AOT têm limites de capacidade separados: as novas combinações de operador por referência, sobrecargas de atribuição, tags posfixadas e padrões/variádicos chamáveis ainda não são exportados e são rejeitados explicitamente.

```VeroScript
class Cell
{
public:
	int value = 0;
	int& operator[](int index)
	{
		return value;
	}
	const int& operator[](int index) const { return value; }
	void operator()(int& target, const int& delta = 1) const { target += delta; }
	Cell& operator=(const int& next)
	{
		value = next;
		return this;
	}
	Cell& operator++()
	{
		value++;
		return this;
	}
	Cell operator++(int tag)
	{
		Cell old = Cell();
		old.value = value;
		value++;
		return old;
	}
};

void main()
{
	Cell cell = Cell();
	cell[0] = 3;
	cell[0] += 2;
	int number = 4;
	cell(number);             // number == 5
	cell(number, 2);          // number == 7
	print((cell++).value);    // 5
	print((++cell).value);    // 7
	(cell = 9)[0] = 10;
	const Cell view = cell;
	print(view[0]);           // 10
}
```

<!-- docs-navigation -->

---

[Documentação do usuário](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../../en-US/language-basics/operators.md) · [de-DE](../../de-DE/language-basics/operators.md) · [es-ES](../../es-ES/language-basics/operators.md) · [fr-FR](../../fr-FR/language-basics/operators.md) · [it-IT](../../it-IT/language-basics/operators.md) · [ja-JP](../../ja-JP/language-basics/operators.md) · [ko-KR](../../ko-KR/language-basics/operators.md) · [pt-BR](operators.md) · [ru-RU](../../ru-RU/language-basics/operators.md) · [zh-CN](../../zh-CN/language-basics/operators.md) · [zh-TW](../../zh-TW/language-basics/operators.md)
