# Aliases de tipo e declarações especiais

O VeroScript oferece suporte a aliases de tipo e usa `= default` ou `= delete` para tornar explícito o estado de construtores, destrutores, métodos, operadores e funções livres.

## Aliases de tipo

Use `using` para dar outro nome a um tipo existente:

```VeroScript
using Ints = array<int>;
using Scores = map<string, int>;

Ints values = Ints{1, 2, 3};
Scores scores = Scores();
```

`typedef` também é suportado para aliases de tipo:

```VeroScript
typedef array<string> Names;
Names names = Names();
```

Um alias de tipo não cria um novo tipo em tempo de execução. Um alias pode ser declarado no escopo de módulo ou em um bloco local; um alias local é visível apenas em seu escopo.

## Exportando aliases

Use `export using` ou `export typedef` no escopo de módulo, inclusive dentro de um namespace. `export using` usa a grafia `Alias = Type`, enquanto `export typedef` usa a grafia `Type Alias`. Um alias comum permanece privado ao seu módulo; um alias local permanece local. Quem importa pode usar um alias exportado com sua qualificação de namespace. `export import` encaminha aliases exportados sem expor aliases privados. `using namespace` afeta a busca apenas em seu módulo/escopo contêiner; `export using namespace` é rejeitado.

Salve isto como `aliases.vs`:

```VeroScript
namespace Measures
{
	export using Count = int;
	export typedef string Label;
	using InternalCount = int;
}
```

```VeroScript
import "aliases.vs";

int main()
{
	Measures::Count count = 42;
	Measures::Label label = "total";
	print(count);
	return 0;
}
```

Salve o consumidor como `main.vs` e execute `veroscript main.vs`; ele imprime `42`. Uma fachada contendo `export import "aliases.vs";` pode ser importada em seu lugar. Para distribuir uma biblioteca binária, execute `veroscript --emit-package aliases.vslib aliases.vs` e, em seguida, altere a importação do consumidor para `"aliases.vslib"`.

## Declarações padrão (`= default`)

Um construtor ou destrutor pode usar `= default` para solicitar uma implementação gerada pelo compilador:

```VeroScript
struct Token
{
	int value = 7;

	Token() = default;
	~Token() = default;
};
```

A construção padrão combina os valores padrão dos campos com as regras padrão normais do tipo. Escrever `= default` torna explícita a intenção de usar a implementação gerada e mantém a declaração visível na interface do tipo.

## Declarações excluídas (`= delete`)

Use `= delete` para manter uma assinatura enquanto proíbe explicitamente essa forma de chamada:

```VeroScript
struct Token
{
	Token() = default;
	Token(string text) = delete;

	int read() const
	{
		return 7;
	}
	int read(string mode) const = delete;
};
```

Chamar um construtor, método, operador ou função excluídos gera um diagnóstico de compilação. Declarações excluídas são úteis para rejeitar chamadas implícitas indesejadas ou sobrecargas incorretas; elas não criam uma função vazia em tempo de execução.

`= default` e `= delete` fazem parte da declaração e não podem ser combinados com um corpo de função. Funções virtuais e slots de interface ainda devem satisfazer as regras de herança e implementação.

## Aliases de tipo genéricos (0.5.1)

A partir da versão 0.5.1, `typedef` usa a grafia no estilo C `typedef Type Alias;` (o legado `typedef Alias = Type;` reporta um diagnóstico de migração). Tanto `using` quanto `typedef` oferecem suporte a aliases de tipo genéricos em nível de módulo e de namespace (`template<typename T> using Boxed = shared<T>;` ou `template<typename T> typedef array<T> List;`), incluindo argumentos de tipo padrão, dedução de argumentos, verificação de recursão e exportação em `.vslib`.

## Especificadores de tipo de expressão (`decltype`)

`decltype(expr)` pode ser usado em qualquer lugar onde um nome de tipo seja esperado, incluindo declarações de variáveis, tipos de retorno finais e aliases de tipo não referência. Seu operando não é avaliado (nenhum efeito colateral é executado), e colocar uma expressão lvalue entre parênteses (`decltype((x))`) produz um tipo de referência (`T&` ou `const T&`). Aliases de tipo comuns continuam proibindo tipos de referência brutos; use `std::traits::remove_reference_t<decltype((x))>` quando for necessário remover uma referência.

<!-- docs-navigation -->

---

[Documentação do usuário](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../../en-US/language-basics/declarations.md) · [de-DE](../../de-DE/language-basics/declarations.md) · [es-ES](../../es-ES/language-basics/declarations.md) · [fr-FR](../../fr-FR/language-basics/declarations.md) · [it-IT](../../it-IT/language-basics/declarations.md) · [ja-JP](../../ja-JP/language-basics/declarations.md) · [ko-KR](../../ko-KR/language-basics/declarations.md) · [pt-BR](declarations.md) · [ru-RU](../../ru-RU/language-basics/declarations.md) · [zh-CN](../../zh-CN/language-basics/declarations.md) · [zh-TW](../../zh-TW/language-basics/declarations.md)
