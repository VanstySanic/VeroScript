# Fundamentos da linguagem

Esta seção descreve as regras básicas da linguagem VeroScript por tópico. Cada página aborda um assunto relativamente independente e usa exemplos curtos para definir a sintaxe e o comportamento. As APIs completas e os mecanismos de tempo de execução são documentados separadamente.

## Código-fonte, módulos e escopo

- [Sintaxe básica](basic-syntax.md): arquivos-fonte, instruções, blocos, identificadores e palavras-chave.
- [Comentários](comments.md): comentários de linha única e comentários em bloco.
- [Escopo](scope.md): escopos de módulo, namespace, função e bloco.
- [Namespaces](namespaces.md): declarações de namespace, nomes qualificados e `using namespace`.
- [O namespace `std`](standard-namespace.md): lista completa de tipos embutidos, funções de tempo de execução e aliases de compatibilidade.
- [Módulos](modules.md): importações de módulos, exportações, reexportações e importações de pacotes de biblioteca.
- [Pré-processador](preprocessor.md): macros, compilação condicional, conversão em string, concatenação de tokens e inclusão de módulos.
- [Anotações e metadados de código-fonte](annotations.md): anotações de prefixo em declarações, membros de enum e parâmetros, além de metadados de reflexão.

## Valores e tipos

- [Literais](literals.md): inteiros, valores de ponto flutuante, strings, wide strings, booleanos e valores nulos.
- [Tipos de dados](data-types.md): tipos embutidos, inteiros de largura fixa, contêineres e inferência de tipos.
- [Tipos utilitários de valor](value-utility-types.md): valores opcionais, referências fracas, handles compartilhados de struct e pares de entrada de mapa.
- [Variáveis](variables.md): declarações, inicialização, atribuição definitiva, atribuição e variáveis inferidas.
- [Constantes](constants.md): variáveis `const`, handles `const` em dois níveis e membros constantes.
- [Declarações](declarations.md): `using`, `typedef Type Alias;`, aliases de tipo genéricos, `= default` e `= delete`.
- [Structs](structs.md): tipos de valor, campos, métodos, construção e semântica de cópia de structs.
- [Classes](classes.md): identidade compartilhada, acesso a membros, construção, herança e métodos virtuais.
- [Interfaces](interfaces.md): contratos de método, implementações padrão, herança de interfaces e conversões.
- [Enums](enums.md): enumeradores, escopo, tipos inteiros subjacentes e valores de enum.
- [Arrays](arrays.md): arrays dinâmicos, arrays nativos de tamanho fixo, indexação e iteração por intervalo.
- [Contêineres](containers.md): mapas, conjuntos, filas, pilhas, deques e canais.
- [Strings](strings.md): `string`, `wstring`, operações com strings e auxiliares da biblioteca padrão.
- [Referências](references.md): parâmetros de referência, referências somente leitura e iteração por intervalo com referência.
- [Reflexão](reflection.md): `type<T>`, informações de campos e métodos, informações de enum e metadados de declaração.
- [Membros estáticos](static-members.md): tipos utilitários estáticos, campos de nível de tipo, métodos estáticos e armazenamento independente em tipos genéricos.

## Expressões e operadores

- [Operadores](operators.md): aritméticos, de comparação, lógicos, bit a bit, de atribuição e sobrecarga de operadores.

## Genéricos, funções e fluxo de controle

- [Genéricos](generics.md): tipos genéricos, funções genéricas, argumentos de tipo padrão e restrições `where`.
- [Funções](functions.md): declarações, parâmetros, valores de retorno, valores padrão e sobrecargas.
- [Lambdas e valores de função](lambdas.md): tipos de função, expressões lambda, capturas e parâmetros de referência.
- [Fluxo de controle](control-flow.md): condições, laços, `switch`, desvios e retornos.

<!-- docs-navigation -->

---

[Documentação do usuário](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../../en-US/language-basics/index.md) · [de-DE](../../de-DE/language-basics/index.md) · [es-ES](../../es-ES/language-basics/index.md) · [fr-FR](../../fr-FR/language-basics/index.md) · [it-IT](../../it-IT/language-basics/index.md) · [ja-JP](../../ja-JP/language-basics/index.md) · [ko-KR](../../ko-KR/language-basics/index.md) · [pt-BR](index.md) · [ru-RU](../../ru-RU/language-basics/index.md) · [zh-CN](../../zh-CN/language-basics/index.md) · [zh-TW](../../zh-TW/language-basics/index.md)
