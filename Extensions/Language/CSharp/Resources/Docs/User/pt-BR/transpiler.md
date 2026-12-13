# Transpilador C#

`VeroScriptCSharpTranspiler` converte um subconjunto estrito e estaticamente analisável de
C# 12 em código-fonte VeroScript. Ele usa informações semânticas do Roslyn em conjunto com
`VeroScriptCSharpFrontend`; não realiza substituição textual de tokens. O transpilador é uma
ferramenta de conversão de código-fonte, separada do SDK de runtime C#, do BindGen e do
backend AOT de VeroScript para C#.

## Conversão de arquivo único

```powershell
veroscript-csharp-transpiler Program.cs -o Program.vs `
	--source-map Program.vs.map.json `
	--veroscript veroscript
```

`--veroscript` seleciona o executável do VeroScript ou a raiz do SDK usada para validar o
código-fonte gerado. A validação é habilitada por padrão. O comando grava o arquivo VeroScript
e o mapa de origem somente após análise, rebaixamento, validação e preparação de saída serem
bem-sucedidos; uma conversão sem sucesso não substitui uma saída existente.

A API pública da biblioteca fornece `CSharpTranspiler.TranspileSource` e
`CSharpTranspiler.TranspileFile`. Os resultados contêm o código-fonte gerado, o JSON do mapa
de origem e valores `CSharpDiagnostic`. `CSharpTranspileOptions` controla a validação, o
validador, o caminho gerado, o tempo limite e as opções de análise C#.

## Conversão de projeto

```powershell
veroscript-csharp-transpiler Models/User.cs Services/UserService.cs `
	--project-root . `
	--output-dir generated/veroscript `
	--veroscript veroscript
```

O modo de projeto analisa todas as entradas como uma única compilação C#. Ele resolve símbolos
entre arquivos, deriva importações explícitas, preserva caminhos relativos a `--project-root`
e grava um arquivo-fonte gerado e um mapa de origem `.map.json` por entrada. O manifesto
padrão é `transpile.manifest.json`; use `--manifest` para selecionar outro caminho. Os
arquivos gerados e o manifesto são confirmados como um único conjunto de saída e revertidos
se a preparação falhar.

A API de projeto é `CSharpTranspiler.TranspileProject` com `CSharpTranspileProjectOptions`.
Seu resultado contém registros de arquivos gerados, o JSON determinístico do manifesto e
diagnósticos. Cada entrada deve estar dentro da raiz do projeto e ocorrer apenas uma vez.

Se duas entradas produzirem o mesmo nome de saída relativo, o nome posterior recebe um sufixo
determinístico de hash de caminho.

## Opções de linha de comando

| Opção | Escopo e significado |
| --- | --- |
| `-o`, `--output` | Caminho de saída em arquivo único. Obrigatório no modo de arquivo único e não permitido no modo de projeto. |
| `-h`, `--help` | Imprime informações de uso e encerra. |
| `--version` | Imprime a versão do transpilador e encerra. |
| `--source-map` | Caminho do mapa de origem em arquivo único. O padrão é `<output>.map.json`; não permitido no modo de projeto. |
| `--output-dir` | Habilita o modo de projeto e seleciona o diretório de saída gerado. |
| `--manifest` | Caminho do manifesto do projeto. O padrão é `transpile.manifest.json` dentro do diretório de saída. |
| `--project-root` | Raiz usada para calcular nomes de saída relativos ao projeto. Toda entrada deve estar dentro dela. |
| `--reference` | Adiciona um assembly de metadados; repita a opção para múltiplos assemblies. |
| `--language-version` | Seleciona a versão da linguagem C# usada na análise. |
| `--veroscript` | Seleciona o executável validador do VeroScript ou a raiz do SDK. |
| `--timeout` | Define o tempo limite de validação do código-fonte gerado em segundos; o padrão é 120. |
| `--no-validate` | Ignora a validação pelo compilador; use apenas quando outra etapa explícita validar o código-fonte gerado. |

O modo de projeto é selecionado quando mais de uma entrada é fornecida ou quando
`--output-dir` ou `--manifest` está presente. Ele sempre exige `--output-dir`.

## Metadados de saída

Um mapa de origem registra os caminhos de origem e gerado e um array de mapeamentos. Cada
mapeamento identifica uma linha gerada e o caminho de origem, linha e coluna correspondentes:

```json
{
	"version": 1,
	"source": "Program.cs",
	"generated": "Program.vs",
	"mappings": [
		{
			"generatedLine": 1,
			"sourcePath": "Program.cs",
			"sourceLine": 1,
			"sourceColumn": 1
		}
	]
}
```

O manifesto do projeto usa os seguintes campos estáveis:

```json
{
	"version": 1,
	"kind": "veroscript.csharp-transpiled-project",
	"projectWideAccess": true,
	"files": [
		{
			"input": "Models/User.cs",
			"output": "Models/User.vs",
			"sourceMap": "Models/User.vs.map.json"
		}
	]
}
```

Os caminhos no manifesto são relativos ao projeto e usam `/` como separador. Mantenha juntos
o manifesto, os arquivos-fonte gerados e os mapas de origem da mesma execução de transpilação.

## Superfície C# suportada

O subconjunto suportado inclui:

- namespaces, enums, classes, structs e classes estáticas usadas como declarações em nível de
  namespace;
- campos públicos, protegidos e privados, propriedades automáticas simétricas, construtores,
  membros estáticos, membros de instância e métodos;
- tipos genéricos sem restrições e funções livres, tipos primitivos e os tipos de contêiner
  padrão do VeroScript;
- inferência de tipo local, chamadas, criação de objetos e coleções, indexação, casts,
  aritmética, atribuições, condições, laços incluindo `do`/`while` e laços `for` clássicos com
  múltiplas declarações ou expressões de iteração, `foreach` e `switch`;
- fluxo de controle comum `throw`, `try`, `catch` e `finally`;
- aliases de tipo, variáveis locais constantes, `params`, tipos delegate/função e lambdas de
  expressão ou bloco;
- métodos com retorno por referência, variáveis locais por referência, rótulos e `goto`,
  rebaixados para as formas correspondentes de alias e fluxo de controle do VeroScript.

Invocações explícitas de membros genéricos são preservadas com seus argumentos de tipo
concretos quando a chamada é representável; por exemplo, `Helpers.Pick<long>(1)` torna-se
`Helpers::Pick<int64>(1)`. Declarações de tipos aninhados são rejeitadas com um diagnóstico
em vez de emitidas como VeroScript inválido ou ambíguo; mova a declaração para o escopo de
namespace quando ela precisar ser transpilada.

`Console.Write` e `Console.WriteLine` mantêm seu comportamento distinto de quebra de linha.
O comportamento de closure por referência do C# também é preservado onde as formas de lambda
suportadas exigem isso. Literais de string retêm NUL e outros caracteres de controle
suportados. Substitutos (surrogates) UTF-16 não pareados falham de forma fechada porque o
VeroScript não possui representação UTF-8 sem perdas para eles.

O VeroScript gerado segue as regras normais de sintaxe e indentação do VeroScript. Por
exemplo, um método C# suportado é emitido como uma função VeroScript com tipos explícitos:

```VeroScript
int Add(int left, int right)
{
	return left + right;
}
```

## Limites explícitos

Recursos cuja semântica não pode ser representada fielmente são rejeitados com um diagnóstico
`VSCT2001` em vez de aproximados silenciosamente. A fronteira atual de rejeição inclui:

- `async`/`await`, tarefas, iteradores e sintaxe de consulta LINQ;
- declarações de delegate e eventos;
- semântica de referências anuláveis, código `unsafe` ou ponteiros, reflexão e `dynamic`;
- restrições genéricas e interfaces;
- filtros de `catch`;
- propriedades assimétricas ou computadas;
- encadeamento de construtores; e
- tipos parciais divididos entre arquivos.

`--reference` pode ser repetido para assemblies de metadados, e `--language-version` seleciona a versão da sintaxe C#. Essas opções não ampliam a semântica VeroScript suportada. `--timeout` limita a validação do código-fonte gerado. Use `--no-validate` apenas quando outra etapa explícita realizar a validação pelo compilador; o sucesso da geração de código-fonte por si só não garante que a saída seja executável.

## Rebaixamento de inteiros e limites numéricos

O Transpilador preserva por padrão adição, subtração, multiplicação, negação, incrementos, atribuições compostas e conversões integrais não verificadas com envolvimento (wraparound) na largura resolvida. Contagens de deslocamento são mascaradas para 31 ou 63. Atribuições compostas avaliam o destino e seu valor anterior uma única vez antes do operando direito; propriedades automáticas são emitidas como campos. Divisão e resto inteiros lançam exceções de script capturáveis para divisores zero e estouro de mínimo com sinal dividido por -1. Constantes `double` de valor inteiro mantêm tipo de ponto flutuante.

<a id="numeric-and-console-boundaries"></a>

Contextos explícitos `checked`/`unchecked`, divisão/resto de ponto flutuante não constantes ou conversões de ponto flutuante para inteiro não constantes e constantes de ponto flutuante não finitas falham com `VSCT2001`, inclusive quando a validação está desabilitada. Constantes numéricas finitas em tempo de compilação são dobradas pelo Roslyn. A análise usa a configuração padrão de compilação não verificada e não importa a opção de verificação de estouro de um projeto consumidor.

Casts integrais de enum envolvem através de sua largura subjacente declarada. Enums sem sinal de 64 bits, mutações aritméticas/bit a bit de enums, estreitamento não constante de `double` para `float` e conversão não constante de inteiro de 64 bits para `float` falham com `VSCT2001`. `Console` aceita um argumento de string, inteiro ou booleano e `Console.WriteLine()` vazio. `Console.Write` usa `std::console::write` sem quebra de linha; `Console.WriteLine` usa `std::print` com quebra de linha. O texto booleano é `True`/`False`, inclusive na concatenação de strings e em `+=`. A qualificação de funções padrão impede que funções do código-fonte com o mesmo nome interceptem a saída ou a conversão de inteiros para texto. Sobrecargas formatadas ou com múltiplos argumentos de `Console`, bem como formatação de ponto flutuante, enum, objeto ou array, falham de forma fechada em vez de alterar a semântica de texto do CLR.

O transpilador C# aplica promoções de operando do Roslyn antes de comparações mistas entre inteiros e ponto flutuante, preservando o arredondamento de `float` do C# antes da comparação no núcleo.

Ramificações condicionais numéricas aplicam as conversões implícitas selecionadas pelo Roslyn, preservando larguras de inteiros e arredondamento de `float`; apenas a ramificação selecionada é avaliada. Conversões não constantes de inteiro de 64 bits para `float` também são rejeitadas dentro de ramificações condicionais.

## Caminhos de saída vinculados

No Windows, aliases de caminho `\\?\`, `\\.\` e GUID de volume são comparados por sua localização final no sistema de arquivos. Esses aliases não podem contornar as mesmas verificações; caminhos de saída distintos continuam suportados.

As CLIs do BindGen e do Transpiler resolvem links simbólicos de diretórios e arquivos existentes antes de preparar a saída. Caminhos através de links simbólicos ou junções do Windows não podem sobrescrever uma fonte de entrada nem nomear a mesma saída duas vezes. Saídas distintas dentro de diretórios vinculados continuam suportadas.

`--timeout` e `ValidationTimeout` cobrem o encerramento do validador e a leitura de ambos os fluxos de saída para cada invocação. Se um inicializador encerrar enquanto um processo filho mantiver um pipe redirecionado aberto, a validação ainda falha com `VSCT2004` quando o prazo expira. Uma validação com falha não substitui os arquivos de saída da CLI.

Campos estáticos e propriedades automáticas aceitam inicializadores omitidos ou constantes em tempo de compilação. Inicializadores estáticos não constantes e construtores estáticos falham com `VSCT2001`, mesmo quando a validação está desabilitada, porque a inicialização global do VeroScript não pode preservar o momento de inicialização de tipos do CLR, os efeitos colaterais ou a ordem de dependências. Inicialize o estado estático dinâmico explicitamente a partir de `Main` ou de outro método controlado pela aplicação.

Campos e propriedades automáticas de string, array e coleções mapeadas exigem um inicializador explícito não nulo. Coleções mapeadas incluem `List<T>`, `Dictionary<TKey, TValue>`, `SortedDictionary<TKey, TValue>`, `HashSet<T>`, `Queue<T>` e `Stack<T>`. A inicialização omitida e a atribuição de `null` a esses tipos falham com `VSCT2001`, mesmo sem validação, porque substituir referências nulas do CLR por strings ou contêineres vazios altera o comportamento de igualdade e de exceções. Comparações de igualdade e desigualdade de arrays e coleções mapeadas não nulas suportadas contra `null` continuam suportadas; comparações de strings contra `null` estão fora do subconjunto.

## Colisões de nomes de saída

Nomes de saída de projetos do Transpiler são comparados sem distinção entre maiúsculas e minúsculas e após normalização Unicode NFC em todos os hosts. As entradas são alocadas na ordem dos caminhos. Uma colisão recebe um sufixo determinístico de hash de caminho; se esse nome já estiver ocupado, um sufixo numérico adicional é usado. Leia os registros retornados ou o manifesto para obter os nomes de arquivo reais em vez de reconstruí-los.

<!-- docs-navigation -->

---

[Documentação do usuário](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../en-US/transpiler.md) · [de-DE](../de-DE/transpiler.md) · [es-ES](../es-ES/transpiler.md) · [fr-FR](../fr-FR/transpiler.md) · [it-IT](../it-IT/transpiler.md) · [ja-JP](../ja-JP/transpiler.md) · [ko-KR](../ko-KR/transpiler.md) · [pt-BR](transpiler.md) · [ru-RU](../ru-RU/transpiler.md) · [zh-CN](../zh-CN/transpiler.md) · [zh-TW](../zh-TW/transpiler.md)
