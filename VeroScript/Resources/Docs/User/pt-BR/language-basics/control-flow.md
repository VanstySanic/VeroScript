# Fluxo de controle

As instruções de fluxo de controle determinam a ordem em que as instruções são executadas. O VeroScript oferece suporte a condições, laços, `switch`, desvios e retornos de função.

## `if`

`if` seleciona um bloco com base em uma condição. `else if` e `else` são opcionais:

```VeroScript
if (score >= 60)
{
	print("pass");
}
else if (score >= 0)
{
	print("fail");
}
else
{
	print("invalid score");
}
```

A condição deve ser uma expressão que possa ser avaliada pelas regras booleanas da linguagem. Recomenda-se usar chaves mesmo para uma única instrução, pois elas tornam explícito o limite do ramo.

### Inicialização na condição (`if` / `switch` / `if constexpr`)

`if`, `switch` e `if constexpr` oferecem suporte a uma instrução inicializadora opcional antes da condição, separada por `;`:

```VeroScript
int compute(int x)
{
	if (int doubled = x * 2; doubled > 5)
	{
		return doubled;
	}
	else
	{
		return doubled + 1;
	}
}

int main()
{
	assert(compute(3) == 6);
	switch (int code = 2; code)
	{
	case 2:
		{
			assert(code == 2);
			break;
		}
	default:
		{
			assert(false);
			break;
		}
	}
	if constexpr (constexpr int n = 3; n > 0)
	{
		assert(n == 3);
	}
	return 0;
}
```

O escopo do inicializador abrange a condição e todos os ramos (`else if`/`else` ou o corpo do `switch`) e termina imediatamente após a instrução. Declarações (incluindo `auto`, referências, grupos do mesmo tipo e structured bindings) e atribuições são permitidas; `if constexpr (init; cond)` exige um inicializador `constexpr` em tempo de compilação e uma condição constante. Inicializadores vazios, condições vazias e pontos e vírgulas extras são rejeitados.

## `while`

`while` verifica sua condição antes de cada iteração:

```VeroScript
int count = 3;
while (count > 0)
{
	print(count);
	count -= 1;
}
```

Se a condição for falsa inicialmente, o corpo do laço não é executado.

## `do ... while`

`do` executa seu corpo uma vez antes de verificar a condição. O ponto e vírgula ao final é obrigatório:

```VeroScript
int count = 0;
do
{
	count += 1;
}
while (count < 3);
```

A condição deve ser `bool`. Um `continue` no corpo prossegue para a verificação da condição, enquanto um `break` sai do laço.

## `for`

Uma instrução `for` tradicional contém um inicializador, uma condição e uma expressão de iteração:

```VeroScript
for (int i = 0; i < 10; ++i)
{
	print(i);
}
```

Uma variável declarada no inicializador tem escopo restrito à instrução `for`. A condição e a expressão de iteração podem ser omitidas, mas o laço ainda deve ter uma condição clara de término.

As cláusulas de inicialização e iteração podem conter, cada uma, uma lista de expressões separadas por vírgula, avaliadas da esquerda para a direita. Esse é um recurso das cláusulas do `for`; o VeroScript não fornece um operador vírgula genérico. O inicializador também pode usar um grupo de declaração do mesmo tipo, como `int index = 0, end = 3`; seus nomes se tornam visíveis da esquerda para a direita e têm escopo restrito à instrução `for`.

## Laços baseados em intervalo

Laços baseados em intervalo usam `:` para iterar sobre um array ou contêiner:

```VeroScript
array<int> values = array<int>{1, 2, 3};
for (int value : values)
{
	print(value);
}
```

Use uma variável de laço por referência para modificar os elementos no local:

```VeroScript
for (int& value : values)
{
	value += 1;
}
```

Contêineres de mapa também oferecem suporte a formas de laço chave/valor; consulte a referência de contêineres para as formas exatas.

## `break` e `continue`

`break` sai do laço ou `switch` envolvente mais próximo. `continue` pula o restante da iteração atual e direciona-se ao laço envolvente mais próximo; um `switch` não é alvo de `continue`:

```VeroScript
for (int value : values)
{
	if (value < 0)
	{
		continue;
	}
	if (value == 100)
	{
		break;
	}
	print(value);
}
```

## `switch`

`switch` seleciona um `case` com base em uma expressão. A implementação atual aceita inteiros, enums, strings e wide strings como valores de switch:

```VeroScript
switch (state)
{
case 0:
	{
		print("off");
		break;
	}
case 1:
	{
		print("on");
		break;
	}
default:
	{
		print("unknown");
		break;
	}
}
```

O VeroScript não permite fallthrough sem marcação. Use `fallthrough` explicitamente quando a execução deve continuar para o próximo `case`:

```VeroScript
switch (value)
{
case 1:
	{
		print("one");
	}
	fallthrough;
case 2:
	{
		print("one or two");
		break;
	}
default:
	{
		break;
	}
}
```

`fallthrough;` deve ser a última instrução direta de seu `case`. Ao agrupar o conteúdo do ramo com chaves, coloque-o após esse bloco, fora de blocos aninhados, condições ou laços.

<a id="exceptions"></a>

## Exceções

O VeroScript separa exceções de script de falhas do motor e do runtime. `throw expression;` lança qualquer valor de script diferente de `void`. Uma instrução `try` deve estar dentro de uma função e deve conter pelo menos uma cláusula `catch` ou `finally`:

```VeroScript
int main()
{
	try
	{
		throw "failed";
	}
	catch (const string& message)
	{
		print(message);
	}
	finally
	{
		print("cleanup");
	}
	return 0;
}
```

As cláusulas `catch` são verificadas na ordem do código-fonte. Um manipulador tipado pode ser escrito como `catch (Type name)`, `catch (const Type& name)` ou `catch (Type& name)`. O nome da vinculação pode ser omitido, como em `catch (Type)`. `catch (...)` aceita qualquer exceção de script, não possui vinculação e deve ser a última cláusula `catch`. Um manipulador tipado corresponde ao tipo do valor lançado; manipuladores de classe e interface também aceitam um objeto derivado ou implementador atribuível. Conversões numéricas não são realizadas para fazer um `catch` corresponder.

Uma vinculação por valor é uma cópia. Uma vinculação por referência observa o valor original, portanto modificar uma referência gravável afeta o valor que pode ser propagado. Um `throw;` sem expressão só é válido dentro de um manipulador `catch` e relança o objeto de exceção original, e não uma cópia modificada por valor. Um valor lançado propaga-se através das chamadas até que um manipulador correspondente seja encontrado.

`finally` pode seguir os manipuladores ou aparecer sem um `catch`. Ele é executado quando o controle deixa o `try` ou `catch` protegido, incluindo conclusão normal, `return`, transferências de laço, propagação de exceção de script e propagação de falha de runtime. Transferências não locais para fora de `finally`, como `return`, `goto` ou um `break`/`continue` direcionado a um laço externo, são rejeitadas pelo compilador.

Laços e blocos `try`/`catch` aninhados dentro de `finally` são permitidos. Uma exceção capturada ali mantém intactos o retorno ou a exceção externa pendente. Uma exceção de script não capturada que sai de `finally` substitui essa transferência pendente e propaga-se para um manipulador envolvente. Essas regras também valem quando a limpeza invoca um destrutor que chama código de script novamente.

Falhas do motor/runtime não são valores de script e não podem ser absorvidas por `catch (...)`. Um `assert` que falha é um desses erros de runtime; `finally` ainda é executado enquanto a falha se propaga.

## `goto` e rótulos

Um rótulo consiste em um nome seguido de dois-pontos. `goto` salta para esse rótulo:

```VeroScript
int main()
{
	goto done;

	print("not reached");

	done:
	print("done");
}
```

Reserve `goto` para fluxo de controle local que realmente se beneficie dele; saltos excessivos tornam uma função mais difícil de analisar.

## `return`

`return` encerra a função atual. Uma função não `void` deve retornar um valor compatível com seu tipo declarado em todos os caminhos de saída normal alcançáveis; o compilador analisa ramos, laços, `switch` (`break` e `fallthrough;` explícito), rótulos `goto` e `try`/`catch`/`finally` de forma uniforme em tempo de compilação. `int main()` retorna `0` implicitamente se sua saída normal for alcançável sem um `return` explícito. Uma função `void` pode retornar sem expressão:

```VeroScript
int square(int value)
{
	return value * value;
}

void log_done()
{
	print("done");
	return;
}
```

<!-- docs-navigation -->

---

[Documentação do usuário](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../../en-US/language-basics/control-flow.md) · [de-DE](../../de-DE/language-basics/control-flow.md) · [es-ES](../../es-ES/language-basics/control-flow.md) · [fr-FR](../../fr-FR/language-basics/control-flow.md) · [it-IT](../../it-IT/language-basics/control-flow.md) · [ja-JP](../../ja-JP/language-basics/control-flow.md) · [ko-KR](../../ko-KR/language-basics/control-flow.md) · [pt-BR](control-flow.md) · [ru-RU](../../ru-RU/language-basics/control-flow.md) · [zh-CN](../../zh-CN/language-basics/control-flow.md) · [zh-TW](../../zh-TW/language-basics/control-flow.md)
