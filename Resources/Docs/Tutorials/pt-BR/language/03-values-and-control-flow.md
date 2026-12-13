# 03: Valores, condições e loops

Este tutorial combina variáveis, tipos estáticos, ramificação e repetição em uma pequena calculadora de pontuações. O objetivo é aprender a dividir um problema em estado, decisões e ações repetidas.

## Passo 1: prepare o estado

```VeroScript
int main()
{
	int total = 0;
	int count = 5;

	for (int i = 1; i <= count; i = i + 1)
	{
		total = total + i;
	}

	print("total={}", total);
	return 0;
}
```

`total` e `count` são ambos `int`. `i` existe apenas dentro do loop `for`; um escopo local evita que estado temporário vaze para código não relacionado.

## Passo 2: adicione uma decisão

```VeroScript
int main()
{
	int total = 0;
	int count = 5;

	for (int i = 1; i <= count; i = i + 1)
	{
		total = total + i;
	}

	if (total >= 15)
	{
		print("pass: {}", total);
	}
	else
	{
		print("retry: {}", total);
	}
	return 0;
}
```

A condição de `if` deve produzir um resultado booleano. Comparações produzem `bool`; use comparações explícitas em vez de depender de um inteiro tratado como condição.

## Passo 3: mova os dados para um array

```VeroScript
int main()
{
	int scores[4] = {72, 88, 91, 65};
	int total = 0;

	for (int i = 0; i < len(scores); i = i + 1)
	{
		total = total + scores[i];
	}

	double average = to_double(total) / len(scores);
	print("average={}", average);
	return 0;
}
```

`scores` é um array nativo de tamanho fixo. Seus índices começam em `0`, e `len(scores)` retorna seu comprimento. Use `array<int>` quando o número de elementos precisar mudar em tempo de execução.

## Passo 4: use literais fracionários

A parte inteira pode ser omitida de um literal de ponto flutuante quando `.` é seguido imediatamente por um dígito decimal. O sufixo continua determinando o tipo de armazenamento: `.5f` é um `float`, enquanto `.5` e `.5e2` são valores `double`.

```VeroScript
int main()
{
	float ratio = .5f;
	double half = .5;
	double fifty = .5e2;

	print("ratio={}, half={}, fifty={}", ratio, half, fifty);
	return 0;
}
```

`0.5f` e `.5f` têm o mesmo valor e tipo. Mantenha o dígito decimal após o ponto; um `.` isolado continua sendo usado para acesso a membros.

## Passo 5: trate uma exceção de script

Use `throw` para uma falha que o script consegue descrever e da qual pode se recuperar. O valor da exceção pode atravessar uma chamada de função e ser tratado por um `catch` correspondente. `finally` serve para limpeza que precisa executar independentemente de a operação ter êxito ou sair por meio de uma exceção:

```VeroScript
void validate_score(int score)
{
	if (score < 0)
	{
		throw "score must not be negative";
	}
}

int main()
{
	try
	{
		validate_score(-1);
	}
	catch (const string& message)
	{
		print("handled: {}", message);
	}
	finally
	{
		print("cleanup");
	}
	return 0;
}
```

Isso imprime a mensagem tratada e em seguida `cleanup`. Use um manipulador tipado quando o tipo da exceção importar; use `catch (...)` apenas como fallback final. Um `throw;` sem argumento dentro de um manipulador relança o valor original.

Para um exemplo completo de exceções, consulte [`examples/exceptions.vs`](../../../../../VeroScript/Resources/Scripts/examples/exceptions.vs).

## Passo 6: verifique um invariante com `assert`

`assert(condition[, message])` é uma verificação em tempo de execução. A condição deve ser `bool` e a mensagem opcional deve ser `string`:

```VeroScript
int main()
{
	int total = 15;
	assert(total >= 0, "total must be non-negative");
	print("ready");
	return 0;
}
```

Uma condição verdadeira continua sem saída. Uma condição falsa relata um erro em tempo de execução e interrompe a execução atual; não é uma exceção de script, portanto `catch (...)` não pode capturá-la.

## Passo 7: declare antes de atribuir (atribuição definida)

Uma variável local mutável explicitamente tipada pode ser declarada sem inicializador quando todos os caminhos de fluxo de controle atribuem um valor antes da primeira leitura:

```VeroScript
int select_grade(int total)
{
	int tier;
	if (total >= 15)
	{
		tier = 1;
	}
	else
	{
		tier = 2;
	}
	return tier; // valid: both branches assign tier
}
```

Se algum ramo deixar `tier` sem atribuição (por exemplo, omitindo o ramo `else` e lendo `tier`), a compilação falha com um erro de atribuição definida. Locais `const`, `auto` e referências continuam exigindo um inicializador na declaração. Consulte [`examples/definite_assignment.vs`](../../../../../VeroScript/Resources/Scripts/examples/definite_assignment.vs) para exemplos de ramos constantes e construção de struct na primeira atribuição.

## As ideias de fluxo de controle que você usou

- `if` escolhe um caminho com base em uma condição.
- `for` repete trabalho com inicialização, condição e incremento explícitos.
- `try`/`catch` trata valores de script lançados por `throw`, e `finally` realiza limpeza.
- `assert` verifica um invariante booleano e relata um erro de runtime quando falha.
- `return` sai de uma função com um resultado; o próximo tutorial usa isso intensamente.

## Exercícios

1. Calcule a maior e a menor pontuação.
2. Conte apenas pontuações maiores ou iguais a `60`.
3. Substitua o array fixo por `array<int>` e use iteração baseada em intervalo.
4. Substitua um literal decimal como `0.5` por `.5` e use `.5f` onde um valor `float` for exigido.
5. Adicione um `catch` tipado e um bloco `finally` a uma função que rejeita uma pontuação negativa.
6. Adicione um `assert` com mensagem para um invariante no seu cálculo de pontuação.

Para um exemplo completo de arrays, consulte [`examples/arrays.vs`](../../../../../VeroScript/Resources/Scripts/examples/arrays.vs). As páginas de referência são [Variáveis](../../../../../VeroScript/Resources/Docs/User/pt-BR/language-basics/variables.md), [Fluxo de controle](../../../../../VeroScript/Resources/Docs/User/pt-BR/language-basics/control-flow.md) e [Arrays](../../../../../VeroScript/Resources/Docs/User/pt-BR/language-basics/arrays.md).

Próximo: [Funções e coleções](04-functions-and-collections.md).

<!-- docs-navigation -->

---

[Tutoriais](../index.md)

Idioma: [en-US](../../en-US/language/03-values-and-control-flow.md) · [de-DE](../../de-DE/language/03-values-and-control-flow.md) · [es-ES](../../es-ES/language/03-values-and-control-flow.md) · [fr-FR](../../fr-FR/language/03-values-and-control-flow.md) · [it-IT](../../it-IT/language/03-values-and-control-flow.md) · [ja-JP](../../ja-JP/language/03-values-and-control-flow.md) · [ko-KR](../../ko-KR/language/03-values-and-control-flow.md) · [pt-BR](03-values-and-control-flow.md) · [ru-RU](../../ru-RU/language/03-values-and-control-flow.md) · [zh-CN](../../zh-CN/language/03-values-and-control-flow.md) · [zh-TW](../../zh-TW/language/03-values-and-control-flow.md)
