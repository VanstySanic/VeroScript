# Padrões de código C# (Provisório)

Escopo de aplicação: [desenvolvimento e contribuição do projeto VeroScript](README.md).

C# segue os princípios gerais de [GENERAL.md](GENERAL.md) e adota como referência a estrutura de [CPP.md](CPP.md) ("primeiro relações, depois tipos, depois métodos, por fim dados"); onde a sintaxe de C# não corresponder diretamente, prevalece este arquivo.

## Formatação

- `else`, `else if`, `catch`, `finally` e o `while` final de `do…while` começam em uma nova linha conforme as regras de quebra de linha de [GENERAL.md](GENERAL.md); a chave de abertura do bloco também começa em nova linha, alinhada à cláusula.
- Use um Tab real por nível lógico, com largura de exibição padrão de quatro colunas, seguindo as regras de indentação de [GENERAL.md](GENERAL.md).
- Tipos, métodos, propriedades, ramos de controle e `switch` que usam blocos adotam o mesmo layout de chaves Allman do C++.
- Membros, acessadores de propriedade e mapeamentos locais contendo apenas uma única expressão direta e legível podem usar corpo de expressão `=>`; corpos de expressão não podem ocultar lógica em múltiplas etapas, gerenciamento de recursos, logs ou fluxo de controle complexo. Quando houver múltiplas etapas, use corpo em bloco Allman.
- Todo `if`, `else`, loop, `using`, `lock`, `try`, `catch` e `finally` com corpo executável usa chaves.
- A única exceção é uma cláusula de guarda em linha única cujo corpo contenha apenas um `return` ou `return <expressão>` direto; essa exceção não pode ser combinada com cadeias `else`, logs, limpeza ou outras instruções. `break`, `continue`, `throw` e demais ramos sempre usam chaves.
- Toda instrução `switch` deve ter `default`. Expressões `switch` devem tratar sua entrada por completo: quando os padrões anteriores não puderem ser provados exaustivos pelo compilador, deve-se incluir o braço padrão `_`; se os padrões anteriores já forem exaustivos (tornando `_` inalcançável), não o adicione apenas por formalidade. O tratamento de valores desconhecidos deve ser explícito, sem depender de falhas obscuras em tempo de execução.
- O corpo de execução de cada rótulo `case` e `default` usa um escopo independente entre chaves; não dependa de fallthrough implícito. Quando houver intenção real de compartilhar lógica, expresse essa intenção com um comentário adjacente. A única exceção é quando o único caminho de execução do rótulo é um `return` ou `return <expressão>` direto encerrando o método atual, sem misturar logs, limpeza, declarações locais, condicionais ou outras instruções.
- Diretivas de pré-processamento como `#if` mantêm o mesmo nível lógico do código envolvido, sem adicionar nível extra de indentação.

## Layout de tipos

Recomenda-se organizar tipos na seguinte ordem:

1. Atributos sempre adjacentes ao seu alvo; lista de classe base e interfaces adjacente à declaração do tipo;
2. Membros com modificadores de acesso na ordem geral `public` → `protected internal` → `protected` → `internal` → `private protected` → `private`; tente manter apenas uma região contínua por nível de acessibilidade;
3. Em cada região, coloque primeiro `override` e implementações de interface; implementações explícitas de interface não podem declarar modificadores de acesso e ficam no início do bloco de implementação correspondente, seguindo a ordem de herança das interfaces;
4. Em seguida, tipos aninhados na ordem `enum` → `struct`/`record struct` → outros tipos → `class`/`record`;
5. Depois, membros próprios do tipo: construtores, métodos, propriedades, eventos;
6. Por fim, campos. Campos não devem ficar intercalados entre métodos, propriedades ou tipos aninhados.

- Agrupe implementações explícitas de interface por interface; quando houver múltiplos membros ou pouca clareza visual, use comentários pareados `//~ Begin <Name> Interface` e `//~ End <Name> Interface`.
- Não intercale blocos de implementação de interfaces, classe base e do próprio tipo.
- A ordem de declarações e implementações em arquivos maiores deve permanecer rastreável; tipos auxiliares locais ou métodos auxiliares estáticos privados podem ficar na posição mais legível.
- `file` aplica-se apenas a tipos de nível superior locais ao arquivo, não é uma região de acesso de membro e não participa da ordenação de membros acima. Classes genéricas e structs genéricas seguem respectivamente as categorias `class` e `struct`, em vez de serem agrupadas genericamente em "outros tipos".

## Comentários e nomenclatura

- Comente tipos, métodos, propriedades e campos apenas quando o chamador precisar conhecer semântica, propriedade, threads, exceções ou restrições de protocolo.
- APIs públicas usam comentários de documentação XML para contratos não óbvios; explicações internas curtas usam `//`.
- Mantenha a nomenclatura .NET existente: PascalCase para tipos/membros, camelCase para parâmetros e variáveis locais, `_camelCase` para campos privados.
- Campos de ABI nativa, JSON e protocolo preservam seus nomes de contrato externos e não quebram compatibilidade por consistência interna de nomenclatura.

## A complementar

Posteriormente podem ser complementadas regras específicas para nullable, async/cancelamento, liberação de recursos, ViewModel Avalonia, testes e analyzers.
