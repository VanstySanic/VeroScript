# Frontend C++, BindGen e Transpiler

## AST do frontend

`VeroScriptCppFrontend` analisa um subconjunto delimitado de C++17 em um modelo estável de
tokens, localizações de código-fonte, atributos, tipos, parâmetros, templates, registros,
enums, variáveis, funções, aliases comuns `typedef`/`using`, namespaces e corpos. Ele preserva
nomes qualificados, vinculação C, qualificadores de armazenamento e semânticos, construtores,
destrutores, declarações `friend` e definições fora da classe no mesmo arquivo quando representáveis.

`FParseOptions` controla o tratamento de include/pragma, diretivas de pré-processador
desconhecidas e análise de corpos de função. `FTypeMapOptions` controla ponteiros brutos de host,
referências rvalue, tipos de host e enum conhecidos, parâmetros de tipo conhecidos
e aliases de projeto. Essas são opções explícitas, não uma política global oculta.

O coletor mescla declarações compatíveis e declarações antecipadas entre
entradas. Ele também associa uma definição convencional de membro fora da classe de uma
entrada com a declaração completa de registro de outra. Ele rejeita definições
duplicadas, caminhos de entrada repetidos, colisões de vinculação interna, namespaces
anônimos, templates não suportados e construções cujo significado de propriedade ou
fluxo de controle não pode ser preservado.

## Geração de Binding Catalog

O BindGen emite Binding Catalog em JSON legível por máquina. Ele também pode emitir uma referência
de API para cada entrada e um manifesto de projeto. O catálogo autoritativo é
mesclado; referências de API são artefatos de revisão e não devem ser compiladas. Atributos
estruturados, aliases, identidade de enum, informações de sobrecarga, sinalizadores de membro e
documentação são preservados somente quando o esquema do catálogo puder representá-los.

A geração de projeto resolve todas as declarações fornecidas primeiro, atribui nomes determinísticos
a nomes base de entrada em colisão e substitui catálogo, referências e
manifesto em uma única transação.

## Transpilador de código-fonte

O Transpiler rebaixa apenas construções com significado direto em VeroScript. Ele emite
código-fonte VeroScript e mapas de código-fonte em nível de declaração, e o modo de projeto emite um
módulo e um mapa por entrada, além de um manifesto. O código-fonte gerado é compilado pelo
compilador real do VeroScript por padrão. Propriedade não suportada, RTTI, acesso por
ponteiro, templates avançados, recursos `std` não suportados e atributos não representáveis
falham explicitamente.

Os membros `operator()` e `operator[]` preservam sobrecargas e parâmetros por referência. A conversão de código-fonte usa `T&` / `const T&` para assinaturas de referência, incluindo retornos por referência; argumentos de operador vinculam referências implicitamente segundo as regras do núcleo. O BindGen preserva sinalizadores de operador e parâmetro por referência, mas rejeita retornos nativos por referência porque o Binding Catalog atual não consegue representar seu armazenamento e tempo de vida.

<!-- docs-navigation -->

---

[Documentação do desenvolvedor](index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/pt-BR/index.md)

Idioma: [en-US](../en-US/frontend-and-tools.md) · [de-DE](../de-DE/frontend-and-tools.md) · [es-ES](../es-ES/frontend-and-tools.md) · [fr-FR](../fr-FR/frontend-and-tools.md) · [it-IT](../it-IT/frontend-and-tools.md) · [ja-JP](../ja-JP/frontend-and-tools.md) · [ko-KR](../ko-KR/frontend-and-tools.md) · [pt-BR](frontend-and-tools.md) · [ru-RU](../ru-RU/frontend-and-tools.md) · [zh-CN](../zh-CN/frontend-and-tools.md) · [zh-TW](../zh-TW/frontend-and-tools.md)
