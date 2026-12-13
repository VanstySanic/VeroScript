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

## Parâmetros variádicos

Uma função pode usar `T... name` para declarar uma sequência de argumentos variádicos com um único tipo de elemento:

```VeroScript
void print_all(string... values)
{
	for (string value : values)
	{
		print(value);
	}
}
```

Dentro da função, o parâmetro variádico comporta-se como um array de seu tipo de elemento. Um parâmetro variádico deve ser o último.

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
