# 14: Usar o namespace padrão `std`

Este tutorial refatora um pequeno script que usa declarações não qualificadas de módulo para a grafia pública recomendada `std`. `std::` é um alias em nível de código-fonte para nomes padrão; ele não cria um segundo tipo de contêiner nem altera o comportamento em tempo de execução.

## Passo 1: prepare um script de pontuações

Crie `scores.vs`:

```VeroScript
import "math.vs";
import "string.vs";

int main()
{
	array<int> scores = {81, 92, 88};
	optional<int> selected = optional<int>(scores[1]);
	double root = std::sqrt(81.0);

	print(format("selected={}, root={}", selected.get(), root));
	return 0;
}
```

Verifique e execute primeiro:

```powershell
veroscript --check scores.vs
veroscript scores.vs
```

A primeira versão já qualifica a função matemática pertencente ao módulo. Funções da biblioteca padrão pertencentes a módulos estão disponíveis apenas por meio do seu namespace público `std`; apenas a pequena superfície principal de funções integradas permanece global.

## Passo 2: migre para `std::`

Altere apenas a qualificação dos nomes, não o algoritmo:

```VeroScript
import "math.vs";
import "string.vs";

int main()
{
	std::array<int> scores = {81, 92, 88};
	std::optional<int> selected = std::optional<int>(scores[1]);
	double root = std::sqrt(81.0);

	std::print(std::format("selected={}, root={}", selected.get(), root));
	std::print(std::strings::contains("scores", "core"));
	return 0;
}
```

Execute novamente os mesmos comandos de verificação e execução. `std::array<int>` e `array<int>` referem-se ao mesmo tipo da linguagem, e `std::print` e `print` referem-se à mesma função de runtime. `std::` é resolvido durante a compilação e não adiciona despacho em tempo de execução.

Pontos de entrada de matemática, E/S, sistema de arquivos, strings, caminhos, concorrência, tempo, thread, ambiente e entrada tipada existem apenas sob namespace. Suas grafias não qualificadas da biblioteca padrão, bem como nomes planos de compatibilidade como `std::now`, não são fornecidos. O código do usuário ainda pode definir uma função não relacionada com o mesmo nome não qualificado.

## Passo 3: entenda os limites de importação

Um alias do namespace padrão não é uma importação de módulo. Funções em código-fonte da biblioteca padrão continuam exigindo o módulo que as fornece:

- `math.vs` fornece `sqrt`, `sin`, `cos`, `tan`, `floor`, `ceil`, `round`, `trunc`, `pow`, `exp`, `log`, `log2`, `asin`, `acos`, `atan2`, `isfinite`, `isnan`, `pi`, `e`, `clamp` e `clamp_int`.
- `string.vs` fornece consultas de string por meio de `std::strings`, incluindo `last_find`, `repeat`, `remove_prefix` e `remove_suffix`.
- `io.vs` fornece operações de fluxo por meio de `std::io` e operações de sistema de arquivos por meio de `std::filesystem`.
- `path.vs` adiciona operações de caminho a `std::filesystem`; `concurrent.vs` usa `std::concurrent`.

Funções de console do runtime não exigem importação de módulo. Use `std::console::write` e `std::console::error` para saída sem quebra de linha, `std::console::flush()` para descarregar saída pendente e `std::console::is_interactive()` para detectar um terminal interativo.

Por exemplo, remover `import "math.vs";` não faz com que `std::sqrt` carregue o módulo matemático automaticamente. Importe o módulo primeiro e depois use o nome qualificado para que a dependência permaneça explícita.

## Passo 4: migre contêineres e tipos de valor

O namespace padrão também cobre mapas, conjuntos, filas, channels, tarefas e tipos de informação de reflexão:

```VeroScript
int main()
{
	std::map<string, int> totals = {"math": 2, "io": 1};

	std::print("math={}, io={}", totals["math"], totals["io"]);
	return 0;
}
```

Use a grafia agrupada `std` de forma consistente. Módulos da biblioteca padrão exportam símbolos reservados de implementação e a camada de namespace mapeia os nomes públicos para esses símbolos sem despacho em tempo de execução.

## Passo 5: mantenha explícitas a proteção de valores e as conversões

O exemplo atual também combina vinculações `const` com as funções globais integradas de conversão. `std::` não prefixa todas as funções integradas: mantenha `cast<T>`, `try_cast<T>` e `const_cast<T>` sem qualificação.

```VeroScript
const int published_score = selected.get();
double exact_score = cast<double>(scores[1]);
std::optional<int> narrowed = try_cast<int>(exact_score);

const std::array<int> explicitly_unlocked = {13};
// Use this deliberate const escape only when the underlying storage is known writable.
const_cast<std::array<int>>(explicitly_unlocked).push(published_score);
```

`cast<T>` exige a conversão, enquanto `try_cast<T>` retorna um `optional<T>` que o chamador pode inspecionar. `const_cast<T>` não converte um valor nem realiza verificação de tipo em tempo de execução; ele apenas remove o acesso `const` em tempo de compilação e, portanto, exige uso deliberado e controlado. As regras completas estão em [Conversões de tipo](../../../../../VeroScript/Resources/Docs/User/pt-BR/language-reference/type-conversions.md).

## Nomes qualificados na raiz

Um `::` inicial inicia a busca no escopo global/raiz. Ele ignora o namespace atual, aliases locais e o fallback de `using namespace`:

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

Use `::Name` quando a declaração raiz for intencional.

## Exercícios

1. Não substitua o exemplo por `std::unordered_map`; consulte a tabela completa de aliases e explique qual contêiner suportado é apropriado em seu lugar.
2. Adicione um `std::set<int>` e use-o para remover pontuações duplicadas.
3. Importe `string.vs` e chame `std::strings::contains` ou `std::strings::starts_with`.

Consulte a tabela completa do [namespace padrão `std`](../../../../../VeroScript/Resources/Docs/User/pt-BR/language-basics/standard-namespace.md). O exemplo executável é [`examples/standard_namespace.vs`](../../../../../VeroScript/Resources/Scripts/examples/standard_namespace.vs).

<!-- docs-navigation -->

---

[Tutoriais](../index.md)

Idioma: [en-US](../../en-US/advanced/14-standard-namespace.md) · [de-DE](../../de-DE/advanced/14-standard-namespace.md) · [es-ES](../../es-ES/advanced/14-standard-namespace.md) · [fr-FR](../../fr-FR/advanced/14-standard-namespace.md) · [it-IT](../../it-IT/advanced/14-standard-namespace.md) · [ja-JP](../../ja-JP/advanced/14-standard-namespace.md) · [ko-KR](../../ko-KR/advanced/14-standard-namespace.md) · [pt-BR](14-standard-namespace.md) · [ru-RU](../../ru-RU/advanced/14-standard-namespace.md) · [zh-CN](../../zh-CN/advanced/14-standard-namespace.md) · [zh-TW](../../zh-TW/advanced/14-standard-namespace.md)
