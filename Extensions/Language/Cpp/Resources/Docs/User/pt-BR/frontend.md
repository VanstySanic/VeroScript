# Frontend C++

`VeroScriptCppFrontend` analisa um subconjunto C++17 deliberadamente delimitado em uma
AST pública estável. Ele é a camada compartilhada de declarações para o [BindGen](bindgen.md)
e o [Transpiler](transpiler.md). Construções não suportadas produzem diagnósticos;
o frontend nunca as aproxima silenciosamente.

## Operações públicas

O cabeçalho público expõe:

- `ParseSource` e `ParseFile` para uma unidade de tradução;
- `ParseFiles` e `MergeTranslationUnits` para um conjunto de declarações em nível de projeto;
- `MapTypeToVeroScript` e `ResolveTypeAliases` para mapeamento explícito de tipos e
  resolução de aliases;
- `EvaluateEnumValues` para avaliação verificada e portável de constantes de enum, e
  `TryGetEnumValueRange` para o intervalo representável do tipo subjacente;
- `GetFunctionIdentity`, `FormatDiagnostic` e `JoinTokens` para consumidores
  que precisam de auxiliares estáveis de identidade e apresentação.

`FParseOptions` controla se includes e `#pragma` são aceitos, se
diretivas de pré-processador desconhecidas são rejeitadas e se corpos de função podem
ser analisados. `FTypeMapOptions` controla as políticas explícitas para ponteiros brutos para
tipos de host conhecidos, referências rvalue, tipos de host ou enum conhecidos, parâmetros de tipo
conhecidos e aliases usados quando declarações dependem de includes ignorados. Consumidores
devem definir essas políticas deliberadamente em vez de tratar uma análise permissiva
como prova de que a declaração pode ser vinculada ou transpilada automaticamente.

A AST preserva localizações de código-fonte, diagnósticos, namespaces, acesso, nomes
qualificados, construtores, campos, funções, enums, tipos base, tipos de referência,
qualificação cv de ponteiro e apontado e modificadores semânticos como
`constexpr`, `consteval`, `constinit` e `noexcept`. Os consumidores podem, portanto,
rejeitar ou preservar um modificador em vez de perdê-lo durante a análise.

## Superfície C++ aceita

O provedor atual aceita namespaces, aliases `using Name = Type` e
`typedef Type Name` comuns, templates de classe/função/alias com parâmetros de tipo e
argumentos de tipo padrão à direita, enums com escopo e sem escopo, classes e
structs, especificadores de acesso, campos, construtores, métodos, funções livres,
globais, inteiros de largura fixa, strings padrão e contêineres padrão com um
equivalente em VeroScript. Literais de string bruta comuns e `u8` são lidos com
seus delimitadores completos e normalizados para literais escapados em UTF-8; strings bruta largas
são rejeitadas. Listas simples de declaradores do mesmo tipo, como
`int A = 1, B = 2`, são expandidas, enquanto listas mistas de declaradores de ponteiro/referência
continuam não suportadas. Declarações antecipadas nomeadas são mescladas com suas
definições.

Construtores, destrutores, métodos, operadores e definições tradicionais de
membros de dados estáticos fora da classe podem ser associados a declarações no modo de
projeto e podem ser fornecidos em um arquivo de entrada diferente. Definições qualificadas de
funções e variáveis de namespace continuam sendo declarações de namespace. Atributos C++17
em registros, enums, enumeradores, campos, funções e parâmetros
são preservados estruturalmente para ferramentas posteriores; eles não adquirem
semântica do VeroScript automaticamente.

Inicializadores de enum suportam literais inteiros e literais portáveis de caractere único,
enumeradores anteriores, parênteses, operadores unários, aritméticos, deslocamentos,
bit a bit, literais booleanos, negação lógica, operadores relacionais e de igualdade.
A avaliação preserva as larguras e o sinal dos literais inteiros da ABI de destino,
usa promoções inteiras do C++, envolve aritmética sem sinal e rejeita estouro
com sinal e contagens de deslocamento inválidas. Os resultados devem caber na representação
pública `int64` e no tipo subjacente mapeado do enum. Deslocamentos de valores com sinal
negativos e expressões de curto-circuito `&&`/`||` continuam não suportados.

Enums sem escopo sem um tipo subjacente explícito preservam os tipos de inicializador
para referências a enumeradores anteriores; enums fixos usam seu tipo subjacente
com promoção inteira. Hosts MSVC devem usar `/Zc:enumTypes` (VS 2022 17.4 ou
posterior) para enums não fixos que dependem dessa distinção, ou dar a esses enums
um tipo subjacente explícito. A opção vem desativada por padrão, inclusive com
`/permissive-`; o SDK não altera as flags de compilador do host.

A fronteira do pré-processador é intencionalmente pequena: `#pragma once`, includes,
guardas convencionais de cabeçalho de arquivo inteiro e blocos ou declarações `extern "C"`
são aceitos. Pré-processamento condicional geral e diretivas desconhecidas
são rejeitados em vez de analisados como se todos os ramos estivessem ativos.

## Mesclagem de projeto

A coleta de múltiplos arquivos mescla declarações externas compatíveis e declarações
antecipadas nomeadas. Ela rejeita definições duplicadas, caminhos de entrada repetidos
e colisões de vinculação interna. Namespaces anônimos são rejeitados porque
achatar entidades privadas de arquivo alteraria sua visibilidade.

A mesclagem não é um vinculador. Ela não escolhe uma definição com base na ordem de
entrada, não renomeia entidades internas nem resolve semânticas arbitrárias de propriedade e
armazenamento do C++.

## Exclusões deliberadas

Parâmetros de template sem tipo, pacotes de parâmetros, especializações, SFINAE,
concepts, expressões dependentes em tempo de compilação, unions, arrays C, namespaces
anônimos e diretivas de pré-processador desconhecidas são rejeitados. Templates de
classe/função/alias com parâmetros de tipo são preservados, incluindo argumentos de tipo padrão
à direita; um parâmetro sem padrão após um padrão é rejeitado. Declarações `friend`
de tipo/função/membro são preservadas como declarações em nível de registro,
mas definições `friend` inline são rejeitadas. Uma política de ponteiro bruto pode admitir um
único ponteiro mutável para um tipo de host conhecido; ponteiros escalares,
ponteiros qualificados com cv, ponteiro para const e ponteiros multinível continuam
não suportados. Referências rvalue não são adequadas para tradução automática de
código-fonte.

`std::shared_ptr<T>` não é apagado para `T`; propriedade compartilhada exige um
adaptador explícito. `std::size_t` e `std::ptrdiff_t` são mapeados de acordo com a
ABI de destino ativa. Funções padrão (`= default`) limitam-se às assinaturas suportadas de
membros especiais do C++17, e a qualificação cv de ponteiro/apontado continua fazendo parte
da identidade de sobrecarga.

A consulta de tipos pesquisa primeiro o escopo de declaração e suporta nomes qualificados relativos e nomes absolutos `::`. Tipos de usuário declarados têm precedência sobre mapeamentos de conveniência como `string` e `vector`; tipos qualificados não resolvidos produzem erros.

Registros, enums e parâmetros de template vinculados têm precedência sobre aliases externos.
Para resolução manual de aliases, use a sobrecarga de três argumentos de `ResolveTypeAliases`
com `KnownHostTypes`, `KnownEnumTypes` e `KnownTypeParameters` em suas opções de consulta.

Um `FType::DeclarationScope` vazio denota o escopo global e permanece inalterado
durante a substituição de aliases. `FBaseType::Type` preserva tipos base estruturados,
incluindo seus escopos de consulta e argumentos de template. `bQualifyNamedTypes` solicita
nomes absolutos de tipos de usuário para emissão de código-fonte; seu padrão mantém nomes canônicos de catálogo.

<!-- docs-navigation -->

---

[Documentação do usuário](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../en-US/frontend.md) · [de-DE](../de-DE/frontend.md) · [es-ES](../es-ES/frontend.md) · [fr-FR](../fr-FR/frontend.md) · [it-IT](../it-IT/frontend.md) · [ja-JP](../ja-JP/frontend.md) · [ko-KR](../ko-KR/frontend.md) · [pt-BR](frontend.md) · [ru-RU](../ru-RU/frontend.md) · [zh-CN](../zh-CN/frontend.md) · [zh-TW](../zh-TW/frontend.md)
