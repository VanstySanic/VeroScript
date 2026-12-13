# Transpilador Python

`VeroScriptPythonTranspiler` converte um subconjunto estrito e estaticamente
tipado do Python 3.11 em código-fonte VeroScript. Ele compartilha a análise de
declarações com `VeroScriptPythonFrontend` e é independente da vinculação de
runtime Python e do backend AOT de VeroScript para Python.

## Subconjunto suportado

O subconjunto atual inclui funções tipadas, classes comuns, enums inteiros,
campos e variáveis locais anotados, construtores e métodos, literais escalares
e de contêineres, chamadas, atribuições, condicionais, laços while e expressões
comuns. Classes Python comuns tornam-se declarações `class` do VeroScript para
que o comportamento de referência e aliasing permaneça explícito.

`@dataclass` é rejeitado porque construtores gerados, igualdade e outros
comportamentos em tempo de execução não estão implementados. Argumentos
nomeados de classe, incluindo `metaclass`, também são rejeitados porque seu
comportamento em tempo de execução não está implementado. Use classes comuns com
construtores e métodos explícitos dentro do subconjunto suportado. A conversão
embutida `str(...)` é rejeitada porque a semântica de formatação do Python não
está implementada. Classes e funções de usuário chamadas `str` continuam
chamáveis quando declaradas ou importadas explicitamente no módulo atual.

Anotações numéricas selecionam tipos de largura fixa do VeroScript; os inteiros
de precisão arbitrária e a semântica de divisão inteira do Python não são
emulados silenciosamente. Importações dinâmicas, código assíncrono,
compreensões, geradores, descritores, propriedades, herança múltipla, reflexão
e declarações locais sem anotação são rejeitados com diagnósticos. Comparações
envolvendo contêineres conhecidos estaticamente e views de dicionário relatam um
diagnóstico de código-fonte. Isso também se aplica a comparações que podem
despachar para um método de comparação rica do Python ou que misturam um inteiro
de 64 bits com um valor de ponto flutuante.

<a id="print-and-right-shift"></a>

Use a função embutida `print()` como uma instrução com argumentos posicionais. Os valores suportados são strings, inteiros de largura fixa e booleanos conhecidos, além de `None` e literais de ponto flutuante (incluindo sinal). A chamada avalia seus argumentos da esquerda para a direita, separa-os com um espaço e termina com uma quebra de linha. `print()` sozinho escreve uma quebra de linha. `print("{}", 42)` imprime `{} 42`. Argumentos nomeados como `sep` e `end`, desempacotamento, uso do resultado como valor e tipos de argumento não suportados relatam diagnósticos de código-fonte.

Para `>>` e `>>=`, o valor e a contagem devem ser tipos inteiros de largura fixa ou booleanos conhecidos estaticamente. O deslocamento usa 32 bits para valores estreitos e 64 bits para valores de 64 bits. Uma contagem não negativa igual ou superior a essa largura produz `-1` para um valor negativo com sinal e `0` caso contrário. Uma contagem negativa falha em tempo de execução. Para atribuição composta, o receptor ou destino indexado e a contagem são avaliados uma vez cada. Essas regras aplicam-se ao Python transpilado. As regras de deslocamento nativas do VeroScript permanecem inalteradas.

## Comando de arquivo único

Os padrões de campos no corpo da classe aceitam literais escalares imutáveis,
expressões constantes puras de literais suportadas e membros conhecidos de enums
inteiros. Contêineres compartilhados, objetos, referências de nomes arbitrárias
e chamadas de função são rejeitados. Inicialize valores de instância em um
`__init__` explícito; para contêineres, crie primeiro uma variável local tipada
e depois atribua-a ao campo da instância.

```powershell
python -m veroscript_python_transpiler input.py `
  -o input.vs `
  --source-map input.vs.map.json `
  --veroscript veroscript
```

O código-fonte gerado é validado com o compilador real do VeroScript por padrão.
Use `--no-validate` apenas quando um estágio de validação externo for
deliberadamente responsável pelo código-fonte gerado. Nenhuma saída é
substituída até que a análise, a redução e a validação final sejam bem-sucedidas.
`--timeout <seconds>` tem padrão `120.0`, limita cada validação externa em vez
da duração total do projeto e deve ser finito e positivo; a biblioteca expõe a
mesma configuração como `timeout_seconds` em ambos os tipos de opções do
transpilador.

## Comando de projeto

```powershell
python -m veroscript_python_transpiler package/models.py package/service.py `
  --project-root . `
  --output-dir generated/veroscript `
  --veroscript veroscript
```

O modo de projeto resolve importações relativas fornecidas, preserva o layout de
pacotes, emite importações explícitas do VeroScript e declarações exportadas,
valida o grafo completo de módulos gerados e grava mapas de código-fonte mais
`transpile.manifest.json` usando gravações preparadas com reversão de melhor
esforço. Importações não resolvidas e declarações ambíguas entre módulos falham
antes da saída.

Importações de projeto que renomeiam um módulo ou declaração com `as` são
rejeitadas; use os nomes originais. Importações de metadados como
`import typing as t` continuam suportadas.

## Limite da biblioteca

A biblioteca expõe `transpile`, `transpile_source`, `transpile_file` e
`transpile_files`, com registros de resultado para arquivos gerados, mapas de
código-fonte e diagnósticos. A ferramenta é um conversor de código-fonte, não um
runtime Python: o VeroScript gerado ainda deve ser verificado e executado com o
toolchain do VeroScript.

`len(str)` conta pontos de código Unicode, incluindo caracteres suplementares e
marcas combinantes, em vez de bytes UTF-8. Comprimentos de literais de string
não precisam de dependência de runtime. Outros valores de string declarados usam
um auxiliar linear de buffer UTF-8 do Core e importam `string.vs` da biblioteca
padrão. Isso leva tempo O(n) e armazenamento temporário O(n) em vez da consulta
O(1) de comprimento de string do Python; exige o runtime do Core e atualmente é
rejeitado pelo Python AOT autônomo. Arquivos `string.vs` gerados ou existentes
não devem sombrear essa dependência. Comprimentos de contêineres mantêm suas
operações diretas do Core. Use uma variável local anotada se o tipo de string ou
contêiner de uma expressão não puder ser estabelecido.

Vinculações Python chamadas `print`, `len`, `abs`, `min` ou `max` são rejeitadas
em chamadas onde o Core as interceptaria como builtins; métodos comuns e `str`
declarado continuam chamáveis. Campos somente com anotação devem ser
inicializados explicitamente antes de leituras. Semânticas do Python de atributo
ausente e atribuição definitiva completa estão fora deste subconjunto.

<!-- docs-navigation -->

---

[Documentação do usuário](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../en-US/transpiler.md) · [de-DE](../de-DE/transpiler.md) · [es-ES](../es-ES/transpiler.md) · [fr-FR](../fr-FR/transpiler.md) · [it-IT](../it-IT/transpiler.md) · [ja-JP](../ja-JP/transpiler.md) · [ko-KR](../ko-KR/transpiler.md) · [pt-BR](transpiler.md) · [ru-RU](../ru-RU/transpiler.md) · [zh-CN](../zh-CN/transpiler.md) · [zh-TW](../zh-TW/transpiler.md)
