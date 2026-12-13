# 07: Módulos, importações e o pré-processador

Quando um programa abrange mais de um arquivo, módulos organizam dependências e APIs públicas. O pré-processador seleciona código-fonte antes da compilação. Este tutorial começa com uma implementação privada e exporta apenas a função de que outros arquivos precisam.

## Passo 1: crie um módulo

Crie `math_utils.vs`:

```VeroScript
export int square(int value)
{
	return value * value;
}

int hidden_value()
{
	return 99;
}
```

`export` torna `square` parte das declarações públicas do módulo. `hidden_value` é privada ao módulo e não faz parte da API pública da biblioteca.

Crie `main.vs`:

```VeroScript
import "math_utils.vs";

int main()
{
	print(square(7));
	return 0;
}
```

Execute ambos os arquivos a partir do mesmo diretório:

```powershell
veroscript --check main.vs
veroscript main.vs
```

## Passo 2: reexporte um módulo

Crie `facade.vs`:

```VeroScript
export import "math_utils.vs";
```

O ponto de entrada agora pode importar apenas a fachada:

```VeroScript
import "facade.vs";

int main()
{
	print(square(8));
	return 0;
}
```

Reexportar continua expondo declarações que o módulo original exportou; isso não torna `hidden_value` pública.

## Passo 3: adicione uma condição em tempo de compilação

O pré-processador seleciona código-fonte em tempo de compilação; use instruções `if` comuns em tempo de execução para decisões em tempo de execução:

```VeroScript
#define MESSAGE "development"

#ifdef RELEASE
#define MESSAGE "release"
#endif

int main()
{
	print(MESSAGE);
	return 0;
}
```

Defina `RELEASE` na linha de comando:

```powershell
veroscript --check main.vs
veroscript -D RELEASE main.vs
```

Macros expandem antes da compilação. Evite dar a macros os mesmos nomes de funções e use uma função real quando a lógica se tornar substancial.

## Passo 4: agrupe declarações com um namespace anônimo

Um namespace anônimo usa `namespace { ... }`. Ele agrupa declarações sem adicionar outra qualificação. No VeroScript ele é transparente; não cria um namespace sintético nem fornece vinculação interna no estilo C++.

```VeroScript
namespace
{
	int local_helper()
	{
		return 6;
	}
}

int main()
{
	print(local_helper());
	return 0;
}
```

Dentro de um namespace nomeado, os membros preservam o namespace envolvente:

```VeroScript
namespace Diagnostics
{
	namespace
	{
		int code()
		{
			return 200;
		}
	}
}

int main()
{
	print(Diagnostics::code());
	return 0;
}
```

Use `export` em declarações individuais quando outro módulo precisar vê-las. Um namespace anônimo em si não é exportado e não torna declarações privadas por si só.

## Exercícios

1. Exporte uma função `cube` e chame-a a partir do módulo principal.
2. Crie uma fachada que reexporte tanto o módulo de strings quanto o seu módulo matemático.
3. Adicione um ramo `#if` que imprima informações extras em um build de depuração.
4. Coloque um auxiliar em um namespace anônimo dentro de um namespace nomeado e chame-o através da qualificação envolvente.

Consulte [Módulos](../../../../../VeroScript/Resources/Docs/User/pt-BR/language-basics/modules.md), [Pré-processador](../../../../../VeroScript/Resources/Docs/User/pt-BR/language-basics/preprocessor.md) e [Namespaces](../../../../../VeroScript/Resources/Docs/User/pt-BR/language-basics/namespaces.md). Os exemplos distribuídos são [`examples/reexport_main.vs`](../../../../../VeroScript/Resources/Scripts/examples/reexport_main.vs) e [`examples/preprocessor.vs`](../../../../../VeroScript/Resources/Scripts/examples/preprocessor.vs).

Próximo: [Strings, arquivos e caminhos](../standard-library/08-strings-files-and-paths.md).

<!-- docs-navigation -->

---

[Tutoriais](../index.md)

Idioma: [en-US](../../en-US/language/07-modules-and-preprocessor.md) · [de-DE](../../de-DE/language/07-modules-and-preprocessor.md) · [es-ES](../../es-ES/language/07-modules-and-preprocessor.md) · [fr-FR](../../fr-FR/language/07-modules-and-preprocessor.md) · [it-IT](../../it-IT/language/07-modules-and-preprocessor.md) · [ja-JP](../../ja-JP/language/07-modules-and-preprocessor.md) · [ko-KR](../../ko-KR/language/07-modules-and-preprocessor.md) · [pt-BR](07-modules-and-preprocessor.md) · [ru-RU](../../ru-RU/language/07-modules-and-preprocessor.md) · [zh-CN](../../zh-CN/language/07-modules-and-preprocessor.md) · [zh-TW](../../zh-TW/language/07-modules-and-preprocessor.md)
