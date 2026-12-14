# Funções

Uma função é uma declaração chamável nomeada com uma lista de parâmetros e um tipo de retorno. Funções podem ser definidas no escopo de módulo ou como membros de uma struct, classe ou interface.

## Declarações de função

Uma declaração de função contém um tipo de retorno, um nome, uma lista de parâmetros e um corpo:

```VeroScript
int add(int left, int right)
{
	return left + right;
}
```

`void` indica que a função não retorna um valor:

```VeroScript
void print_message(string message)
{
	print(message);
}
```

## O ponto de entrada `main`

Um ponto de entrada de aplicação pode retornar `int` ou `void` e pode receber no máximo um parâmetro `string[]`. Um valor de retorno `int` torna-se o código de saída do processo; `void` é tratado como `0`. O parâmetro de entrada não pode ser uma referência, variádico nem ter valor padrão:

```VeroScript
int main(string[] args)
{
	if (len(args) == 0)
	{
		return 2;
	}
	print(args[0]);
	return 0;
}
```

Apenas o módulo de entrada pode fornecer `main`; um módulo de biblioteca não pode definir um ponto de entrada de aplicação.

Quando `int main` retorna normalmente ou atinge sua chave de fechamento sem um `return` explícito, o código de resultado é o valor retornado ou `0`. `exit(n)` tem precedência sobre o valor de retorno de `main`, e `exit(0)` ainda registra que o script solicitou explicitamente a saída. Para as APIs do motor, um `ExitCode` diferente de zero não significa por si só que o motor falhou; o host deve inspecionar `bSuccess`, `ExitCode` e `bExitRequested` em conjunto.

Parâmetros e variáveis locais no corpo da função seguem as regras normais de escopo de função e de bloco.

## Parâmetros e valores de retorno

Os argumentos são associados aos parâmetros na ordem de declaração. Seus tipos devem satisfazer as regras de conversão da linguagem:

```VeroScript
double average(double total, int count)
{
	return total / count;
}
```

O tipo de uma expressão `return` deve ser compatível com o tipo de retorno da função. Uma função `void` pode usar `return` sem expressão para encerrar a execução antecipadamente.

## Argumentos padrão

Um parâmetro pode fornecer um valor padrão. Se o chamador omitir esse argumento, a expressão padrão declarada é usada:

```VeroScript
int clamp(int value, int minimum = 0, int maximum = 100)
{
	if (value < minimum)
	{
		return minimum;
	}
	if (value > maximum)
	{
		return maximum;
	}
	return value;
}

int main()
{
	print(clamp(120));
	print(clamp(-1, -10, 10));
}
```

Parâmetros padrão devem formar uma sequência final na lista de parâmetros. Não coloque um parâmetro obrigatório após um opcional.

## Sobrecarga de funções

Múltiplas funções com o mesmo nome podem ser declaradas em um mesmo escopo quando suas listas de parâmetros as distinguem:

```VeroScript
int abs_value(int value)
{
	return value < 0 ? -value : value;
}

double abs_value(double value)
{
	return value < 0.0 ? -value : value;
}
```

Quando uma função é chamada, o compilador seleciona uma sobrecarga usando o nome, a quantidade de argumentos, os tipos dos argumentos e as conversões disponíveis. Se múltiplos candidatos corresponderem igualmente bem, a compilação falha com ambiguidade de sobrecarga.

## Parâmetros de referência

Parâmetros de referência permitem que uma função modifique um objeto pertencente ao seu chamador usando `&` ao final (`T&`, `const T&`). Os chamadores normalmente passam argumentos diretamente; o compilador vincula a referência automaticamente, e `&value` pode ser escrito explicitamente para desambiguar sobrecargas:

```VeroScript
void increment(int& value)
{
	value += 1;
}

int main()
{
	int value = 1;
	increment(value);
}
```

O VeroScript não possui um tipo de ponteiro de uso geral em scripts, e referências não oferecem suporte a aritmética de ponteiros. Consulte [Referências](references.md) para `const` em dois níveis, desambiguação explícita com `&x` e classificação de sobrecargas.

## Dedução de tipo de retorno e tipos de retorno finais

Funções livres, métodos estáticos, métodos não virtuais e funções genéricas podem deduzir seu tipo de retorno com `auto`, `auto&`, `const auto&` ou `decltype(auto)`, ou declarar um tipo de retorno final explícito com `auto name(...) -> ReturnType`:

```VeroScript
auto scale(int x) -> double
{
	return x * 1.5;
}

auto double_it(int x)
{
	return x * 2;
}

int GlobalCounter = 1;
decltype(auto) counter_ref()
{
	return (GlobalCounter);
}

int main()
{
	assert(double_it(3) == 6);
	assert(scale(2) == 3.0);
	counter_ref() = 9;
	assert(GlobalCounter == 9);
	return 0;
}
```

- `auto` comum remove referências e `const` de nível superior; `decltype(auto)` preserva o tipo exato (incluindo o caráter de referência) da expressão de retorno, mantendo as verificações de tempo de vida para retornos por referência.
- Todas as instruções `return` alcançáveis devem concordar exatamente com o mesmo tipo; corpos vazios ou apenas com `return;` deduzem `void`.
- Listas entre chaves isoladas (`return {3, 4};`), `null`/`nullptr` isolados, `-> auto`, `auto main(...)`, métodos virtuais/de interface e declarações nativas não podem usar dedução de tipo de retorno.

## Parâmetros genéricos abreviados

Funções livres comuns e métodos não virtuais podem usar parâmetros `auto`, `auto&` ou `const auto&` como abreviação para parâmetros de template:

```VeroScript
auto add_any(auto a, auto b)
{
	return a + b;
}

void bump_any(auto& value)
{
	value += 1;
}

int main()
{
	int n = 2;
	bump_any(n);
	assert(add_any(n, 4) == 7);
	assert(add_any(1, 2.5) == 3.5);
	return 0;
}
```

Cada parâmetro `auto` introduz um parâmetro de template independente. `auto...`, marcadores aninhados como `array<auto>` e parâmetros `auto` abreviados em métodos virtuais, `main` ou construtores não são suportados.

## Parâmetros variádicos tipados vs. pacotes de parâmetros

Uma função pode usar `T... name` para declarar uma sequência homogênea de argumentos com um único tipo de elemento:

```VeroScript
void print_all(string... values)
{
	for (string value : values)
	{
		print(value);
	}
}
```

Dentro da função, um parâmetro variádico tipado homogêneo (`T... name`) comporta-se como um `array<T>` (portanto `values...` e `sizeof...(values)` são rejeitados nele). Ele deve ser o último parâmetro, não pode ter valor padrão e não pode ser uma referência (`T&...` existe apenas para pacotes de parâmetros de template). Para pacotes de parâmetros heterogêneos elemento por elemento (`template<typename... Ts> void f(Ts... args)`) e expressões fold, consulte [Genéricos](generics.md).

## Valores de função e lambdas

Funções podem ser passadas como valores, e lambdas podem criar funções anônimas. Um tipo de função descreve sua lista de parâmetros e seu tipo de retorno:

```VeroScript
int apply(function(int) -> int operation, int value)
{
	return operation(value);
}

int main()
{
	function(int) -> int increment = function(int value) -> int => value + 1;
	print(apply(increment, 41));
}
```

`fn` é uma grafia abreviada para `function`. Regras de captura para valores de função e lambdas, bem como funções genéricas e funções-membro, são abordadas em referências dedicadas.

<!-- docs-navigation -->

---

[Documentação do usuário](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../../en-US/language-basics/functions.md) · [de-DE](../../de-DE/language-basics/functions.md) · [es-ES](../../es-ES/language-basics/functions.md) · [fr-FR](../../fr-FR/language-basics/functions.md) · [it-IT](../../it-IT/language-basics/functions.md) · [ja-JP](../../ja-JP/language-basics/functions.md) · [ko-KR](../../ko-KR/language-basics/functions.md) · [pt-BR](functions.md) · [ru-RU](../../ru-RU/language-basics/functions.md) · [zh-CN](../../zh-CN/language-basics/functions.md) · [zh-TW](../../zh-TW/language-basics/functions.md)
