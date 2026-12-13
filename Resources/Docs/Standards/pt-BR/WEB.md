# Padrões de código TypeScript e JavaScript (Provisório)

Escopo de aplicação: [desenvolvimento e contribuição do projeto VeroScript](README.md).

TypeScript/JavaScript seguem os princípios de divisão em blocos, comentários e explicação mínima necessária de [GENERAL.md](GENERAL.md). As regras de quebra de linha de cláusulas abaixo são obrigatórias; outros aspectos de layout de chaves seguem temporariamente o estilo existente do módulo correspondente.

## Regras provisórias atuais

- `else`, `else if`, `catch`, `finally` e o `while` final de `do…while` começam em uma nova linha conforme as regras de quebra de linha de [GENERAL.md](GENERAL.md); a chave de abertura do bloco também começa em nova linha, alinhada à cláusula.
- Use um Tab real por nível lógico, com largura de exibição padrão de quatro colunas, seguindo as regras de indentação de [GENERAL.md](GENERAL.md).
- Agrupe tipos, funções, condicionais, loops e `switch` por blocos semânticos, evitando compressões sem sentido em uma única linha.
- Todo `switch` deve ter `default`. Verificações de exaustividade do TypeScript podem ser implementadas dentro de `default`, mas nunca omita `default` por causa de verificação estática; esse ramo deve tratar valores desconhecidos explicitamente.
- O conteúdo executável de cada rótulo `case` e `default` usa um escopo independente entre chaves; não dependa de fallthrough implícito. Quando houver intenção real de compartilhar lógica, expresse essa intenção com um comentário adjacente. A única exceção é quando o único caminho de execução do rótulo é um `return` direto encerrando a função atual, sem misturar outras instruções.
- Todos os ramos de controle devem usar chaves. A única exceção é uma cláusula de guarda em linha única cujo corpo contenha apenas um `return` ou `return <expressão>` direto; ela não pode ser combinada com cadeias `else`, logs, limpeza ou outras instruções.
- No escopo de módulo em TypeScript, ordene tipos como `enum` → `interface` → `type`/outros aliases de tipo → `class`; interfaces genéricas e classes genéricas entram em suas respectivas categorias. Em JavaScript, onde não há essas declarações de tipo, mantenha clareza equivalente segundo exportações e dependências.
- O conteúdo de classes segue a ordem geral do C++: aliases/constantes relacionados, implementações herdadas ou de interface, tipos internos, métodos, campos; campos ficam ao final da região de acessibilidade correspondente.
- Em implementações de múltiplas interfaces ou blocos de adaptador, use comentários pareados `//~ Begin <Name> Interface` / `//~ End <Name> Interface` quando necessário.
- Tipos exportados, interfaces e classes usam PascalCase; funções, campos, parâmetros e variáveis locais usam camelCase; campos de protocolo externo preservam seus nomes contratuais.
- Semântica pública de dados, erros e liberação de recursos deve ser expressa por meio de tipos ou comentários necessários.

## A complementar

Posteriormente podem ser definidas regras para estilo de chaves, aspas/ponto e vírgula/vírgula final, `readonly`, cancelamento assíncrono, ciclo de vida de recursos Wasm e requisitos de verificação de tipos.
