# C# AOT

`veroscript aot --target=csharp` converte um programa VeroScript verificado em tempo de
compilação em código-fonte C#. A aplicação gerada pode ser compilada normalmente ou publicada
com .NET NativeAOT. Ela não carrega `VeroScriptInterop` em tempo de execução e é separada do
SDK gerenciado de incorporação `VeroScriptCSharp`.

## Fronteira de runtime

O projeto gerado tem como alvo .NET 8 ou .NET 9. O host fornece o SDK .NET e escolhe
publicação dependente de framework, autocontida ou NativeAOT no momento da compilação.
O código-fonte VeroScript é verificado como um único grafo de módulos antes da emissão do
código-fonte C#; o código-fonte gerado não depende de uma instalação do VeroScript após a
geração.

## Saída em arquivo único

```powershell
veroscript aot --target=csharp app.vs -o Program.cs
```

Use `-I`/`--import-path` para módulos da aplicação que não estejam ao lado do arquivo de
entrada:

```powershell
veroscript aot --target=csharp -I modules app.vs -o Program.cs
```

A saída é um arquivo-fonte C#, não um executável. Adicione-o a um projeto no estilo SDK com
alvo `net8.0` ou `net9.0` e compile ou publique com `dotnet`. O arquivo de saída só é
substituído após uma geração bem-sucedida.

## Bundle de código-fonte

Para saída determinística em múltiplos arquivos, use `--output-dir` e `--bundle-name`:

```powershell
veroscript aot --target=csharp app.vs --output-dir generated --bundle-name App
dotnet publish generated/App.csproj -c Release -r win-x64 --self-contained true
```

O bundle contém `App.runtime.g.cs`, `App.program.g.cs`, `App.entry.g.cs`, `App.csproj` e
`App.manifest.json`. O manifesto registra a lista de arquivos gerados e a ordem das unidades
de compilação. Os arquivos são unidades comuns de classes parciais; nenhuma inclusão textual
nem dependência de runtime em tempo de geração é necessária.

<a id="aot-project-inputs"></a>

### Entradas do host em projetos gerados

O `.csproj` gerado usa `EnableDefaultCompileItems=false`: apenas seus itens `Compile` explícitos são compilados. Adicione as declarações gerenciadas originais do host e a ponte AOT gerada como entradas adicionais do projeto; colocar esses arquivos ao lado do projeto não os inclui automaticamente. A implementação de classe parcial da ponte deve ser compilada com o programa gerado no mesmo assembly. Preserve cada unidade de compilação gerada listada no manifesto. O código-fonte de registro ao vivo da VM é um artefato separado de integração do SDK.

A regeneração do bundle substitui o arquivo de projeto gerado. Reaplique seus itens `Compile` extras após a regeneração ou inclua as unidades geradas e as entradas do host a partir de um projeto pertencente à aplicação. Consulte o [tutorial de vinculação](../../../../../../../Resources/Docs/Tutorials/pt-BR/csharp/01-csharp-source-tools.md) para caminhos concretos e a sequência de compilação.

## Fronteira suportada e exclusões deliberadas

O backend suporta valores escalares e strings, `pair` mutável, `auto`, arrays dinâmicos,
mapas, mapas ordenados, multimapas, multimapas ordenados, conjuntos, multiconjuntos,
multiconjuntos ordenados, filas, filas de prioridade, pilhas, deques, funções livres,
genéricos abertos sem restrições, valores padrão, variádicos, sobrecargas, parâmetros `ref`
graváveis, sintaxe de chamada de extensão, namespaces, `using namespace`, enums, globais,
importações, fluxo de controle estruturado, `switch`, rótulos e saltos, `throw` de valores de
script, `try`/`catch`/`finally` tipado/por referência/genérico, aritmética verificada,
mapeamento de linhas de origem e os módulos de código-fonte de algoritmos, numéricos e
aleatoriedade determinística. Valores de função e chamadas indiretas, lambdas de expressão e
bloco, capturas por valor/por referência/mistas, parâmetros `ref`/`in` em callables, delegates
com retorno por referência, classes de script e structs de valor, campos, construtores,
métodos de instância/estáticos/virtuais, herança simples de classe, tipos de objeto genéricos
sem restrições, retornos por referência e aliases locais de referência também são suportados.

Isso inclui literais `char` de 8 bits com sinal, grupos de declarações locais do mesmo tipo,
`do`/`while` e listas clássicas de expressões de inicialização ou passo em `for`. Strings
comuns e brutas preservam sua sequência exata de bytes VeroScript, incluindo bytes isolados
introduzidos por `\xNN`; escalares de quebra de linha Unicode são emitidos como sequências de
escape para que não possam invalidar literais C# gerados nem comentários de localização de
origem.

Parâmetros de tipo genérico e variáveis locais, campos, vinculações de laço/catch e parâmetros
de lambda com sombreamento léxico recebem nomes C# higiênicos. Um inicializador é emitido
contra o ambiente VeroScript anterior antes que sua nova vinculação se torne visível, mesmo
onde o C# de outra forma o vincularia a si mesmo ou rejeitaria o aninhamento.

Em uma lista de inicializadores de campo de construtor dentro de um tipo genérico aberto, o
alvo C# suporta inicialização direta de `T` para `T`. Construir um parâmetro de tipo de campo
sem restrições com zero ou múltiplos argumentos é rejeitado durante a emissão AOT; use um tipo
de campo concreto ou construa o valor antes de passá-lo como `T`.

Classes, structs, enums, construtores, métodos, campos/propriedades, constantes estáticas,
valores escalares/string/enum/host, `ref`/`in`/`out` e contêineres gerenciados primitivos
diretamente compatíveis do Binding Catalog v1 podem ser rebaixados por meio de
`--binding-catalog` e da ponte AOT gerada. A ponte usa chamadas gerenciadas diretas e não
exige reflexão em tempo de execução. Membros de instância de structs mutáveis e destinos `ref`
graváveis inválidos são rejeitados em vez de emitidos com semântica com perdas.

Parâmetros e tipos de retorno de lambdas podem ser explícitos ou inferidos a partir de um
destino `fn(...) -> T`. Fábricas de captura preservam instantâneos `[=]` do VeroScript;
capturas `[&]` e `&name` explícitas usam células gerenciadas de fechamento (closure). Quando
uma lambda usa um membro de instância, um `this` de classe capturado retém o receptor e
enxerga alterações posteriores de campos, enquanto um `this` de struct capturado é um
instantâneo de valor. Lambdas aninhadas preservam o receptor já capturado. Uma lambda sem
captura não pode usar `this`. Formatos de delegate não suportados recebem declarações de
delegate geradas quando ainda podem ser representados pelo contrato AOT.

Essas restrições são deliberadas: o emissor relata um diagnóstico em vez de alterar
silenciosamente a semântica.

## Exclusões deliberadas

Interfaces e implementação de interfaces, múltiplas bases de classe concretas, herança não
pública ou de struct, destrutores determinísticos, declarações `friend`/de uso de membro,
parâmetros de tipo genérico com restrições ou valores padrão, sobrecargas de membros que
diferem apenas pela constância do método ou pela direção de referência gravável versus
somente leitura, corpos pré-compilados, desestruturação de mapas, `foreach` por referência,
arrays nativos de tamanho fixo, operadores/indexadores do host, membros genéricos do host,
incremento/decremento de propriedades do host e contêineres do host que exigem conversão de
elementos são rejeitados. Incremento/decremento pós-fixado limita-se a variáveis locais ou
globais. L-values compostos com efeitos colaterais e atribuições compostas a propriedades do
host com receptores não locais são rejeitados. Nomes de tipos achatados duplicados entre
módulos devem ser renomeados.

`concurrent.vs`, `channel<T>` bruto, `task<T>` e `task_group<T>` não são suportados pelo
C# AOT. Use o [SDK C#](index.md) com a VM nativa quando o programa exigir a biblioteca padrão
de concorrência.

## Escolhendo entre C# AOT ou o SDK C#

Use C# AOT quando um projeto C# gerado ou um executável NativeAOT for o artefato de entrega.
Use o [SDK C#](index.md) quando o host precisar da VM nativa, concorrência em tempo de
execução, carregamento dinâmico, vinculações do host, reflexão, interceptação, callbacks de
mutação, pacotes ou diagnósticos JIT.

Para declarações C#, use o [frontend C#](frontend.md) e o [C# BindGen](bindgen.md) para
produzir o Catálogo e, quando necessário, a ponte AOT sem reflexão consumida por este backend.

As conversões de ponto flutuante para inteiro no C# AOT truncam em direção a zero e verificam o valor binário contra o intervalo de destino antes do cast. Elas preservam valores inteiros de 64 bits representáveis sem arredondamento decimal. Destinos sem sinal rejeitam entradas negativas, incluindo frações negativas; NaN, infinito e valores fora do intervalo falham.

<a id="aot-floating-conversions"></a>

O C# AOT preserva a conversão do núcleo via double ao converter inteiros para float, incluindo aritmética mista e atribuições compostas. Comparações mistas de ponto flutuante usam operandos double; o resto em ponto flutuante gera o erro do núcleo de que o operador de módulo é definido apenas para inteiros.

## Suporte de memória em tempo de execução

O AOT autônomo atualmente não suporta consultas, buffers, visualizações ou tipos de `std::memory`. Chamadas reais ou uso desses tipos produzem um erro explícito de geração; importar `memory.vs` ou `core.vs` sem uso continua suportado.

[SDK de runtime](index.md)

## Preparação de declarações e limites de captura

A geração C# usa a preparação de declarações do Core, incluindo definições fora de linha e métodos gerados. Hosts nativos podem fornecer processadores de anotação por meio de `FCodegenOptions.AnnotationProcessing` ao usar `FCSharpCodegenBackend`; o código do processador deve permanecer válido durante a geração.

Vinculações capturadas por valor são somente leitura por padrão. Uma lambda `mutable` preserva alterações em suas capturas próprias entre chamadas; valores de função copiados compartilham o ambiente, enquanto avaliações separadas criam ambientes independentes. Capturas com inicializador por valor são avaliadas uma vez, da esquerda para a direita, no escopo envolvente. Capturar uma vinculação const por seu nome comum preserva seu status somente leitura. Variáveis locais `static` escalares são inicializadas no primeiro uso e compartilham armazenamento por declaração, inclusive entre closures provenientes da mesma expressão lambda; instanciações genéricas e invocações de entrada geradas possuem estado separado. Inicializações com falha podem ser tentadas novamente, e inicialização recursiva falha. Capturas por referência inicializadas, variáveis locais estáticas não escalares e acesso a uma variável local estática de uma função envolvente a partir de uma lambda aninhada exigem o caminho de runtime do Core e são rejeitados pela geração C# autônoma.

O C# AOT autônomo suporta consultas de capacidades de console, dimensões, cor, cursor e operações de limpeza. Saída redirecionada relata ausência de controles e não emite sequências de escape. A fronteira de entrada restaura os atributos originais do console Windows e o estado do cursor; outros terminais redefinem o estilo e exibem o cursor após alterações de estilo/visibilidade, inclusive em caso de falha do script.

O C# AOT compartilha um único tipo de delegate gerado para aliases primitivos equivalentes em assinaturas de callables, incluindo parâmetros/retornos por referência e contêineres de valor aninhados. `long`/`int64` e `unsigned long`/`uint64` continuam equivalentes; sinal, largura, identidade nominal de objeto e qualificadores `ref`/`const ref` permanecem distintos.

## Templates `pair` definidos pelo usuário

Tipos `pair<T, U>` definidos pelo usuário usam campos e métodos genéricos comuns. Quando esse template de dois parâmetros substitui o tipo embutido flexível (soft builtin), o AOT autônomo rejeita `entries()` de mapas e iteração de pares chave/valor; use o backend VM para essas operações. A iteração sobre valores de mapa de um tipo pair do usuário continua suportada.

A geração de arquivos com suporte a opções (`FCSharpCodegenBackend.EmitFromFile` e `EmitCSharpSourceBundleFromFile`) carrega a entrada e as importações por meio do carregador de módulos do Core. Ambientes de módulo imutáveis e `SourceOverlays` também se aplicam a caminhos de entrada virtuais. A saída autônoma rejeita contratos de pacote nativo que exigem um adaptador de runtime de destino.

A sobrecarga `EmitCSharpSourceBundleFromProgram` com suporte a opções também usa o catálogo de vinculação publicado pelo ambiente de módulo e rejeita catálogos explícitos conflitantes.

A entrada gerada inicializa dados estáticos e globais do script na ordem registrada pelo compilador, dentro da fronteira de erro de execução antes de `main`. Exceções de inicializadores e `exit` usam o mesmo tratamento da execução de entrada. Leituras ou referências antecipadas de armazenamento não `int` antes da inicialização exigem o runtime do Core: seu valor zero bruto não pode ser representado fielmente por campos C# tipados. A verificação de inicialização segue chamadas conhecidas estaticamente e vinculações diretas de callables. Destinos de callables de inicialização não resolvidos enquanto esse armazenamento permanece não inicializado são rejeitados; criar apenas um callable adiado continua suportado. Escritas em linha reta antes de uma leitura antecipada e leituras antecipadas comuns de zero em `int` continuam suportadas.

Após o sucesso da compilação do Core, grafos excessivamente profundos de chamadas de função de
inicialização e de inicializadores de tipo são rejeitados com um diagnóstico que exige o
runtime do Core. Isso limita a pilha de inspeção nativa do gerador; recursão comum e chamadas
sequenciais de inicialização continuam suportadas.

<!-- docs-navigation -->

---

[Documentação do usuário](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../en-US/aot.md) · [de-DE](../de-DE/aot.md) · [es-ES](../es-ES/aot.md) · [fr-FR](../fr-FR/aot.md) · [it-IT](../it-IT/aot.md) · [ja-JP](../ja-JP/aot.md) · [ko-KR](../ko-KR/aot.md) · [pt-BR](aot.md) · [ru-RU](../ru-RU/aot.md) · [zh-CN](../zh-CN/aot.md) · [zh-TW](../zh-TW/aot.md)
