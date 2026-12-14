# Transpiler C++

`VeroScriptCppTranspiler` converte um subconjunto C++17 estrito que preserva semântica
para código-fonte VeroScript. Ele compartilha a AST e o mapeamento de tipos do [Frontend
C++](frontend.md), mas é independente do BindGen e da
ABI Interop neutra em linguagem.

## Conversão de arquivo único

```powershell
VeroScriptCppTranspiler Resources/Examples/Basic.cpp `
  -o build/Basic.vs `
  --source-map build/Basic.vs.map.json
```

O resultado contém código-fonte VeroScript e um mapa de código-fonte opcional em nível de
declaração. O código-fonte gerado é validado pelo compilador do VeroScript por padrão, e
a saída é gravada somente após a análise, o rebaixamento e a validação serem bem-sucedidos.

`FTranspileOptions` controla a validação do código-fonte gerado, o caminho do código-fonte gerado
usado para mapas de código-fonte e diagnósticos, tipos adicionais de host e enum conhecidos,
aliases de tipo conhecidos e mapeamentos explícitos de atributos. As opções de projeto correspondentes
carregam validação e mapeamentos de atributos para a saída do projeto. Um resultado bem-sucedido
contém `Source`, `SourceMapJson` e diagnósticos; o modo de projeto retorna
os arquivos gerados mais seu manifesto.

A CLI também aceita mapeamentos repetíveis `--attribute-map cpp=vero`. Atributos
nos namespaces `veroscript::` e `vero::` são rebaixados diretamente; outros
namespaces de atributos exigem um mapeamento explícito. O mapeamento é repetível para que
vários namespaces de fornecedores C++ possam ser traduzidos para nomes de anotações do VeroScript.
O código-fonte gerado é validado por padrão; use `--no-validate` somente quando uma
etapa separada de validação for responsável por verificar os arquivos gerados.

As opções da CLI são:

| Opção | Significado |
| --- | --- |
| `-o`, `--output` | Saída VeroScript de arquivo único; exige exatamente uma entrada. |
| `--source-map` | Mapa de código-fonte opcional em nível de declaração para arquivo único. |
| `--output-dir` | Habilita o modo de projeto e emite um código-fonte e um mapa por entrada. |
| `--manifest` | Caminho do manifesto do projeto; o padrão é `transpile.manifest.json` no diretório de saída. |
| `--attribute-map` | Mapeamento exato repetível de atributo C++ para anotação VeroScript. |
| `--no-validate` | Ignora a compilação do código-fonte gerado; reserve para testes controlados de ferramentas. |
| `--version`, `--help` | Imprime informações de versão ou uso. |

## Conversão de projeto

```powershell
VeroScriptCppTranspiler Source/Types.cpp Source/Game.cpp `
  --output-dir build/generated `
  --manifest build/generated/transpile.manifest.json
```

O modo de projeto analisa e mescla todas as entradas antes de emitir qualquer coisa. Ele emite
um arquivo `.vs` e um mapa de código-fonte por entrada, além de um manifesto determinístico. O
manifesto lista os módulos gerados como importações implícitas e habilita acesso em todo o
projeto; passe as mesmas políticas ao compilador, ao runtime e ao workspace da IDE.
Colisões de nome base recebem hashes de caminho determinísticos. Funções com declaração e
definição correspondentes e globais `extern` são mescladas antes da emissão.

O manifesto do projeto usa estes campos estáveis:

```json
{
	"version": 1,
	"kind": "veroscript.transpiled-project",
	"allowProjectWideAccess": true,
	"modulePaths": ["Types.vs"],
	"implicitImportPaths": ["Types.vs"],
	"files": [
		{
			"input": "Source/Types.cpp",
			"source": "Types.vs",
			"sourceMap": "Types.vs.map.json"
		}
	]
}
```

O manifesto, os arquivos-fonte gerados e os mapas de código-fonte devem vir da mesma
execução de transpilação. Os caminhos nos campos de arquivo gerado são relativos ao projeto.

## Subconjunto suportado

O subconjunto suportado inclui código baseado em valores, namespaces, enums, classes e
structs, construtores, métodos, globais, contêineres, `this->member`, `static_cast`
escalar, aliases `typedef`/`using`, strings brutas comuns e `u8`, além de
`throw` tipado, `try`/`catch`, manipuladores catch-all e relançamento. Templates de alias
são expandidos em tipos de declaração estruturados. Templates de classe, struct e função livre
com apenas parâmetros `typename`/`class`, incluindo argumentos de tipo padrão à direita,
são rebaixados para genéricos abertos do VeroScript. Inicializadores de enum C++ usam o
mesmo avaliador verificado do frontend. Membros de dados `inline static` e
membros de dados estáticos não inline com uma definição correspondente são suportados.

Atributos de declaração são rebaixados para anotações do VeroScript. Atributos
explícitos usam `@Name`; atributos de parâmetro C++ são rejeitados pelo transpilador C++
porque ele ainda não oferece suporte ao mapeamento para anotações de parâmetro do VeroScript,
embora o BindGen os preserve no catálogo. Destrutores e declarações `friend` suportadas são
rebaixados quando sua semântica é representável; definições `friend` inline não são
aceitas. O modo de projeto resolve declarações correspondentes entre entradas. Corpos de
métodos comuns permanecem em seu módulo definidor; membros especiais e dados estáticos
mantêm os requisitos de mesmo arquivo do núcleo.

## Semântica rejeitada

Operações de propriedade, acesso arbitrário por ponteiro, RTTI, corrotinas, recursos avançados de
templates C++, recursos não suportados da biblioteca padrão, propriedade compartilhada,
globais `extern` não resolvidas, construções de alocação e armazenamento, campos ou globais de
referência, `constexpr`/`consteval`/`constinit`/`noexcept` não suportados, `goto` e formas de
atributo ou `friend` não suportadas são rejeitados. O transpiler nunca apaga silenciosamente um
recurso semântico que não consegue representar.

Listas de parâmetros de template locais a métodos, chamadas explícitas com argumentos de template
de função C++, parâmetros sem tipo, pacotes, especialização, SFINAE, concepts e
expressões dependentes em tempo de compilação permanecem fora do subconjunto que preserva
semântica. Um alias genérico referenciado dentro de um corpo de função opaco, sequência de tokens
`friend` ou inicializador é rejeitado porque a substituição textual não consegue
preservar as regras de consulta do C++.

A mesclagem de projeto não é um vinculador. Definições qualificadas de namespace continuam sendo
declarações de namespace. Funções ou variáveis duplicadas com vinculação interna
produzem `cpp.merge.internal_linkage_collision`; a ferramenta não as renomeia
nem seleciona uma definição de acordo com a ordem de entrada. Múltiplas saídas são efetivadas
juntas para que um mapa de código-fonte não possa ficar dessincronizado com seu código-fonte gerado.

A validação de projeto compila o grafo final de módulos gerados com as políticas de
visibilidade do manifesto. Erros são mapeados de volta para os arquivos C++ originais. Uma mesclagem
que não consegue preservar o escopo de consulta de um construtor/destrutor é rejeitada. Definições
fora da classe para templates de classe continuam não suportadas e produzem um diagnóstico explícito.

## Tipos numéricos e literais inteiros

Variáveis locais e destinos de `static_cast` usam o mesmo mapeamento de plataforma que as assinaturas de declaração. Literais inteiros selecionam seu tipo usando o modelo de dados C++17 da plataforma de compilação da ferramenta e, em seguida, usam sufixos de script; literais octais, binários e separadores de dígitos preservam seus valores. Literais de ponto flutuante hexadecimais e literais `long double` são rejeitados explicitamente. Conversões numéricas exigem valores dentro do intervalo de destino e relatam erros de intervalo de script caso contrário; código que depende de truncamento por estreitamento do C++ ou promoção de sinais mistos precisa de reescrita explícita.

`std::pair<T,U>` mapeia para o builtin flexível `pair<T,U>` do núcleo. Se um template de usuário visível com o mesmo nome e aridade capturar esse tipo, a transpilação falha com `cpp.transpile.standard_pair_shadowed`, inclusive no modo de projeto e com a validação do código-fonte gerado desabilitada. Renomeie o template de usuário ou forneça um adaptador explícito. Templates de outra aridade ou em namespaces não relacionados podem coexistir.

Parâmetros de template do VeroScript não podem sombrear um tipo global ou alias comum.
Essas declarações C++ são rejeitadas com `cpp.transpile.template_parameter_shadow_unsupported`
antes da saída, inclusive no modo de projeto e com a validação do código-fonte gerado desabilitada.
Renomeie o parâmetro de template C++ antes de transpilar. Templates de alias são resolvidos
estruturalmente e preservam suas próprias vinculações de parâmetros.

Tipos de declaração estruturados usam nomes absolutos de tipos de usuário, incluindo argumentos
de template aninhados, de modo que mover declarações entre namespaces de saída não possa revinculá-los.
Tipos base preservam seus escopos de consulta originais. A gramática de herança de destino não consegue
expressar uma base global ocultada por um homônimo léxico; isso falha antes da saída com
`cpp.transpile.global_base_shadowed`, inclusive quando a validação do código-fonte gerado está desabilitada.
Bases de contêiner builtin e bases de parâmetro de tipo dependente são rejeitadas com
`cpp.transpile.base_type_unsupported`; a herança exige um tipo de registro conhecido.

<!-- docs-navigation -->

---

[Documentação do usuário](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../en-US/transpiler.md) · [de-DE](../de-DE/transpiler.md) · [es-ES](../es-ES/transpiler.md) · [fr-FR](../fr-FR/transpiler.md) · [it-IT](../it-IT/transpiler.md) · [ja-JP](../ja-JP/transpiler.md) · [ko-KR](../ko-KR/transpiler.md) · [pt-BR](transpiler.md) · [ru-RU](../ru-RU/transpiler.md) · [zh-CN](../zh-CN/transpiler.md) · [zh-TW](../zh-TW/transpiler.md)
