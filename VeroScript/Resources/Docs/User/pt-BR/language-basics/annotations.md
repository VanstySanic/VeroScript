# Anotações e metadados de código-fonte

Coloque `@Name` ou `@Name(arguments)` antes de uma declaração. Uma anotação é apenas metadado descritivo até que uma extensão carregada lhe atribua comportamento. Ela é distinta do contêiner de valor `std::attribute<T>`.

Os argumentos preservam flags, tipos escalares, valores nomeados e grupos aninhados na ordem do código-fonte, incluindo nomes repetidos. Eles não são expressões executáveis arbitrárias. Use acesso indexado para preservar duplicatas; `find_annotations` segue a política registrada de nomes de anotação; `find_arguments` usa o nome exato do argumento armazenado. Os nomes de anotação incluem `@`.

```VeroScript
/// Example metadata.
@Tag(data=(size=4, enabled=true), label="Example")
class Value
{
};

int main()
{
	type<Value> info = type<Value>();
	assert(info.has_annotation("@Tag"));
	annotation_info tag = info.annotation(0);
	assert(tag.name() == "@Tag");
	assert(tag.argument(0).argument(1).bool_value());
	print(tag.argument(0).argument(0).int64_value());
	return 0;
}
```

## Reflexão estruturada

Consulte [Reflexão — Reflexão estruturada](reflection.md#reflection-metadata-contract).

[Reflexão](reflection.md) · [Comentários](comments.md) · [std::compiler](../standard-library/compiler.md)

## Correspondência de nomes de anotação

Os nomes diferenciam maiúsculas e minúsculas por padrão. Uma extensão pode definir `annotation_definition.case_sensitive = false` antes do registro para fazer com que `@GuiWidget`, `@guiWidget`, `@guiwidget` e `@GUIWIDGET` sejam resolvidos para uma única definição. As inscrições de processadores, `has_annotation`, `find_annotations` e `annotation_info.matches_name(name)` usam essa política de definição. `name()` e `raw_text()` preservam a grafia do código-fonte; `definition().name()` retorna o nome registrado e `definition().case_sensitive()` informa a política. Nomes de argumentos e chaves de metadados continuam diferenciando maiúsculas e minúsculas. Anotações não registradas continuam diferenciando maiúsculas e minúsculas.

Os limites do prefixo `@` inicial diferem conforme o método de consulta:

- `has_annotation(name)` aceita um prefixo `@` inicial opcional (por exemplo, tanto `has_annotation("@Note")` quanto `has_annotation("Note")` correspondem a `@Note`).
- `find_annotations(name)` e `annotation_info.matches_name(name)` exigem que a consulta corresponda à forma armazenada do prefixo `@`: para `@Note` (armazenado com `@`), `find_annotations("@Note")` corresponde, enquanto `find_annotations("Note")` retorna um array vazio. Sob `case_sensitive = false`, `find_annotations("@guiwidget")` e `matches_name("@gUIwIDGET")` correspondem a `@GuiWidget`, enquanto `find_annotations("guiwidget")` retorna um array vazio. Anotações no estilo de macro registradas sem `@` (como `guimeta(...)`) são correspondidas sem `@`.

```VeroScript
@Note(text="example")
class Marked
{
};

int main()
{
	type<Marked> info = type<Marked>();
	assert(info.has_annotation("@Note"));
	assert(info.has_annotation("Note"));
	assert(len(info.find_annotations("@Note")) == 1);
	assert(len(info.find_annotations("Note")) == 0);
	return 0;
}
```

## Anotações em membros de enum e parâmetros

As anotações também podem ser anexadas a membros de enum (`@Display Ready`) e como anotações de prefixo em parâmetros de funções livres, métodos, interfaces, construtores, operadores e declarações genéricas (`@Tag`, `@Tag()`, `@Tag(...)` ou `Tag(...)`).

<!-- docs-navigation -->

---

[Documentação do usuário](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/pt-BR/index.md) · [en-US](../../en-US/language-basics/annotations.md) · [de-DE](../../de-DE/language-basics/annotations.md) · [es-ES](../../es-ES/language-basics/annotations.md) · [fr-FR](../../fr-FR/language-basics/annotations.md) · [it-IT](../../it-IT/language-basics/annotations.md) · [ja-JP](../../ja-JP/language-basics/annotations.md) · [ko-KR](../../ko-KR/language-basics/annotations.md) · [pt-BR](annotations.md) · [ru-RU](../../ru-RU/language-basics/annotations.md) · [zh-CN](../../zh-CN/language-basics/annotations.md) · [zh-TW](../../zh-TW/language-basics/annotations.md)
