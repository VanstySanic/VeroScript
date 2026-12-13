# 06: Referências, retornos por referência e capturas de lambda

Este tutorial usa vários programas pequenos e executáveis para explicar a diferença entre um alias para um valor existente e uma closure que compartilha estado externo. Referências são úteis para modificar um objeto ou elemento existente no local; capturas de lambda determinam como uma closure armazena uma vinculação envolvente.

## Passo 1: crie um alias de referência local

```VeroScript
int main()
{
	int score = 40;
	int& alias = score;
	alias += 2;

	print("score={}, alias={}", score, alias);
	return 0;
}
```

`alias` não é um segundo inteiro. Ele é um alias de referência para `score`, portanto gravar através de `alias` altera `score`. Uma referência não pode ser revinculada a outro inteiro após a inicialização; use uma variável comum quando precisar de um valor independente.

## Passo 2: passe uma referência para uma função

```VeroScript
void add_one(int& value)
{
	value += 1;
}

int main()
{
	int value = 40;
	add_one(&value);
	print(value);
	return 0;
}
```

`int&` declara um parâmetro de referência gravável. A chamada usa `&value` para tornar explícita a operação de alias. Para acesso somente leitura, use `const int&`; isso evita cópia enquanto impede que a função modifique o objeto por meio dessa referência.

## Passo 3: retorne uma referência gravável

Uma referência também pode ser o valor de retorno de uma função, mas o objeto retornado precisa continuar existindo após o término da chamada:

```VeroScript
int counter = 1;

int& counter_ref()
{
	return counter;
}

int main()
{
	counter_ref() += 4;
	int& alias = counter_ref();
	alias += 1;
	print(counter);
	return 0;
}
```

Isso retorna a variável global `counter`, permitindo que o chamador continue modificando-a por meio do resultado. Não retorne uma referência para uma variável local comum: essa variável deixou seu escopo quando a função retornou. Elementos de contêiner e membros de objeto também podem ser retornados por referência enquanto seu proprietário permanecer válido.

## Passo 4: modifique um contêiner por iteração com referência

```VeroScript
int main()
{
	array<int> values = array<int>();
	values.push(1);
	values.push(2);

	for (int& value : values)
	{
		value += 10;
	}

	print(values[0]);
	print(values[1]);
	return 0;
}
```

`for (int& value : values)` torna `value` um alias para cada elemento do array, de modo que atribuições no loop gravam de volta no array. Sem `&`, a variável do loop recebe um valor e suas alterações não são gravadas de volta. Passar um elemento por índice usa a mesma forma explícita, por exemplo `add_one(&values[0])`.

## Passo 5: deixe uma lambda capturar estado externo

```VeroScript
function() -> int make_counter()
{
	int running = 40;
	return [&]() -> int
	{
		running++;
		return running;
	};
}

int main()
{
	function() -> int next = make_counter();
	print(next());
	print(next());
	return 0;
}
```

`[&]` captura variáveis locais envolventes usadas por referência. O VeroScript promove uma vinculação local capturada para armazenamento compartilhado seguro, de modo que após `make_counter` retornar, `next` ainda pode acessar e modificar `running` com segurança.

Se apenas uma variável precisar de mutação compartilhada, escreva `[&running]`. Para uma política mista, use `[=, &running]` para que outras variáveis sejam capturadas por valor enquanto apenas `running` é capturada por referência.

## Passo 6: capture o receptor de uma função membro

A captura do receptor segue a semântica própria do tipo:

```VeroScript
class Counter
{
public:
	int value;

	function() -> int getter()
	{
		return function() -> int => value;
	}
};

struct Snapshot
{
	int value;

	function() -> int getter()
	{
		return function() -> int => value;
	}
};

int main()
{
	Counter counter = Counter();
	counter.value = 1;
	function() -> int live = counter.getter();
	counter.value = 2;

	Snapshot snapshot = Snapshot();
	snapshot.value = 3;
	function() -> int copied = snapshot.getter();
	snapshot.value = 4;

	print(live());
	print(copied());
	return 0;
}
```

A closure de classe retém o objeto e imprime `2`; a closure de struct mantém um snapshot de valor e imprime `3`. Uma lambda sem captura `[]` não pode acessar `this`.

## Escolhendo entre eles

- Use um valor comum ou captura por valor quando precisar de uma cópia independente.
- Use um parâmetro de referência gravável quando uma função precisar modificar um valor pertencente ao chamador.
- Use uma variável de referência no loop de intervalo quando o loop precisar atualizar elementos de contêiner no local.
- Use captura por referência quando uma closure retornada precisar continuar compartilhando estado externo mutável.
- Considere `const T&` para acesso somente leitura sem copiar um objeto grande, garantindo que o objeto referenciado permaneça vivo por tempo suficiente.

## Exercícios

1. Escreva `swap_values(int& left, int& right)` e chame-a com `swap_values(&a, &b)`.
2. Use um loop de intervalo por referência em `array<int>` para multiplicar cada elemento por `2`.
3. Adicione um `step` capturado por valor a `make_counter` e implemente a política `[=, &running]`.
4. Tente retornar uma referência a uma variável local comum, leia o diagnóstico do `--check` e altere-a para retornar uma global ou um membro ainda válido.
5. Altere `Counter` para modificar seu campo após criar a closure e compare com o resultado da struct.

Consulte [Referências e semântica de referência](../../../../../VeroScript/Resources/Docs/User/pt-BR/language-basics/references.md) e [Lambdas e valores de função](../../../../../VeroScript/Resources/Docs/User/pt-BR/language-basics/lambdas.md) para regras completas. Exemplos executáveis são [`examples/ref_foreach.vs`](../../../../../VeroScript/Resources/Scripts/examples/ref_foreach.vs), [`examples/reference_returns.vs`](../../../../../VeroScript/Resources/Scripts/examples/reference_returns.vs) e [`examples/lambda.vs`](../../../../../VeroScript/Resources/Scripts/examples/lambda.vs).

Próximo: [Módulos, importações e o pré-processador](07-modules-and-preprocessor.md).

<!-- docs-navigation -->

---

[Tutoriais](../index.md)

Idioma: [en-US](../../en-US/language/06-references-and-captures.md) · [de-DE](../../de-DE/language/06-references-and-captures.md) · [es-ES](../../es-ES/language/06-references-and-captures.md) · [fr-FR](../../fr-FR/language/06-references-and-captures.md) · [it-IT](../../it-IT/language/06-references-and-captures.md) · [ja-JP](../../ja-JP/language/06-references-and-captures.md) · [ko-KR](../../ko-KR/language/06-references-and-captures.md) · [pt-BR](06-references-and-captures.md) · [ru-RU](../../ru-RU/language/06-references-and-captures.md) · [zh-CN](../../zh-CN/language/06-references-and-captures.md) · [zh-TW](../../zh-TW/language/06-references-and-captures.md)
