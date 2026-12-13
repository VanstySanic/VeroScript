# Namespaces

Namespaces organizam nomes e evitam colisões entre áreas distintas de um script. Um namespace pode conter variáveis, funções, structs, classes, interfaces, enums e outras declarações.

## Declarando e qualificando nomes

Declare um namespace com `namespace` e acesse seus membros com `::`:

```VeroScript
namespace Util
{
	int Seed = 10;

	int next_seed()
	{
		Seed = Seed + 1;
		return Seed;
	}
}

int current = Util::Seed;
int next = Util::next_seed();
```

Nomes qualificados tornam explícito o namespace proprietário. Use `::` para membros de namespace, membros de tipo, membros de enum e membros estáticos (`.` é reservado para acesso a valores/instâncias):

```VeroScript
enum class State
{
	Ready,
	Running
};

State state = State::Running;
```

## Qualificação global

Um `::` inicial inicia explicitamente a busca de nomes no escopo global/raiz:

```VeroScript
int GlobalValue = 3;

namespace Feature
{
	int GlobalValue = 9;

	int read_root_value()
	{
		return ::GlobalValue;
	}
}
```

O qualificador raiz ignora o namespace atual, aliases locais e o fallback de `using namespace`. Use `::Name` quando a intenção for referenciar uma declaração na raiz em vez de uma declaração encontrada pela busca léxica comum. Ele também pode qualificar um tipo ou namespace de nível raiz e é aceito em `using namespace ::Name`.

## Namespaces anônimos

`namespace { ... }` declara um namespace anônimo. No VeroScript, ele é um grupo de declarações transparente: não cria um namespace sintético e não fornece ligação no estilo de unidade de tradução do C++. Seus membros permanecem no namespace envolvente.

No escopo global, os membros de um namespace anônimo podem ser usados sem qualificação adicional:

```VeroScript
namespace
{
	int transparent_helper()
	{
		return 40;
	}
}

int main()
{
	print(transparent_helper() + 2);
	return 0;
}
```

A mesma regra se aplica dentro de um namespace nomeado. Os membros mantêm a qualificação do namespace envolvente:

```VeroScript
namespace Outer
{
	namespace
	{
		int nested_helper()
		{
			return 9;
		}
	}
}

int main()
{
	print(Outer::nested_helper());
	return 0;
}
```

Um namespace anônimo não altera o status de exportação nem a visibilidade do módulo. Exporte declarações individuais quando outro módulo precisar usá-las; use um namespace anônimo quando um agrupamento transparente melhorar a organização do código-fonte.

## O namespace padrão

Contêineres embutidos, tipos utilitários de valor e funções públicas de tempo de execução têm uma grafia recomendada sob o namespace reservado `std`:

```VeroScript
import "string.vs";

std::array<int> values = {1, 2, 3};
std::optional<int> selected = std::optional<int>(values[0]);
std::print(std::format("selected: {}", selected.get()));
```

Grafias globais existentes como `array`, `optional`, `print` e `format` permanecem como aliases de compatibilidade. `std::` é resolvido em tempo de compilação e não adiciona despacho de VM ou JIT. Funções de biblioteca-fonte como `std::sqrt` ainda exigem a importação normal de seu módulo; a qualificação não ignora `import`/`export`. O namespace global `std` é reservado e não pode ser estendido por scripts. `std::` e `::std::` explícitos resolvem diretamente para declarações padrão e permanecem isolados de tipos ou funções do usuário com o mesmo nome curto.

Um namespace organiza nomes, mas não altera automaticamente seu status de exportação. A visibilidade de uma declaração fora de seu módulo continua controlada pelas regras de `export` do módulo.

Consulte [O namespace `std`](standard-namespace.md) para as tabelas completas de aliases de tipos e funções.

## Usando um namespace

`using namespace` torna os membros diretos de um namespace disponíveis no escopo contêiner:

```VeroScript
namespace MathTools
{
	int base = 2;
}

using namespace MathTools;

int value = base + 3;
```

A diretiva afeta seu escopo contêiner e o código que vem depois dela. Ela não reexporta nomes nem afeta namespaces irmãos. Mantenha a qualificação completa quando nomes puderem colidir:

```VeroScript
int value = MathTools::base + 3;
```

Use namespaces para limites estáveis de nomes. Use `import` de módulo quando o objetivo for trazer declarações de outro arquivo-fonte.

<!-- docs-navigation -->

---

[Documentação do usuário](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../../en-US/language-basics/namespaces.md) · [de-DE](../../de-DE/language-basics/namespaces.md) · [es-ES](../../es-ES/language-basics/namespaces.md) · [fr-FR](../../fr-FR/language-basics/namespaces.md) · [it-IT](../../it-IT/language-basics/namespaces.md) · [ja-JP](../../ja-JP/language-basics/namespaces.md) · [ko-KR](../../ko-KR/language-basics/namespaces.md) · [pt-BR](namespaces.md) · [ru-RU](../../ru-RU/language-basics/namespaces.md) · [zh-CN](../../zh-CN/language-basics/namespaces.md) · [zh-TW](../../zh-TW/language-basics/namespaces.md)
