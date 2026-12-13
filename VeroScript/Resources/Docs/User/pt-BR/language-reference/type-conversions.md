# Conversões de tipo

A conversão de tipo determina se uma expressão pode ser usada como um valor de outro tipo. A validade de uma conversão depende do tipo de origem, do tipo de destino e do contexto da expressão.

## Tipos numéricos

Tipos inteiros e de ponto flutuante compatíveis podem participar de atribuição, passagem de argumentos e operações de acordo com as regras de conversão numérica da linguagem. Inteiros de largura fixa são úteis em limites explícitos de largura de dados; ao converter para um tipo mais estreito ou sem sinal, verifique se o intervalo de valores não será truncado ou alterado inesperadamente.

```VeroScript
int count = 10;
double total = count;
int rounded = to_int(total);
```

Use uma construção explícita do tipo de destino ou uma forma de conversão quando a intenção for importante. Não use concatenação de strings nem conversão implícita como substituto para conversão numérica.

## Contextos de conversão

O VeroScript distingue conversões permitidas automaticamente de conversões que devem ser solicitadas explicitamente:

| Contexto | Finalidade | Regras importantes |
| --- | --- | --- |
| Atribuição, passagem de argumentos e valores de retorno | Conversão implícita | Conversões numéricas compatíveis e conversões compatíveis de base/interface são consideradas. Um construtor de valor único não `explicit` também pode participar. |
| `cast<T>(value)` | Conversão ou construção explícita | Suporta casos explícitos numéricos, de enum com escopo, referência, interface, construtor e operador de conversão definido pelo usuário. Um cast verificado de referência que falhar gera um erro em tempo de execução. |
| `try_cast<T>(value)` | Conversão falível | Retorna `optional<T>`. Uma conversão de referência em tempo de execução que falhar se torna um optional vazio. Não chama um construtor `explicit`. |
| `const_cast<T>(value)` | Remover capacidade de acesso `const` | A origem deve ser `const` e ter o mesmo tipo canônico que `T`. Esta não é uma conversão de valor e não realiza verificação de tipo em tempo de execução. |

O compilador não encadeia conversões definidas pelo usuário. Ele não converterá silenciosamente `A` para `B` e depois `B` para `C` apenas porque ambas as conversões individuais existem.

## Tipos de texto

`string` e `wstring` são tipos distintos e não podem ser misturados diretamente em atribuição, comparação ou concatenação. Use as funções explícitas de conversão da biblioteca padrão:

```VeroScript
string text = "hello";
wstring wide = to_wstring(text);
string restored = to_string(wide);
```

Use `to_string` ao converter valores numéricos ou booleanos para texto em vez de depender de concatenação implícita de tipos mistos.

## Construtores de conversão e operadores de conversão

Um construtor que aceita um parâmetro de valor pode ser usado como construtor de conversão quando não está marcado como `explicit`:

```VeroScript
struct Meter
{
	int value;

	Meter(int input)
	{
		value = input;
	}
};

Meter assigned = 7;
```

Marque o construtor como `explicit` quando ele dever ser chamável apenas por construção direta ou por um `cast<T>` explícito:

```VeroScript
struct UserId
{
	int value;

	explicit UserId(int input)
	{
		value = input;
	}
};

UserId direct(7);
UserId converted = cast<UserId>(8);
// UserId invalid = 9; // Erro de compilação.
```

Um operador de conversão definido pelo usuário, como `operator bool()`, também pode participar onde a linguagem permite uma conversão definida pelo usuário. Use esses operadores com moderação para que a conversão implícita permaneça previsível.

`cast<T>` pode solicitar explicitamente um operador de conversão definido pelo usuário correspondente. `try_cast<T>` restringe-se aos casos documentados de primitivos, enums com escopo e referências/interfaces; ele não invoca construtores nem operadores de conversão definidos pelo usuário.

## `cast<T>`

`cast<T>(value)` solicita uma conversão explícita. Ele suporta conversões numéricas compatíveis, conversões de e para inteiros subjacentes de enums com escopo, conversões verificadas de referências de classe e interface e construção explícita de uma struct ou classe de destino.

```VeroScript
double precise = cast<double>(7);
int narrowed = cast<int>(2.9);

enum class Mode
{
	Idle = 3
};

Mode mode = cast<Mode>(3);
int raw_mode = cast<int>(mode);
```

Para referências de classe e interface, `cast<T>` verifica o relacionamento em tempo de execução quando um downcast ou cross-cast é necessário. Um cast verificado de referência que falhar é um erro em tempo de execução. Uma conversão de struct para interface usa a representação de interface do valor struct; a conversão de classe para interface preserva a identidade compartilhada da classe. Um cast bem-sucedido para um valor struct segue semântica de valor.

`cast<T>` não remove a capacidade de acesso `const`. Se a origem for `const`, o resultado permanece acessível apenas como `const`. Use `const_cast<T>` apenas para o escape deliberado de `const` descrito abaixo.

## Sintaxe de cast entre parênteses

`(T)expression` é uma grafia alternativa de `cast<T>(expression)`. Ela usa as
mesmas regras de conversão explícita, incluindo casos numéricos, de enum com escopo,
referência/interface, construção explícita e operador de conversão definido pelo
usuário correspondente:

```VeroScript
double b = 3.75;
int a = (int)b;
int same = cast<int>(b);

int calls = 0;
int touch(double value)
{
	calls += 1;
	return (int)value;
}

int main()
{
	(void)touch(2.75);
	print("a={}, calls={}", a, calls);
	return 0;
}
```

O analisador reconhece essa forma na posição de expressão unária. Um nome de tipo
de usuário simples pode ser ambíguo com uma expressão de valor, portanto prefira
`cast<T>` quando o tipo de destino pretendido não for óbvio.

`(void)expression;` é um descarte explícito de resultado válido apenas como instrução.
Ele avalia a expressão exatamente uma vez, preserva seus efeitos colaterais e falhas
em tempo de execução e descarta seu resultado. O mesmo prefixo é aceito em um
inicializador de `for`. Ele não é uma expressão de valor: `(void)expr` não pode ser
usado como argumento, valor de atribuição, operando aritmético ou expressão aninhada.
Uma instrução comum `expression;` tem o mesmo comportamento em tempo de execução; o
prefixo `(void)` documenta a intenção de descartar o resultado.

## `try_cast<T>`

`try_cast<T>(value)` é o equivalente falível para conversões primitivas, de enum com escopo e de referência/interface. Seu resultado é `optional<T>`:

```VeroScript
class Base
{
};

class Derived : public Base
{
};

class Other
{
};

Base base = Derived();
optional<Derived> found = try_cast<Derived>(base);
optional<Other> missing = try_cast<Other>(base);

if (found.has_value())
{
	print("derived");
}

if (!missing.has_value())
{
	print("not compatible");
}
```

`try_cast` retorna um optional preenchido para uma conversão bem-sucedida. Uma conversão verificada de referência que falhar retorna um optional vazio. Uma conversão de referência nula ainda é uma conversão bem-sucedida para um destino anulável e, portanto, pode produzir um optional preenchido contendo `nullptr`. Conversões numéricas produzem o valor convertido; por exemplo, `try_cast<int>(2.9)` contém `2`.

`try_cast<T>` não seleciona um construtor `explicit`. Use `cast<T>` quando a construção explícita for a operação pretendida.

## `const_cast<T>`

`const_cast<T>(value)` é um escape de `const` de escopo restrito. A expressão de origem deve ser `const` e seu tipo canônico deve corresponder exatamente a `T` após a resolução de aliases:

```VeroScript
class Counter
{
public:
	int value = 41;
};

int main()
{
	Counter const fixedSlot = Counter();
	const_cast<Counter>(fixedSlot).value = 42;
	print(fixedSlot.value);
	return 0;
}
```

Este exemplo altera um campo do objeto de classe compartilhado. `const_cast<int>(view)` produz um valor escalar, não uma referência atribuível, portanto `const_cast<int>(view) = 42` é inválido. O cast não transforma uma cópia escalar em um alias de seu armazenamento original.

A operação remove apenas a capacidade de acesso `const` em tempo de compilação. Ela não converte o valor, não altera seu tipo em tempo de execução nem executa um cast verificado. Ela remove apenas o `const` do slot externo (nunca o `const` no nível do objeto em `const C`) e é apropriada apenas quando o handle ou valor subjacente é copiado intencionalmente para um slot mutável.

As formas a seguir são rejeitadas:

```VeroScript
const int number = 1;
// const_cast<double>(number); // O tipo de destino deve ser exatamente int.
// const_cast<int>(mutable_value); // A origem deve ser const.
```

## Structs, classes, interfaces e contêineres

Conversões de struct seguem semântica de valor e criam uma cópia do valor struct. Um campo de struct que seja ele próprio um handle compartilhado ainda mantém a semântica de handle desse campo. Conversões de classe preservam a identidade compartilhada do objeto:

```VeroScript
interface IReadable
{
	virtual int read() const = 0;
};

struct Point : IReadable
{
	int value;
	int read() const override
	{
		return value;
	}
};

Point point = Point();
IReadable readable = point;
```

Converter uma struct para uma interface cria a representação de valor exigida pela interface; converter uma classe para uma interface preserva a identidade compartilhada do objeto de classe. O tipo concreto deve implementar todos os métodos virtuais puros exigidos pela interface.

Tipos de elementos, chaves e valores de contêineres devem satisfazer as regras de suas declarações. Uma função ou tipo genérico só pode ser instanciado quando seus argumentos satisfazem as restrições declaradas; uma restrição `where` não relaxa as regras de conversão de outra forma.

## Conversões nas quais não se deve confiar

`nullptr` aplica-se apenas a tipos de handle anuláveis. Tipos de texto não podem ser trocados por atribuição comum, e um valor struct não pode ser trocado por um handle de classe apenas porque seus campos parecem semelhantes. Prefira tipos de destino explícitos em limites de vinculação de host e de interface.

## Limite de `const_cast<T>` na versão 0.5.1

Na versão 0.5.1, `readonly<T>` foi removido e `const_cast<T>` remove apenas o `const` do slot externo (nunca o `const` interno do objeto apontado em `const C`).

<!-- docs-navigation -->

---

[Documentação do usuário](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../../en-US/language-reference/type-conversions.md) · [de-DE](../../de-DE/language-reference/type-conversions.md) · [es-ES](../../es-ES/language-reference/type-conversions.md) · [fr-FR](../../fr-FR/language-reference/type-conversions.md) · [it-IT](../../it-IT/language-reference/type-conversions.md) · [ja-JP](../../ja-JP/language-reference/type-conversions.md) · [ko-KR](../../ko-KR/language-reference/type-conversions.md) · [pt-BR](type-conversions.md) · [ru-RU](../../ru-RU/language-reference/type-conversions.md) · [zh-CN](../../zh-CN/language-reference/type-conversions.md) · [zh-TW](../../zh-TW/language-reference/type-conversions.md)
