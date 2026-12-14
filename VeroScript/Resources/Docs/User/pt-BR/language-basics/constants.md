# Constantes

Uma constante é uma variável ou membro que não pode ser modificado por meio de seu nome declarado. O VeroScript usa `const` para constantes.

`const` fornece acesso somente leitura; não exige inicialização em tempo de compilação. Use [constexpr](../language-reference/constexpr.md) quando um valor escalar suportado precisar ser conhecido durante a compilação.

## Variáveis constantes

`const` pode ser usado em variáveis locais e de nível de módulo. Uma constante deve ser inicializada em sua declaração:

```VeroScript
const int max_count = 100;

int main()
{
	const string product_name = "VeroScript";
	print(product_name);
}
```

Após a inicialização, uma constante não pode receber atribuição por meio desse nome:

```VeroScript
const int limit = 10;
// limit = 20; // Compile error.
```

A constante ainda possui o tipo escrito em sua declaração. `const` não converte o valor nem altera seu escopo.

## Membros constantes

Uma struct ou classe pode declarar um campo constante:

```VeroScript
class Settings
{
public:
	const int version = 1;
};
```

Um campo não estático (com ou sem inicializador padrão na declaração) pode ser inicializado ou sobrescrito na lista de inicializadores do construtor:

```VeroScript
struct Settings
{
	const int version = 1;

	Settings()
	{
	}

	Settings(int initial_version)
		: version(initial_version)
	{
	}
};

int main()
{
	Settings a = Settings();
	Settings b = Settings(7);
	assert(a.version == 1 && b.version == 7);
	return 0;
}
```

A lista pode nomear apenas campos de instância diretos. As entradas de base direta na lista de inicializadores do construtor são executadas primeiro; as entradas de campo nessa lista são executadas em seguida na ordem de declaração dos campos, antes do corpo do construtor. Quando uma lista de inicializadores de construtor inicializa explicitamente um campo que também possui um padrão na declaração (usando `x(expr)`, `x{expr}`, `x()` ou `x{}`), o padrão na declaração é ignorado (avaliado 0 vezes); campos omitidos continuam usando seus padrões na declaração. Um campo não pode aparecer duas vezes na mesma lista de inicializadores. A atribuição no corpo do construtor continua sendo uma atribuição comum e, portanto, não pode modificar um campo `const`.

## `const` em dois níveis e permissões de wrappers

Para tipos de valor (escalares e structs), o prefixo `const T` e o sufixo `T const` são equivalentes. Para handles de classe (`class C`) e wrappers compartilhados (`shared<T>` / `handle<T>`), o `const` externo e o `const` interno controlam permissões distintas:

| Declaração | Pode revincular o slot/wrapper? | Pode mutar o objeto/payload de destino? | Observações |
| --- | --- | --- | --- |
| `C` | Sim | Sim | Slot de handle mutável e objeto mutável. |
| `const C` | Sim | Não | O slot de handle pode ser revinculado; o objeto de destino é somente leitura. |
| `C const` | Não | Sim | O slot de handle é fixo; o objeto de destino permanece mutável. |
| `const C const` | Não | Não | Tanto o slot de handle quanto o objeto de destino são somente leitura. |
| `const shared<int>` | Não | Não | O slot do wrapper é somente leitura; o payload inteiro não pode ser mutado por esse caminho. |
| `const shared<C>` (ou `const handle<C>`) | Não | Sim | O slot do wrapper não pode ser revinculado a outro payload, enquanto o objeto `C` mutável interno permanece gravável. |
| `shared<const C>` (ou `handle<const C>`) | Sim | Não | O slot do wrapper pode ser revinculado, enquanto o objeto `C` referenciado é somente leitura. |
| `const shared<const C>` | Não | Não | Tanto o slot do wrapper quanto o objeto `C` referenciado são somente leitura. |

Tipos wrapper não encaminham implicitamente o acesso a campos; acesse campos via `.value.field` ou `.get().field` (métodos encaminham conforme documentado).

## Funções-membro `const`

Uma função-membro pode usar `const` após sua lista de parâmetros para indicar que ela não pode modificar o estado mutável do objeto atual:

```VeroScript
class Counter
{
public:
	int value = 0;

	int get() const
	{
		return value;
	}
};
```

Funções-membro `const` são apropriadas para consultas. A possibilidade de chamar uma função-membro depende de o objeto ser `const` e do qualificador `const` da função.

### A exceção `mutable`

Um campo de instância não estático pode ser marcado como `mutable` quando representa um estado de implementação que uma consulta `const` tem permissão para atualizar, mais comumente um cache:

```VeroScript
struct Label
{
	string source;
	mutable string cached;

	string text() const
	{
		if (cached == "")
		{
			cached = source;
		}
		return cached;
	}
};
```

Essa exceção aplica-se apenas ao campo marcado. Ela não torna um objeto `const` gravável de forma geral nem torna seguro o acesso concorrente. Um campo `mutable` não pode ser simultaneamente `const`, `static` ou um campo de referência.

<!-- docs-navigation -->

---

[Documentação do usuário](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../../en-US/language-basics/constants.md) · [de-DE](../../de-DE/language-basics/constants.md) · [es-ES](../../es-ES/language-basics/constants.md) · [fr-FR](../../fr-FR/language-basics/constants.md) · [it-IT](../../it-IT/language-basics/constants.md) · [ja-JP](../../ja-JP/language-basics/constants.md) · [ko-KR](../../ko-KR/language-basics/constants.md) · [pt-BR](constants.md) · [ru-RU](../../ru-RU/language-basics/constants.md) · [zh-CN](../../zh-CN/language-basics/constants.md) · [zh-TW](../../zh-TW/language-basics/constants.md)
