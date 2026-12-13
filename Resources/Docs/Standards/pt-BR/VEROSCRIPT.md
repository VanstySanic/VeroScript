# Padrões de código VeroScript (Provisório)

Escopo de aplicação: [desenvolvimento e contribuição do projeto VeroScript](README.md).

O layout de tipos e a divisão lógica em blocos do VeroScript tomam como referência [CPP.md](CPP.md). Este arquivo define apenas convenções de VeroScript já determináveis diretamente; detalhes exclusivos da linguagem ou do formatador podem ser complementados posteriormente.

## Formatação

- `else`, `else if`, `catch`, `finally` e o `while` final de `do…while` começam em uma nova linha conforme as regras de quebra de linha de [GENERAL.md](GENERAL.md); a chave de abertura do bloco também começa em nova linha, alinhada à cláusula.
- Use um Tab real por nível lógico, com largura de exibição padrão de quatro colunas, seguindo as regras de indentação de [GENERAL.md](GENERAL.md).
- Namespaces, tipos, métodos, condicionais, loops e escopos locais aumentam um nível de indentação a cada nível aninhado.
- A chave de abertura ocupa uma linha própria, e a chave de fechamento fica alinhada à declaração ou instrução de controle correspondente.
- Condicionais e loops com corpo executável usam chaves. A única exceção é uma cláusula de guarda em linha única cujo corpo contenha apenas um `return` direto; ela não pode ser combinada com cadeias `else`, logs, limpeza ou outras instruções.
- Todo `switch` deve ter `default`. O conteúdo comum de execução de cada `case` e `default` fica em um escopo independente entre chaves; esse bloco pode ser omitido apenas quando o ramo tiver um único `return` que encerra diretamente o método atual e nenhuma outra instrução.
- Um `fallthrough;` explícito deve ser a última instrução direta sob o rótulo, posicionado após o bloco de chaves desse ramo, nunca dentro de blocos, condicionais ou loops. Aqui prevalece a restrição da linguagem; o restante do conteúdo executável continua em escopo independente.
- Declarações de tipo `class`, `struct`, `interface` e `enum` terminam com ponto e vírgula.

## Layout de tipos

Organize o interior de um tipo na seguinte ordem:

1. Relações de tipo e aliases;
2. Regiões `public`, `protected`, `private`, nesta ordem;
3. Métodos herdados dentro de cada região;
4. Tipos internos, na ordem `enum` → `struct` → outros tipos → `class`;
5. Métodos próprios do tipo;
6. Variáveis membro.

- Métodos herdados/de interface são organizados na ordem de herança das classes base ou interfaces; quando necessário, use comentários pareados `//~ Begin <Name> Interface` / `//~ End <Name> Interface` para identificar blocos.
- Múltiplos tipos de nível superior no mesmo arquivo também seguem `enum` → `struct` → outros → `class` quando não houver conflito de dependência de tipo completo.
- Este padrão atualmente não prescreve declarações antecipadas em VeroScript: ainda não está confirmado que a sintaxe nativa da linguagem suporte esse recurso. Não introduza declarações antecipadas em VeroScript apenas porque o padrão C++ possui essa regra; isso será complementado separadamente após confirmação sintática.

## Nomenclatura e comentários

- Tipos e interfaces usam PascalCase; funções, campos, parâmetros e variáveis locais usam lowerCamelCase.
- Comentários seguem [GENERAL.md](GENERAL.md): explicam recursos da linguagem, restrições, propriedade ou objetivo do exemplo, sem repetir o significado superficial do código.
- Nomes públicos da biblioteca padrão e de vinculações do host pertencem à superfície de compatibilidade; renomeações exigem avaliação separada.

## Comprimento e índices

Comprimentos de coleções, índices lineares, início e contagem de fatias e capacidades usam `int64`. Chaves de `map` e IDs de tarefas mantêm seus tipos declarados; ampliar quantidades para 64 bits não deve expandir incidentalmente os tipos de APIs não relacionadas. Antes de converter para `size_t` nativo ou índices de backend mais estreitos, verifique sinal e intervalo. Quando `int` for necessário, use conversão restritiva com verificação de intervalo e preserve limites de alocação e valores sentinela públicos de ausência de resultado. Ao alterar esses contratos, atualize sincronizadamente declarações da biblioteca padrão, documentação e testes de regressão.

## A complementar

Posteriormente podem ser complementadas regras para ordem de `import`, convenções de namespaces padrão, exceções, referências, concorrência, comportamento do formatador e regras de publicação de exemplos.
