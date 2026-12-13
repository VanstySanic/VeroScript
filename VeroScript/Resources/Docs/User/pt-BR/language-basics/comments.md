# Comentários

Comentários adicionam notas a um arquivo-fonte. O VeroScript oferece suporte a comentários de linha única e comentários em bloco.

## Comentários de linha única

Um comentário de linha única começa com `//` e termina no final da linha atual:

```VeroScript
// Explain the purpose of the variable below.
int retry_count = 3;

int value = 1; // A comment may follow a statement.
```

## Comentários em bloco

Um comentário em bloco começa com `/*` e termina com `*/`. Ele pode abranger várias linhas:

```VeroScript
/*
	This note applies to the following code block.
*/
int result = 0;
```

Comentários não são instruções executáveis. Um comentário em bloco não terminado é um erro léxico. O host pode reter todos os comentários, apenas comentários de documentação ou nenhum comentário; os metadados de código-fonte podem, portanto, expor comentários e documentação. Extensões de compilação ativadas podem usar metadados retidos ao gerar código. Os metadados de anotação são independentes da retenção de comentários.

## Documentação de código-fonte para ferramentas de edição

O hover das ferramentas lê comentários contíguos imediatamente anteriores a uma declaração no código-fonte. Itens de autocompletar de macros do pré-processador definidas no código-fonte também podem carregar seus comentários anteriores; a documentação de autocompletar do host vem dos metadados de vinculação. Use `//` (incluindo `///`) ou um bloco `/* ... */`, sem linha em branco entre o comentário e a declaração. Essa é uma convenção das ferramentas; os comentários continuam sendo comentários léxicos comuns para o compilador.

`@param name text` documenta um parâmetro. `@return text` e `@returns text` documentam o valor de retorno. O hover renderiza essas tags com rótulos do catálogo de idioma ativo. Tags desconhecidas permanecem visíveis como texto de comentário comum. A documentação de autocompletar de macros preserva o texto do comentário exatamente como foi escrito.

```VeroScript
// Adds two integers.
// @param left First addend.
// @param right Second addend.
// @return The sum.
int Add(int left, int right)
{
	return left + right;
}
```

<!-- docs-navigation -->

---

[Documentação do usuário](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../../en-US/language-basics/comments.md) · [de-DE](../../de-DE/language-basics/comments.md) · [es-ES](../../es-ES/language-basics/comments.md) · [fr-FR](../../fr-FR/language-basics/comments.md) · [it-IT](../../it-IT/language-basics/comments.md) · [ja-JP](../../ja-JP/language-basics/comments.md) · [ko-KR](../../ko-KR/language-basics/comments.md) · [pt-BR](comments.md) · [ru-RU](../../ru-RU/language-basics/comments.md) · [zh-CN](../../zh-CN/language-basics/comments.md) · [zh-TW](../../zh-TW/language-basics/comments.md)
