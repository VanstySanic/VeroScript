# Módulos

Módulos organizam declarações em torno dos limites de arquivos-fonte e controlam a visibilidade. Um módulo é normalmente representado por um arquivo `.vs`, importado com `import` e disponibilizado para outros módulos com `export`.

## Importando um módulo

Use `import` para importar um módulo-fonte ou um pacote de biblioteca:

```VeroScript
import "string.vs";

int main()
{
	print(std::strings::join(std::strings::split("a,b,c", ","), "-"));
}
```

Quando um módulo é importado mais de uma vez, sua identidade de módulo suprime carregamentos duplicados. Importar um módulo não expõe todas as suas declarações privadas; apenas declarações exportadas ficam disponíveis para módulos externos.

## Exportando declarações

Coloque `export` antes de uma declaração para torná-la disponível aos módulos importadores:

```VeroScript
export struct Box<T>
{
	T value;

	Box(T initial)
	{
		value = initial;
	}

	T get() const
	{
		return value;
	}
};

int hidden_value()
{
	return 99;
}
```

`Box` fica disponível como parte da API pública do módulo, enquanto `hidden_value` é privada por não ser exportada. Funções, variáveis, structs, classes, interfaces, enums e declarações genéricas podem ser exportadas.

## Reexportando um módulo

`export import` importa um módulo e disponibiliza as declarações exportadas desse módulo por meio do módulo atual:

```VeroScript
export import "string.vs";
```

Outro módulo pode importar a fachada e usar as declarações reexportadas por ela:

```VeroScript
import "string_facade.vs";

string text = std::strings::join(std::strings::split("a,b", ","), "-");
```

Reexportar não transforma declarações privadas em públicas e não copia o texto-fonte.

## Módulos e namespaces

Módulos tratam de dependências entre arquivos-fonte e visibilidade. Namespaces organizam nomes dentro de um módulo. Um módulo pode declarar múltiplos namespaces e pode importar declarações públicas de namespaces em outro módulo.

## Importando um pacote de biblioteca

Módulos-fonte e pacotes binários de biblioteca usam a mesma sintaxe `import`:

```VeroScript
import "DemoLibrary.vslib";
```

Um pacote de biblioteca pode expor apenas declarações que foram exportadas quando ele foi compilado. Consulte [Pacotes e distribuição](../../../../../../VeroScriptCli/Resources/Docs/User/pt-BR/packages.md) para criação, verificação e distribuição de pacotes.

## Macros públicas

Consulte [Pré-processador — Macros públicas](preprocessor.md#exported-macro-contract).

Tipos aninhados, declarações locais, regras de acesso e argumentos genéricos segmentados são descritos em [Escopos de tipo](scope.md).

<!-- docs-navigation -->

---

[Documentação do usuário](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../../en-US/language-basics/modules.md) · [de-DE](../../de-DE/language-basics/modules.md) · [es-ES](../../es-ES/language-basics/modules.md) · [fr-FR](../../fr-FR/language-basics/modules.md) · [it-IT](../../it-IT/language-basics/modules.md) · [ja-JP](../../ja-JP/language-basics/modules.md) · [ko-KR](../../ko-KR/language-basics/modules.md) · [pt-BR](modules.md) · [ru-RU](../../ru-RU/language-basics/modules.md) · [zh-CN](../../zh-CN/language-basics/modules.md) · [zh-TW](../../zh-TW/language-basics/modules.md)
