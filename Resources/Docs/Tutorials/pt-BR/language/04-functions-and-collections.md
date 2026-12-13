# 04: Funções e coleções

Quando `main` começa a crescer, extrair código com uma responsabilidade clara costuma ser mais útil do que adicionar mais comentários. Este tutorial escreve uma função de soma e armazena um número variável de valores em `array<int>`.

## Passo 1: escreva uma função de soma

```VeroScript
int sum(array<int> values)
{
	int result = 0;
	for (int value : values)
	{
		result = result + value;
	}
	return result;
}

int main()
{
	array<int> values = array<int>();
	values.push(10);
	values.push(20);
	values.push(30);

	print("sum={}", sum(values));
	return 0;
}
```

Uma declaração de função define o tipo de retorno, o nome e os parâmetros. `sum` recebe um `array<int>` e retorna um `int`.

## Passo 2: deixe a coleção crescer

`array<int>()` cria um array dinâmico vazio, e `push` adiciona um elemento ao final. Você também pode usar inicialização entre chaves:

```VeroScript
int main()
{
	array<int> values = array<int>{10, 20, 30};

	values.push(40);
	for (int& value : values)
	{
		value = value + 1;
	}

	print("size={}", len(values));
	print("first={}", values[0]);
	return 0;
}
```

O loop de intervalo comum `for (int value : values)` recebe uma cópia do elemento. Adicionar `&` cria um alias para o elemento, de modo que as alterações são gravadas de volta no contêiner.

## Passo 3: use um parâmetro padrão

```VeroScript
void print_values(array<int> values, string label = "values")
{
	print(label);
	for (int value : values)
	{
		print(value);
	}
}

int main()
{
	array<int> values = array<int>{1, 2, 3};
	print_values(values);
	print_values(values, "numbers");
	return 0;
}
```

Parâmetros padrão permitem que os chamadores omitam configurações comuns. O valor padrão deve ser compatível com o tipo do parâmetro.

## Escolhendo um contêiner

Comece com `array<T>` para dados ordenados e redimensionáveis. Considere `map<K, V>` para busca por chave e `set<T>` para unicidade. Não adicione um contêiner mais complexo antes que o padrão de acesso exija.

## Exercícios

1. Escreva uma função `average` que retorna `0.0` para um array vazio.
2. Escreva uma função que altera todo valor negativo para `0` usando um loop de intervalo por alias.
3. Armazene pontuações em `map<string, int>` e imprima a pontuação de um nome.

Consulte [`examples/dynamic_array.vs`](../../../../../VeroScript/Resources/Scripts/examples/dynamic_array.vs) e [`examples/ref_foreach.vs`](../../../../../VeroScript/Resources/Scripts/examples/ref_foreach.vs). A página [Tipos de dados](../../../../../VeroScript/Resources/Docs/User/pt-BR/language-basics/data-types.md) resume os contêineres disponíveis.

Próximo: [Structs, classes e interfaces](05-structs-classes-and-interfaces.md).

<!-- docs-navigation -->

---

[Tutoriais](../index.md)

Idioma: [en-US](../../en-US/language/04-functions-and-collections.md) · [de-DE](../../de-DE/language/04-functions-and-collections.md) · [es-ES](../../es-ES/language/04-functions-and-collections.md) · [fr-FR](../../fr-FR/language/04-functions-and-collections.md) · [it-IT](../../it-IT/language/04-functions-and-collections.md) · [ja-JP](../../ja-JP/language/04-functions-and-collections.md) · [ko-KR](../../ko-KR/language/04-functions-and-collections.md) · [pt-BR](04-functions-and-collections.md) · [ru-RU](../../ru-RU/language/04-functions-and-collections.md) · [zh-CN](../../zh-CN/language/04-functions-and-collections.md) · [zh-TW](../../zh-TW/language/04-functions-and-collections.md)
